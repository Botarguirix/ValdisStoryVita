@echo off
rem Doble clic: genera tu VPK rapido y la carpeta para la Vita desde tu copia de Steam (tools\convertir\convertir.sh).
chcp 65001 >nul
set "MSYS=C:\msys64"
if defined MSYS2_ROOT set "MSYS=%MSYS2_ROOT%"
if not exist "%MSYS%\usr\bin\bash.exe" (
  echo No encuentro MSYS2 en %MSYS%. Instalalo desde https://www.msys2.org y vuelve a ejecutar este archivo.
  pause
  exit /b 1
)
set MSYSTEM=UCRT64
set CHERE_INVOKING=1
cd /d "%~dp0"
if "%~1"=="" (
  "%MSYS%\usr\bin\bash.exe" -l tools/convertir/convertir.sh
) else (
  "%MSYS%\usr\bin\bash.exe" -l tools/convertir/convertir.sh "%~1"
)
echo.
pause
