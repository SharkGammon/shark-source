@echo off
rem Starts SHARK from any folder. Data is found relative to bin\gnubg.exe
rem (..\share\gnubg), so the current directory does not matter; "cd bin" is only
rem a harmless safety measure (the translation folder is looked up relative to it).
cd /d "%~dp0bin"
if errorlevel 1 (
  echo Cannot enter the folder "%~dp0bin".
  echo Please unzip the WHOLE Shark folder first, then start this file again.
  pause
  exit /b 1
)
if not exist "..\share\gnubg\gnubg.wd" (
  echo The SHARK data files were not found next to this file:
  echo   %~dp0share\gnubg\gnubg.wd
  echo Please unzip the WHOLE zip file ^(do not run SHARK from inside the zip^).
  pause
  exit /b 1
)
set "GNUBG_BOTS=%~dp0bots"
set "GNUBG_SHARKBITE=%~dp0shark_bite.ini"
start "" "%~dp0bin\gnubg.exe"