@echo off
setlocal
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat"
set "HERE=%~dp0"
if not exist "%HERE%out\x64" mkdir "%HERE%out\x64"
if not exist "%HERE%out\x86" mkdir "%HERE%out\x86"

call "%VCVARS%" x64 >nul
if errorlevel 1 ( echo vcvars x64 failed & exit /b 1 )
pushd "%HERE%out\x64"
cl /nologo /LD /EHsc /MT /O2 /W3 /DUNICODE /D_UNICODE "%HERE%sapiprobe.cpp" /Fe:sapiprobe.dll /link /DEF:"%HERE%sapiprobe.def" sapi.lib ole32.lib uuid.lib user32.lib advapi32.lib
set RC64=%errorlevel%
popd

call "%VCVARS%" x86 >nul
if errorlevel 1 ( echo vcvars x86 failed & exit /b 1 )
pushd "%HERE%out\x86"
cl /nologo /LD /EHsc /MT /O2 /W3 /DUNICODE /D_UNICODE "%HERE%sapiprobe.cpp" /Fe:sapiprobe.dll /link /DEF:"%HERE%sapiprobe.def" sapi.lib ole32.lib uuid.lib user32.lib advapi32.lib
set RC32=%errorlevel%
popd

echo x64 rc=%RC64%  x86 rc=%RC32%
exit /b 0
