@echo off
REM ============================================================
REM Qt5 工业级白板工具 - VS2017 编译脚本
REM 使用前修改 QTDIR 和 VCVARS 路径为本机安装路径
REM ============================================================

setlocal

REM ---- 修改为你的 Qt 安装路径 ----
set QTDIR=C:\Qt\5.15.2\msvc2017_64
REM set QTDIR=C:\Qt\5.12.12\msvc2017_64

REM ---- 若上面的路径不存在，自动探测常见安装位置 ----
if not exist "%QTDIR%\bin\qmake.exe" (
    set QTDIR=
    if exist "D:\Qt\Qt5.12.12\5.12.12\msvc2017_64\bin\qmake.exe" set QTDIR=D:\Qt\Qt5.12.12\5.12.12\msvc2017_64
    if not defined QTDIR if exist "D:\Qt\5.12.12\msvc2017_64\bin\qmake.exe" set QTDIR=D:\Qt\5.12.12\msvc2017_64
    if not defined QTDIR if exist "C:\Qt\5.12.12\msvc2017_64\bin\qmake.exe" set QTDIR=C:\Qt\5.12.12\msvc2017_64
    if not defined QTDIR if exist "C:\Qt\5.15.2\msvc2017_64\bin\qmake.exe" set QTDIR=C:\Qt\5.15.2\msvc2017_64
)
if not exist "%QTDIR%\bin\qmake.exe" (
    echo ======================================================
    echo  X 找不到 Qt：%QTDIR%
    echo  请用记事本打开本文件，把 QTDIR 改成你的 Qt 安装路径
    echo ======================================================
    pause
    exit /b 1
)
echo 使用 Qt：%QTDIR%

REM ---- VS2017 环境变量初始化 ----
set VCVARS="C:\Program Files (x86)\Microsoft Visual Studio\2017\Community\VC\Auxiliary\Build\vcvars64.bat"

if not exist %VCVARS% (
    set VCVARS="C:\Program Files (x86)\Microsoft Visual Studio\2017\Professional\VC\Auxiliary\Build\vcvars64.bat"
)
if not exist %VCVARS% (
    set VCVARS="C:\Program Files (x86)\Microsoft Visual Studio\2017\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
)

echo 初始化 VS2017 编译环境...
call %VCVARS%

REM ---- 配置 Qt 路径 ----
set PATH=%QTDIR%\bin;%PATH%

echo Qt 版本信息：
qmake --version

REM ---- 创建构建目录 ----
if not exist build_msvc mkdir build_msvc
cd build_msvc

REM ---- 生成 Visual Studio 工程 ----
echo 生成 Visual Studio 2017 工程文件...
qmake -tp vc ..\Whiteboard.pro

REM ---- 直接用 MSBuild 编译 ----
echo 开始编译（Release x64）...
MSBuild Whiteboard.vcxproj /p:Configuration=Release /p:Platform=x64 /m /v:minimal
set BUILD_ERR=%ERRORLEVEL%

REM ============================================================
REM  任务15：HTTPS 已改用系统 WinHTTP（Windows Schannel）
REM  → 不再需要 OpenSSL DLL（libcrypto/libssl），
REM    也不会再出现 "TLS initialization failed"。
REM    故此处原来的 OpenSSL DLL 拷贝逻辑已移除。
REM ============================================================
echo.
echo [SSL] 豆包 API 走系统 WinHTTP（Schannel），无需 OpenSSL DLL

if %BUILD_ERR% == 0 (
    echo.
    echo ======================================================
    echo  编译成功！
    echo  输出文件：build_msvc\release\Whiteboard.exe
    echo ======================================================
) else (
    echo.
    echo ======================================================
    echo  编译失败，请检查错误信息
    echo ======================================================
)

cd ..
endlocal
pause
