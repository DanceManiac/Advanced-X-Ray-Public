@echo off
setlocal
powershell.exe -NoProfile -STA -ExecutionPolicy RemoteSigned -File "%~dp0New-SDKShortcut.ps1" -Launch -BinDirectory "%~dp0..\..\OutputDirectory\Binaries\Release"
if not errorlevel 1 exit /b 0
pause
exit /b 1
