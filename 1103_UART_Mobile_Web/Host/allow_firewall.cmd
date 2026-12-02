@echo off
chcp 936 >nul
echo 正在为 8765 端口添加 Windows 防火墙入站规则（需要管理员权限）...
netsh advfirewall firewall delete rule name="SparkDHT11Web" >nul 2>nul
netsh advfirewall firewall add rule name="SparkDHT11Web" dir=in action=allow protocol=TCP localport=8765
if errorlevel 1 (
  echo.
  echo [X] 添加失败：请右键本文件 -^> 以管理员身份运行
) else (
  echo.
  echo [OK] 已允许 TCP 8765 入站，手机现在可以访问了
)
pause
