@echo off
rem Sets up the Windows host toolchain for building ReXGlue projects:
rem   - MSVC 14.5x headers/libs + Windows SDK (VS 18 Build Tools, vcvars64)
rem   - VS-bundled CMake 4.x and Ninja 1.13 (never the MSYS2 cmake: it mangles Windows paths)
rem   - MSYS2 clang 22 driving the MSVC ABI (-target x86_64-pc-windows-msvc), linked with lld-link
rem Usage: call tools\pc_env.bat, then run cmake with %REX_CMAKE_COMPILERS%.
rem street12-nx (2026-11-28): a PC with other folders names them in out\pc_env_local.bat (out\ is not committed):
rem VSROOT, REX_PYTHON_DIR (python.exe's folder), REX_PYTHON_EXE (forward slashes, for CMake), LLVM_BIN and
rem REX_EXTRA_PATH (put first in PATH). Unset, each keeps the base's own value below.
if exist "%~dp0..\out\pc_env_local.bat" call "%~dp0..\out\pc_env_local.bat"
if "%VSROOT%"=="" set "VSROOT=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
if "%REX_PYTHON_DIR%"=="" set "REX_PYTHON_DIR=C:\Python314"
if "%REX_PYTHON_EXE%"=="" set "REX_PYTHON_EXE=C:/Python314/python.exe"
if "%LLVM_BIN%"=="" set "LLVM_BIN=C:/devkitPro/msys2/clang64/bin"
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "PATH=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
set "PATH=%REX_PYTHON_DIR%;%PATH%"
if not "%REX_EXTRA_PATH%"=="" set "PATH=%REX_EXTRA_PATH%;%PATH%"
set REX_CMAKE_COMPILERS=-DCMAKE_C_COMPILER=%LLVM_BIN%/clang.exe -DCMAKE_CXX_COMPILER=%LLVM_BIN%/clang++.exe -DCMAKE_C_COMPILER_TARGET=x86_64-pc-windows-msvc -DCMAKE_CXX_COMPILER_TARGET=x86_64-pc-windows-msvc -DCMAKE_LINKER_TYPE=LLD -DCMAKE_RC_COMPILER=%LLVM_BIN%/llvm-rc.exe -DCMAKE_AR=%LLVM_BIN%/llvm-ar.exe "-DCMAKE_C_FLAGS=-march=x86-64-v2" "-DCMAKE_CXX_FLAGS=-march=x86-64-v2" -DPYTHON_EXECUTABLE=%REX_PYTHON_EXE% -DPython3_EXECUTABLE=%REX_PYTHON_EXE%
rem The code generator writes the loaded game image here (tools\post_codegen.py: ro_constants.py and the entry modes
rem of flush_mode_flow.py read it). Game data: never committed or distributed.
set "REXGLUE_DUMP_IMAGE=%~dp0..\out\renut_image.bin"
