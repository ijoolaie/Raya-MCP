@echo off
setlocal
cd /d "%~dp0"
where cl.exe >nul 2>nul || (echo ERROR: Run from an x64 Native Tools Command Prompt.& exit /b 2)
cl.exe /nologo /W4 /WX /std:c11 /D_CRT_SECURE_NO_WARNINGS relative-path.c handle-chain.c read-frame.c root-registry.c pinned-handle-registry-focused-tests.c /Fe:pinned-handle-registry-focused-tests.exe
if errorlevel 1 exit /b %errorlevel%
pinned-handle-registry-focused-tests.exe
exit /b %errorlevel%
