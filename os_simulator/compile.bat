@echo off
chcp 65001 >nul
echo.
echo ========================================
echo   操作系统模拟器综合系统 - 编译脚本
echo ========================================
echo.
gcc main.c module_scheduler.c module_memory.c module_fs.c ^
    -o os_simulator.exe ^
    -std=c99 ^
    -Wall ^
    -Wextra ^
    -O2 ^
    -fexec-charset=GBK ^
    -finput-charset=UTF-8 ^
    %*

if %errorlevel% equ 0 (
    echo.
    echo [成功] 编译完成！运行: os_simulator.exe
    echo.
) else (
    echo.
    echo [失败] 编译出错，请检查代码。
    echo.
)
