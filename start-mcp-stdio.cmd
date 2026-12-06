@echo off
setlocal
pushd "%~dp0" || exit /b 10
if not defined MCP_ALLOWED_ROOTS set "MCP_ALLOWED_ROOTS=%CD%"
where node >nul 2>nul
if errorlevel 1 (
  echo Node.js 20 or later was not found on PATH.
  popd
  exit /b 11
)
node "%~dp0server.mjs"
set "EXIT_CODE=%ERRORLEVEL%"
popd
exit /b %EXIT_CODE%
