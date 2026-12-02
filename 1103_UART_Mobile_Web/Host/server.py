#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""实验七上位机：串口 -> 本地缓存 -> HTTP:8765 -> 手机/电脑浏览器

职责划分（对应实验要求）：
  * 串口只在上位机打开一次，网页每次刷新只读内存缓存，不重开串口、不重新采样；
  * 每条 ENV 都记录「电脑收到的时刻」，供网页显示“数据时效”；
  * 超过 7 s 没有新的有效样本 -> 标记过期（stale）；
  * 连续 3 s 收不到任何字节 -> 判定串口断开；
  * 校时是异步的：POST /api/settime 只负责排队（HTTP 202），
    真正是否成功以板子回的 ACK,TIME,OK 为准。

用法：
    python server.py --port COM5
    python server.py --port COM5 --http-port 8765
    python server.py --demo            # 无硬件，用合成数据跑通网页
    python server.py --list            # 列出串口
"""

import argparse
import collections
import datetime
import json
import math
import os
import socket
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
WEB_DIR = os.path.join(HERE, "web")

# 若 start.cmd 用「装到工程目录」的方式装了 pyserial，这里把它加进搜索路径
_LOCAL_LIBS = os.path.join(HERE, "pylibs")
if os.path.isdir(_LOCAL_LIBS) and _LOCAL_LIBS not in sys.path:
    sys.path.insert(0, _LOCAL_LIBS)

STALE_SECONDS = 7.0        # 超过 7 s 无有效样本 -> 过期
LINK_LOST_SECONDS = 3.0    # 超过 3 s 无任何字节 -> 断开
HISTORY_MAX = 180          # 历史样本上限


def now_text(ts=None):
    return datetime.datetime.fromtimestamp(ts or time.time()).strftime("%Y-%m-%d %H:%M:%S")


class State(object):
    """全局共享状态（加锁访问）"""

    def __init__(self):
        self.lock = threading.Lock()
        self.history = collections.deque(maxlen=HISTORY_MAX)
        self.sample = None            # 最近一条 ENV
        self.sample_at = 0.0          # 电脑收到该 ENV 的时刻
        self.last_rx = 0.0            # 最近一次收到任何字节
        self.any_ok = False           # 是否收到过有效样本
        self.sensor_status = "WAIT"   # OK / ERR / STALE / WAIT
        self.seq = 0
        self.errors = collections.deque(maxlen=20)
        self.port = ""
        self.connected = False
        self.opened_at = 0.0
        self.fw = ""
        self.ver = ""
        self.sync = {"state": "idle", "text": "未校时", "at": ""}
        self.pending_time = None      # 排队中的校时请求 (datetime, 发起时刻)
        self.serial_err = ""

    # ---------- 写入 ----------
    def on_line(self, line, stamp):
        parts = line.split(",")
        tag = parts[0].upper() if parts else ""

        if tag == "ENV" and len(parts) >= 6:
            try:
                seq = int(parts[1])
                t = int(parts[2]) / 10.0
                h = int(parts[3]) / 10.0
                status = parts[4].strip().upper()
                up = int(parts[5])
            except ValueError:
                return
            with self.lock:
                self.seq = seq
                self.sample = {"seq": seq, "t": t, "h": h, "status": status,
                               "uptime_ms": up, "at": stamp}
                self.sample_at = stamp
                self.last_rx = stamp
                if status == "OK":
                    self.any_ok = True
                    self.sensor_status = "OK"
                    # 板子每秒都发 ENV，但每 2 s 才真正采一次样：
                    # 同一 seq 的重复帧不能进历史，否则 180 点窗口会被灌水
                    if not self.history or self.history[-1].get("seq") != seq:
                        self.history.append({"t": t, "h": h, "at": stamp, "seq": seq})
                else:
                    self.sensor_status = status
        elif tag == "ACK" and len(parts) >= 3:
            cmd = parts[1].strip().upper()
            result = parts[2].strip().upper()
            detail = ",".join(parts[3:]).strip()
            with self.lock:
                self.last_rx = stamp
                if cmd == "TIME":
                    if result == "OK":
                        self.sync = {"state": "ok",
                                     "text": detail or "已确认",
                                     "at": now_text(stamp)}
                    else:
                        self.sync = {"state": "error",
                                     "text": detail or "被拒绝",
                                     "at": now_text(stamp)}
                    self.pending_time = None
        elif tag == "ERR" and len(parts) >= 2:
            with self.lock:
                self.last_rx = stamp
                self.errors.append({"at": now_text(stamp), "line": line})
        elif tag == "BOOT" and len(parts) >= 3:
            with self.lock:
                self.last_rx = stamp
                self.fw = parts[1]
                self.ver = parts[2]
        else:
            # 未知行也刷新链路活性，另外记一条便于排查
            with self.lock:
                self.last_rx = stamp
                self.errors.append({"at": now_text(stamp), "line": "RAW:" + line})

    # ---------- HTTP 快照 ----------
    def snapshot(self):
        with self.lock:
            now = time.time()
            age = (now - self.sample_at) if self.sample_at else None
            stale = (age is None) or (age > STALE_SECONDS)
            if self.last_rx and (now - self.last_rx) < LINK_LOST_SECONDS:
                link_ok = bool(self.connected)
            else:
                link_ok = False

            hist = list(self.history)
            if hist:
                tmin = min(x["t"] for x in hist)
                tmax = max(x["t"] for x in hist)
                hmin = min(x["h"] for x in hist)
                hmax = max(x["h"] for x in hist)
            else:
                tmin = tmax = hmin = hmax = None

            sync = dict(self.sync)
            if self.pending_time is not None:
                sync = {"state": "pending", "text": "已排队，等待 ACK,TIME",
                        "at": now_text(self.pending_time[1])}

            return {
                "server_time": now_text(now),
                "pc_epoch": now,
                "link": {
                    "connected": bool(link_ok),
                    "port": self.port,
                    "opened_at": now_text(self.opened_at) if self.opened_at else "",
                    "last_rx": now_text(self.last_rx) if self.last_rx else "",
                    "rx_age": round(now - self.last_rx, 1) if self.last_rx else None,
                    "error": self.serial_err,
                },
                "board": {"fw": self.fw, "ver": self.ver},
                "sample": self.sample,
                "age": round(age, 1) if age is not None else None,
                "stale": bool(stale),
                "sensor": self.sensor_status,
                "seq": self.seq,
                "stats": {"t_min": tmin, "t_max": tmax, "h_min": hmin,
                          "h_max": hmax, "n": len(hist), "cap": HISTORY_MAX},
                "history": hist,
                "sync": sync,
                "errors": list(self.errors)[-6:],
            }


STATE = State()


# --------------------------------------------------------------------------
# 串口线程
# --------------------------------------------------------------------------
class SerialWorker(threading.Thread):
    def __init__(self, state, port, baud):
        threading.Thread.__init__(self)
        self.daemon = True
        self.state = state
        self.port = port
        self.baud = baud
        self.ser = None
        self._stop = threading.Event()

    def open(self):
        import serial
        self.ser = serial.Serial(self.port, self.baud, timeout=0.2, write_timeout=1.0)
        self.ser.reset_input_buffer()
        with self.state.lock:
            self.state.connected = True
            self.state.port = self.port
            self.state.opened_at = time.time()
            self.state.serial_err = ""

    def run(self):
        buf = b""
        while not self._stop.is_set():
            if self.ser is None:
                try:
                    self.open()
                except Exception as exc:
                    with self.state.lock:
                        self.state.connected = False
                        self.state.serial_err = str(exc)
                    time.sleep(2.0)      # 设备插拔后自动重连
                    continue

            try:
                chunk = self.ser.read(256)
            except Exception as exc:
                with self.state.lock:
                    self.state.connected = False
                    self.state.serial_err = str(exc)
                try:
                    self.ser.close()
                except Exception:
                    pass
                self.ser = None
                continue

            if not chunk:
                continue

            buf += chunk
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                raw = raw.replace(b"\xff", b"").replace(b"\x00", b"").strip()
                if not raw:
                    continue
                try:
                    line = raw.decode("utf-8", "replace").strip()
                except Exception:
                    continue
                if line:
                    STATE.on_line(line, time.time())
            if len(buf) > 4096:
                buf = b""

    def send_line(self, text):
        if self.ser is None:
            raise RuntimeError("串口未打开")
        self.ser.write(text.encode("ascii"))
        self.ser.flush()

    def send_resync(self, count=8):
        if self.ser is None:
            raise RuntimeError("串口未打开")
        self.ser.write(b"\xff" * count)
        self.ser.flush()

    def stop(self):
        self._stop.set()


# --------------------------------------------------------------------------
# 演示数据线程（无硬件时验证网页/接口）
# --------------------------------------------------------------------------
class DemoWorker(threading.Thread):
    def __init__(self, state):
        threading.Thread.__init__(self)
        self.daemon = True
        self.state = state
        self._stop = threading.Event()
        self.seq = 0

    def run(self):
        t = 20.0
        h = 62.0
        phase = 0.0
        with self.state.lock:
            self.state.connected = True
            self.state.port = "DEMO"
            self.state.opened_at = time.time()
            self.state.fw = "DEMO"
            self.state.ver = "sim"
        while not self._stop.is_set():
            phase += 0.06
            t = 20.5 + 2.2 * math.sin(phase)
            h = 63.0 + 6.0 * math.sin(phase * 0.7 + 1.1)
            self.seq += 1
            line = "ENV,%d,%d,%d,OK,%d" % (self.seq, int(round(t * 10)),
                                           int(round(h * 10)), self.seq * 1000)
            STATE.on_line(line, time.time())
            time.sleep(1.0)

    def stop(self):
        self._stop.set()


# --------------------------------------------------------------------------
# HTTP
# --------------------------------------------------------------------------
class Handler(BaseHTTPRequestHandler):
    server_version = "SparkDHT11Web/1.0"

    def log_message(self, fmt, *args):
        pass

    def _send(self, code, body, ctype="application/json; charset=utf-8"):
        data = body.encode("utf-8") if isinstance(body, str) else body
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        try:
            self.wfile.write(data)
        except Exception:
            pass

    def do_GET(self):
        path = urlparse(self.path).path
        if path in ("/", "/index.html"):
            return self._serve_file("index.html", "text/html; charset=utf-8")
        if path == "/api/state":
            return self._send(200, json.dumps(STATE.snapshot(), ensure_ascii=False))
        if path == "/api/ports":
            return self._send(200, json.dumps({"ports": list_ports()}, ensure_ascii=False))
        return self._send(404, json.dumps({"error": "not found"}))

    def do_POST(self):
        path = urlparse(self.path).path
        length = int(self.headers.get("Content-Length") or 0)
        body = self.rfile.read(length) if length else b""
        if path == "/api/settime":
            return self._settime(body)
        return self._send(404, json.dumps({"error": "not found"}))

    def _settime(self, body):
        # 默认用电脑本地时间；页面也可以显式传 {"datetime": "2026-11-29 12:53:19"}
        try:
            payload = json.loads(body.decode("utf-8")) if body else {}
        except Exception:
            payload = {}

        dt = datetime.datetime.now().replace(microsecond=0)
        text = payload.get("datetime")
        if text:
            try:
                dt = datetime.datetime.strptime(text, "%Y-%m-%d %H:%M:%S")
            except Exception:
                return self._send(400, json.dumps({"error": "datetime 格式应为 YYYY-MM-DD HH:MM:SS"}))

        if WORKER is None:
            return self._send(503, json.dumps({"queued": False, "error": "串口未连接"}))
        if isinstance(WORKER, SerialWorker) and WORKER.ser is None:
            return self._send(503, json.dumps({"queued": False, "error": "串口未连接"}))

        with STATE.lock:
            STATE.pending_time = (dt, time.time())
            STATE.sync = {"state": "pending", "text": "已排队，等待 ACK,TIME", "at": now_text()}

        try:
            if isinstance(WORKER, SerialWorker):
                WORKER.send_resync(8)
                WORKER.send_line("TIME,%s\r\n" % dt.strftime("%Y%m%d%H%M%S"))
            else:
                # 演示模式直接回一个 ACK
                def demo_ack():
                    time.sleep(0.4)
                    STATE.on_line("ACK,TIME,OK,%s" % dt.strftime("%Y-%m-%d %H:%M:%S"), time.time())
                threading.Thread(target=demo_ack).start()
        except Exception as exc:
            with STATE.lock:
                STATE.sync = {"state": "error", "text": str(exc), "at": now_text()}
                STATE.pending_time = None
            return self._send(500, json.dumps({"queued": False, "error": str(exc)}))

        # 202：只是排队成功，不代表校时成功
        return self._send(202, json.dumps({"queued": True, "sent": dt.strftime("%Y-%m-%d %H:%M:%S")}))

    def _serve_file(self, name, ctype):
        path = os.path.join(WEB_DIR, name)
        if not os.path.exists(path):
            return self._send(404, "missing " + name, "text/plain; charset=utf-8")
        with open(path, "rb") as f:
            self._send(200, f.read(), ctype)


def list_ports():
    try:
        from serial.tools import list_ports as lp
        return [{"device": p.device, "desc": p.description} for p in lp.comports()]
    except Exception:
        return []


WORKER = None


def lan_ip():
    """取本机对外 IPv4（UDP connect 不会真的发包）"""
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.settimeout(0.3)
        s.connect(("8.8.8.8", 80))
        ip = s.getsockname()[0]
        s.close()
        return ip
    except Exception:
        try:
            return socket.gethostbyname(socket.gethostname())
        except Exception:
            return "127.0.0.1"


def main():
    global WORKER
    ap = argparse.ArgumentParser(description="实验七上位机：串口网关 + HTTP 服务")
    ap.add_argument("--port", help="串口，例如 COM5")
    ap.add_argument("--auto", action="store_true", help="自动选择第一个可用串口")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--http-port", type=int, default=8765)
    ap.add_argument("--bind", default="0.0.0.0", help="监听地址，默认 0.0.0.0（手机可访问）")
    ap.add_argument("--demo", action="store_true", help="无硬件演示模式")
    ap.add_argument("--list", action="store_true", help="列出串口后退出")
    args = ap.parse_args()

    if args.list:
        for p in list_ports():
            print(p["device"], " ", p["desc"])
        return 0

    if not args.demo:
        try:
            import serial  # noqa: F401
        except ImportError:
            print("[X] 缺少 pyserial：先运行  py -m pip install pyserial", file=sys.stderr)
            print("    只想看网页效果可以加 --demo", file=sys.stderr)
            return 2

    if args.auto and not args.port:
        ports = list_ports()
        if not ports:
            print("[X] 没找到任何串口：开发板没插，或者 USB 串口驱动没装。", file=sys.stderr)
            print("    想先看网页效果：python server.py --demo", file=sys.stderr)
            return 2
        # 优先挑 USB 转串口，避免选中主板自带的 COM1
        keys = ("usb", "ch340", "ch341", "cp210", "ft232", "silicon", "stlink", "stm")
        chosen = ports[0]
        for p in ports:
            d = (p.get("desc") or "").lower()
            if any(k in d for k in keys):
                chosen = p
                break
        args.port = chosen["device"]
        print("自动选择串口: %s  (%s)" % (args.port, chosen["desc"]))
        others = [p["device"] for p in ports if p["device"] != args.port]
        if others:
            print("  其它串口: %s —— 如果选错了，用 --port 指定" % ", ".join(others))

    if args.demo:
        WORKER = DemoWorker(STATE)
    else:
        if not args.port:
            print("请指定 --port COMx（或 --auto / --demo）", file=sys.stderr)
            return 2
        WORKER = SerialWorker(STATE, args.port, args.baud)
    WORKER.start()

    ip = lan_ip()
    print("")
    print("  本机:  http://127.0.0.1:%d" % args.http_port)
    print("  手机:  http://%s:%d    <- 手机连同一个热点/路由器，浏览器打开这个" % (ip, args.http_port))
    print("  串口:  %s" % ("DEMO（合成数据）" if args.demo else args.port))
    print("")
    print("  手机打不开：1) 手机和电脑是否同一网段  2) 防火墙是否放行 8765（管理员运行 allow_firewall.cmd）")
    print("")

    httpd = ThreadingHTTPServer((args.bind, args.http_port), Handler)
    httpd.daemon_threads = True
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        WORKER.stop()
        httpd.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
