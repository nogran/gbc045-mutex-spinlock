@echo off
REM Compila no Windows com a API Win32 nativa (sem winpthreads).
REM Abra o "x64 Native Tools Command Prompt for VS" e rode este arquivo
REM dentro da pasta code\.  Se nao tiver Visual Studio, usa o gcc do MinGW-w64.

where cl >nul 2>nul
if %errorlevel%==0 (
    echo Compilando com MSVC...
    cl /nologo /O2 /W3 /D_CRT_SECURE_NO_WARNINGS /Fe:bench_lock.exe bench_lock.c platform_thread_win32.c pt_spinlock.c || exit /b 1
    cl /nologo /O2 /W3 /D_CRT_SECURE_NO_WARNINGS /Fe:test_ops.exe   test_ops.c   platform_thread_win32.c pt_spinlock.c || exit /b 1
    del *.obj >nul 2>nul
    goto fim
)

where gcc >nul 2>nul
if %errorlevel%==0 (
    echo Compilando com gcc MinGW-w64 ^(sem -pthread^)...
    gcc -O2 -std=c11 -Wall -o bench_lock.exe bench_lock.c platform_thread_win32.c pt_spinlock.c || exit /b 1
    gcc -O2 -std=c11 -Wall -o test_ops.exe   test_ops.c   platform_thread_win32.c pt_spinlock.c || exit /b 1
    goto fim
)

echo Nenhum compilador encontrado. Instale o Visual Studio Build Tools ou o MinGW-w64.
exit /b 1

:fim
echo OK: bench_lock.exe e test_ops.exe gerados.
