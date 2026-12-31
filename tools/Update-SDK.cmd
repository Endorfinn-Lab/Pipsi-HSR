@echo off
setlocal
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Update-SDK.ps1" %*
exit /b %ERRORLEVEL%
