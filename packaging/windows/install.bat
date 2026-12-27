@echo off
rem Registers "ChapelCast Camera" with Windows so Zoom can see it.
rem Run once, as administrator, AFTER placing this folder where it will stay (e.g. C:\ChapelCast).
rem For test builds. Everyone else should use ChapelCast-Setup-x.y.z.exe.

net session >nul 2>&1
if %errorlevel% neq 0 (
  echo Please right-click install.bat and choose "Run as administrator".
  pause
  exit /b 1
)

echo Registering ChapelCast Camera (64-bit)...
"%SystemRoot%\System32\regsvr32.exe" /s "%~dp0chapelcast_vcam.dll"
if %errorlevel% neq 0 goto failed

if exist "%SystemRoot%\SysWOW64\regsvr32.exe" (
  echo Registering ChapelCast Camera (32-bit)...
  "%SystemRoot%\SysWOW64\regsvr32.exe" /s "%~dp0x86\chapelcast_vcam.dll"
  if %errorlevel% neq 0 goto failed
)

echo.
echo Done. Restart Zoom, then choose "ChapelCast Camera" as the camera.
pause
exit /b 0

:failed
echo Registration failed (error %errorlevel%).
pause
exit /b 1
