@echo off
cd /d "%~dp0"
start "Black - server" "Release\Gomoku.exe" host
timeout /t 1 /nobreak >nul
start "White - client" "Release\Gomoku.exe" 127.0.0.1
