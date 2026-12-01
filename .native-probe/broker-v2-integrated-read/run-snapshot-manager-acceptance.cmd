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
cl /nologo /W4 /WX /D RAYA_SNAPSHOT_TESTING /TC snapshot-manager-acceptance.c snapshot-manager.c handle-chain.c relative-path.c /link Bcrypt.lib Advapi32.lib /OUT:snapshot-manager-acceptance.exe
if errorlevel 1 goto fail
snapshot-manager-acceptance.exe
if errorlevel 1 goto fail
del /q snapshot-manager-acceptance.exe snapshot-manager-acceptance.obj snapshot-manager.obj handle-chain.obj relative-path.obj 2>nul
popd
exit /b 0
:fail
set "RC=%ERRORLEVEL%"
del /q snapshot-manager-acceptance.exe snapshot-manager-acceptance.obj snapshot-manager.obj handle-chain.obj relative-path.obj 2>nul
popd
exit /b %RC%