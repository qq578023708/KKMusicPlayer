@echo off
setlocal
set "VS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
call "%VS%" >nul 2>&1
cd /d "%~dp0"
cl /nologo /utf-8 /EHsc /I..\..\include test_plugin.cpp /Fe:test_plugin.exe /link kernel32.lib
endlocal
