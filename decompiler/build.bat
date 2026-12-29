@echo off
rem Builds yorune-decompile.exe using Git Bash and MinGW g++.
cd /d "%~dp0"
"%ProgramFiles%\Git\bin\bash.exe" build.sh
pause
