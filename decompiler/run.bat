@echo off
rem Finds the functions and decompiles the ones it can name. Pass commands through: run.bat search "Actor"
cd /d "%~dp0"
yorune-decompile.exe %*
echo.
pause
