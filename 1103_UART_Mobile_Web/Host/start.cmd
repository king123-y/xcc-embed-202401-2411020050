@echo off
chcp 936 >nul
setlocal
cd /d "%~dp0"

set "PY="
where py >nul 2>nul && set "PY=py"
if not defined PY where python >nul 2>nul && set "PY=python"
if not defined PY (
  echo [X] 没找到 Python，请先安装 Python 3.9+ 并勾选 Add to PATH
  pause
  exit /b 1
)

rem ---- 自动检查/安装 pyserial ----
"%PY%" -c "import sys; sys.path.insert(0, r'%~dp0pylibs'); import serial" >nul 2>nul
if errorlevel 1 (
  echo.
  echo [i] 未检测到 pyserial，正在安装（约 10 秒）...
  "%PY%" -m pip install --user pyserial
  "%PY%" -c "import serial" >nul 2>nul
  if errorlevel 1 (
    echo [i] --user 方式不可用，改装到工程目录 Host\pylibs ...
    "%PY%" -m pip install --target "%~dp0pylibs" pyserial
    "%PY%" -c "import sys; sys.path.insert(0, r'%~dp0pylibs'); import serial" >nul 2>nul
  )
  if errorlevel 1 (
    echo [X] 自动安装失败，请手动执行：  "%PY%" -m pip install --user pyserial
    echo     国内网络可加镜像： -i https://pypi.tuna.tsinghua.edu.cn/simple
    pause
    exit /b 1
  )
  echo [OK] pyserial 已安装
)

echo ============================================================
echo   Spark DHT11 Web  -  上位机
echo ============================================================
echo   [1] 真机：自动选串口 + HTTP 8765
echo   [2] 演示：不需要开发板，直接看网页效果
echo   [3] 只列出串口
echo ============================================================
set "CHOICE="
set /p CHOICE=请输入 1/2/3 后回车：
if not defined CHOICE set "CHOICE=2"
if "%CHOICE%"=="1" goto real
if "%CHOICE%"=="2" goto demo
if "%CHOICE%"=="3" goto list
goto demo

:real
"%PY%" server.py --auto --http-port 8765
goto end

:demo
"%PY%" server.py --demo --http-port 8765
goto end

:list
"%PY%" server.py --list
pause
goto :eof

:end
echo.
echo 服务已退出。若手机打不开，请用管理员身份运行 allow_firewall.cmd
pause
