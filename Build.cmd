@echo off
setlocal DisableDelayedExpansion
set "engine=%ProgramFiles%\Epic Games\UE_5.9\Engine"
if /I "%~1"=="-Engine" set "engine=%~2"
set "python=%engine%\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
if not exist "%python%" goto missing
"%python%" -I -B -X utf8 "%~dp0Tools\build.py" %*
set "result=%errorlevel%"
if not "%result%"=="0" echo Build failed. Check the messages above and INSTALL.md.
goto finish
:missing
echo Missing UE Python 3.13. Specify the UE 5.9 Engine folder as the first option with -Engine.
set "result=1"
:finish
if "%~1"=="" pause
exit /b %result%
