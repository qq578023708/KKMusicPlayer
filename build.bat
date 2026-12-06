@echo off
setlocal

set "SCRIPT_DIR=%~dp0"
set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"
if "%QT_ROOT%"=="" set "QT_ROOT=C:\Qt\6.8.3\msvc2022_64"

rem MSBuild fails when proxy variables differ only by case.
set "HTTPS_PROXY="
set "https_proxy="
set "HTTP_PROXY="
set "http_proxy="

if not exist "%QT_ROOT%\lib\cmake" (
    echo [ERROR] Qt not found at %QT_ROOT%.
    echo Set QT_ROOT to your Qt MSVC 64-bit install, e.g. C:\Qt\6.8.3\msvc2022_64
    exit /b 1
)

set "CMAKE_EXE="
for %%C in (cmake.exe) do set "CMAKE_EXE=%%~$PATH:C"
if "%CMAKE_EXE%"=="" set "CMAKE_EXE=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not exist "%CMAKE_EXE%" (
    echo [ERROR] cmake.exe not found.
    exit /b 1
)

"%CMAKE_EXE%" -S "%SCRIPT_DIR%" -B "%SCRIPT_DIR%\build" -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="%QT_ROOT%"
if errorlevel 1 exit /b 1

"%CMAKE_EXE%" --build "%SCRIPT_DIR%\build" --config RelWithDebInfo
if errorlevel 1 exit /b 1

echo.
echo Build finished: %SCRIPT_DIR%\build\bin\ModernMusicPlayer.exe
echo Plugins are in: %SCRIPT_DIR%\build\bin\plugins
endlocal
