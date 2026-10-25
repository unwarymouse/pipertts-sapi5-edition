@echo off
setlocal
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat"
set "HERE=%~dp0"
call "%VCVARS%" x64 >nul
pushd "%HERE%out\x64"
cl /nologo /EHsc /MT /O2 /W3 /DUNICODE /D_UNICODE "%HERE%sapiclient.cpp" /Fe:sapiclient.exe /link sapi.lib ole32.lib uuid.lib user32.lib advapi32.lib
set RC64=%errorlevel%
popd
call "%VCVARS%" x86 >nul
pushd "%HERE%out\x86"
cl /nologo /EHsc /MT /O2 /W3 /DUNICODE /D_UNICODE "%HERE%sapiclient.cpp" /Fe:sapiclient.exe /link sapi.lib ole32.lib uuid.lib user32.lib advapi32.lib
set RC32=%errorlevel%
popd
echo client x64 rc=%RC64%  x86 rc=%RC32%
exit /b 0
