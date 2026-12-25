@echo off
call "%~dp0pc_env.bat" || exit /b 1
rem street12-nx (2026-11-28): this tree's sdk\ into REX_HOST_DIR (default out\host); rexglue.exe lands in
rem sdk\out\win-amd64, where tools\codegen.ps1 looks for it.
if "%REX_HOST_DIR%"=="" set "REX_HOST_DIR=%~dp0..\out\host"
cmake -S "%~dp0..\sdk" -B "%REX_HOST_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=Release %REX_CMAKE_COMPILERS% -DREXGLUE_ENABLE_TRACY=OFF
