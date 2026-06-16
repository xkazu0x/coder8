@echo off
setlocal enabledelayedexpansion
cd /D "%~dp0"

:: --- unpack arguments ---------------------------------------
for %%a in (%*) do set "%%a=1"
if not "%msvc%"=="1" if not "%llvm%"=="1" set msvc=1
if not "%release%"=="1" set debug=1
if "%debug%"=="1"   set release=0 && echo [debug mode]
if "%release%"=="1" set debug=0 && echo [release mode]
if "%msvc%"=="1"    set llvm=0 && echo [msvc compile]
if "%llvm%"=="1"    set msvc=0 && echo [llvm compile]

:: --- unpack command line build arguments---------------------
set auto_compile_flags=
if "%asan%"=="1"   set auto_compile_flags=%auto_compile_flags% -fsanitize=address && echo [asan enabled]
if "%ubsan%"=="1"  set auto_compile_flags=%auto_compile_flags% -fsanitize=undefined && echo [ubsan enabled]

:: --- compile/link definitions--------------------------------
set cl_common=      /I..\src\ /nologo /GR- /EHa- /Gm- /FC /Z7 /Oi /GS- /std:c11 /D_CRT_SECURE_NO_WARNINGS /W4 /wd4100 /wd4200 /wd4310 /wd4702
set cl_debug=       call cl /Od /Ob1 /DBUILD_DEBUG=1 %cl_common% %auto_compile_flags%
set cl_release=     call cl /O2 /DBUILD_DEBUG=0 %cl_common% %auto_compile_flags%
set cl_link=        /link /INCREMENTAL:NO /OPT:REF
set cl_dll=         /LD
set cl_out=         /out:
set llvm_common=   -I../src/ -std=c11 -D_CRT_SECURE_NO_WARNINGS -Wall -Wextra -Wno-unused-function -Wno-unused-variable -Wno-unused-parameter -Wno-initializer-overrides -Wno-missing-braces -Wno-switch
set llvm_debug=    call clang -O0 -g -DBUILD_DEBUG=1 %llvm_common%
set llvm_release=  call clang -O2 -g -DBUILD_DEBUG=0 %llvm_common%
set llvm_link=     -Xlinker /OPT:REF
set llvm_dll=      -shared
set llvm_out=      -o

:: --- per-build settings -------------------------------------
set link_icon=logo.res
if "%msvc%"=="1" set rc=call rc
if "%llvm%"=="1" set rc=call llvm-rc

:: --- choose compile/link ------------------------------------
if "%msvc%"=="1"    set compile_debug=%cl_debug%
if "%msvc%"=="1"    set compile_release=%cl_release%
if "%msvc%"=="1"    set compile_link=%cl_link%
if "%msvc%"=="1"    set compile_dll=%cl_dll%
if "%msvc%"=="1"    set out=%cl_out%
if "%llvm%"=="1"    set compile_debug=%llvm_debug%
if "%llvm%"=="1"    set compile_release=%llvm_release%
if "%llvm%"=="1"    set compile_link=%llvm_link%
if "%llvm%"=="1"    set compile_dll=%llvm_dll%
if "%llvm%"=="1"    set out=%llvm_out%
if "%debug%"=="1"   set compile=%compile_debug%
if "%release%"=="1" set compile=%compile_release%

:: --- prep directories ---------------------------------------
if "%clean%"=="1" rmdir /s /q build
if not exist build mkdir build

:: --- produce logo icon file ---------------------------------
REM pushd build
REM %rc% /nologo /fo logo.res ..\data\icons\logo.rc || exit /b 1
REM popd

:: --- build everything ---------------------------------------
pushd build
%compile% ..\src\katharsis_main.c %compile_link% %out%katharsis.exe || exit /b 1
if "%run%"=="1" call katharsis.exe
popd
