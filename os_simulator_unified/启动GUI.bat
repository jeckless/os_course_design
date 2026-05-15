@echo off
chcp 65001 >nul
title 操作系统三模块融合模拟器
echo ====================================
echo   操作系统三模块融合模拟器
echo   OS-Simulator-Unified
echo ====================================
echo.
echo 正在启动 GUI...
echo.
python "%~dp0os_simulator_gui.py"
pause
