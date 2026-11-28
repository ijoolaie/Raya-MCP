@echo off
setlocal
set "HERE=%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" exit /b 2
for /f "tokens=*" %%V in ('"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "VSROOT=%%V"
if not defined VSROOT exit /b 2
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b %ERRORLEVEL%
pushd "%HERE%"
cl /nologo /W4 /WX /TC snapshot-protocol-codec-tests.c read-frame.c relative-path.c /link /OUT:snapshot-protocol-codec-tests.exe
if errorlevel 1 goto fail
snapshot-protocol-codec-tests.exe
if errorlevel 1 goto fail
del /q snapshot-protocol-codec-tests.exe snapshot-protocol-codec-tests.obj read-frame.obj relative-path.obj 2>nul
popd
exit /b 0
:fail
set "RC=%ERRORLEVEL%"
del /q snapshot-protocol-codec-tests.exe snapshot-protocol-codec-tests.obj read-frame.obj relative-path.obj 2>nul
popd
exit /b %RC%
