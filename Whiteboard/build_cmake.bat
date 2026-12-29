@echo off
REM ============================================================
REM Qt5 工业级白板工具 - CMake + VS2017 编译脚本
REM ============================================================

setlocal

REM ---- 修改为你的 Qt 安装路径 ----
set QT5_DIR=C:\Qt\5.15.2\msvc2017_64\lib\cmake\Qt5

REM ---- VS2017 环境变量 ----
set VCVARS="C:\Program Files (x86)\Microsoft Visual Studio\2017\Community\VC\Auxiliary\Build\vcvars64.bat"
call %VCVARS% 2>nul

if not exist cmake_build mkdir cmake_build
cd cmake_build

echo 配置 CMake 工程...
cmake .. -G "Visual Studio 15 2017 Win64" ^
    -DQt5_DIR="%QT5_DIR%" ^
    -DCMAKE_BUILD_TYPE=Release

echo 开始编译...
cmake --build . --config Release --parallel

if %ERRORLEVEL% == 0 (
    echo.
    echo ======================================================
    echo  编译成功！
    echo  输出文件：cmake_build\bin\Release\Whiteboard.exe
    echo ======================================================
) else (
    echo 编译失败，错误码：%ERRORLEVEL%
)

cd ..
endlocal
pause
