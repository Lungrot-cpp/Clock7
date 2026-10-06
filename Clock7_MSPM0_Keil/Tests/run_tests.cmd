@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
pushd "%~dp0"
cl /nologo /std:c11 /W4 /WX /O2 /I..\App test_clock7.c ..\App\clock7.c /Fe:test_clock7.exe > host_build.log 2>&1
if errorlevel 1 (type host_build.log & popd & exit /b 1)
test_clock7.exe > test_results.txt 2>&1
set C7_TEST_EXIT=%errorlevel%
type test_results.txt
popd
exit /b %C7_TEST_EXIT%
