@echo off
setlocal

set "ROOT=%~dp0"
set "LAUNCHER=%ROOT%launch_frontend.ps1"

if not exist "%LAUNCHER%" (
    echo [错误] 未找到启动脚本："%LAUNCHER%"
    pause
    exit /b 1
)

powershell -NoProfile -ExecutionPolicy Bypass -File "%LAUNCHER%"

endlocal