python os_simulator_gui.py@echo off
chcp 65001 >nul
echo ===== 编译进程调度模拟器 =====
"C:\Users\11245\Desktop\大三上学期\编译原理\mingw64\bin\gcc.exe" scheduler.c -o scheduler.exe -Wall
if errorlevel 1 (
    echo.
    echo [编译失败] 请检查上方错误信息
    pause
) else (
    echo.
    echo [编译成功] scheduler.exe 已生成！
    echo.
    echo 运行程序请输入: scheduler
    pause
)
