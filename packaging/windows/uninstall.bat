@echo off
rem Removes "ChapelCast Camera" from Windows. Run as administrator.

net session >nul 2>&1
if %errorlevel% neq 0 (
  echo Please right-click uninstall.bat and choose "Run as administrator".
  pause
  exit /b 1
)

"%SystemRoot%\System32\regsvr32.exe" /u /s "%~dp0chapelcast_vcam.dll"
if exist "%SystemRoot%\SysWOW64\regsvr32.exe" "%SystemRoot%\SysWOW64\regsvr32.exe" /u /s "%~dp0x86\chapelcast_vcam.dll"
echo ChapelCast Camera removed. You can now delete this folder.
pause
