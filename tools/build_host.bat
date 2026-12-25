@echo off
call "%~dp0pc_env.bat" || exit /b 1
rem street12-nx (2026-11-28): the host build folder is REX_HOST_DIR (default out\host of this tree), configured by
rem tools\cfg_host.bat when it has no cache yet; JOBS (default 14).
if "%REX_HOST_DIR%"=="" set "REX_HOST_DIR=%~dp0..\out\host"
if "%JOBS%"=="" set "JOBS=14"
if not exist "%REX_HOST_DIR%\CMakeCache.txt" call "%~dp0cfg_host.bat" || exit /b 1
cmake --build "%REX_HOST_DIR%" --target %1 -j %JOBS%
