@echo off
setlocal EnableExtensions DisableDelayedExpansion
chcp 65001 >nul
set "ENTRY=%~dp0start.py"
set "RUNNER="
if exist "%~dp0..\..\.local\flash-python.txt" set /p "RUNNER="<"%~dp0..\..\.local\flash-python.txt"
if exist "%~dp0..\..\.venv\Scripts\python.exe" set "RUNNER=%~dp0..\..\.venv\Scripts\python.exe"
if exist "%~dp0..\..\.local\flash-env\Scripts\python.exe" set "RUNNER=%~dp0..\..\.local\flash-env\Scripts\python.exe"
if defined CYBERBOX_PYTHON set "RUNNER=%CYBERBOX_PYTHON%"
if not exist "%RUNNER%" goto find_python
"%RUNNER%" -X utf8 -B "%ENTRY%" %*
goto finish
:find_python
where py.exe >nul 2>&1
if errorlevel 1 goto try_python
py -3 -X utf8 -B "%ENTRY%" %*
goto finish
:try_python
python -X utf8 -B "%ENTRY%" %*
:finish
if not errorlevel 1 exit /b 0
echo.
echo 启动失败。请确认已安装含 Tcl/Tk 的 Python 3.8 或更新版本，详见 tools\README.md。
if /i not "%~2"=="--check" pause
exit /b 1
