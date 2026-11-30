@echo off
rem ==========================================================================================
rem  CREA EL .EXE DE "LA ESPADA DE BOLIVAR" PARA WINDOWS
rem
rem  1. Instale Qt (Qt 6 con el kit "MinGW 64-bit" y el modulo "Qt Multimedia").
rem  2. Abra, desde el menu Inicio, la consola "Qt 6.x.x (MinGW 64-bit)".
rem  3. Escriba:  cd /d "<carpeta del proyecto>"   y luego:  crear_exe_windows.bat
rem
rem  Resultado:
rem    dist\LaEspadaDeBolivar\LaEspadaDeBolivar.exe   (carpeta lista para jugar)
rem    dist\LaEspadaDeBolivar_Windows.zip              (la misma carpeta comprimida, para compartir)
rem  La carpeta trae el .exe, la carpeta assets y las DLL de Qt: funciona en otro PC sin instalar Qt.
rem ==========================================================================================
setlocal
cd /d "%~dp0"
set "RAIZ=%~dp0"
set "BUILD=%RAIZ%build-windows"
set "DIST=%RAIZ%dist\LaEspadaDeBolivar"

where qmake >nul 2>nul
if errorlevel 1 goto sin_qt
where windeployqt >nul 2>nul
if errorlevel 1 goto sin_qt

echo.
echo [1/5] Limpiando compilaciones anteriores...
if exist "%BUILD%" rmdir /s /q "%BUILD%"
if exist "%RAIZ%dist" rmdir /s /q "%RAIZ%dist"
mkdir "%BUILD%"
cd /d "%BUILD%"

echo [2/5] Generando el Makefile con qmake (modo Release)...
qmake "%RAIZ%EspadaDeBolivar.pro" "CONFIG+=release" "CONFIG-=debug_and_release" "CONFIG-=build_all" "DESTDIR=%BUILD%\bin"
if errorlevel 1 goto fallo

echo [3/5] Compilando (puede tardar unos minutos)...
where mingw32-make >nul 2>nul
if not errorlevel 1 goto con_mingw
where jom >nul 2>nul
if not errorlevel 1 goto con_jom
nmake
goto compilado
:con_mingw
mingw32-make -j%NUMBER_OF_PROCESSORS%
goto compilado
:con_jom
jom
:compilado
if errorlevel 1 goto fallo
if not exist "%BUILD%\bin\espada_de_bolivar.exe" goto fallo

echo [4/5] Armando la carpeta del juego...
mkdir "%DIST%"
copy /y "%BUILD%\bin\espada_de_bolivar.exe" "%DIST%\LaEspadaDeBolivar.exe" >nul
xcopy "%RAIZ%assets" "%DIST%\assets\" /e /i /q /y >nul
windeployqt --release --compiler-runtime --no-translations "%DIST%\LaEspadaDeBolivar.exe"
if errorlevel 1 goto fallo
if exist "%RAIZ%LEEME_JUEGO.txt" copy /y "%RAIZ%LEEME_JUEGO.txt" "%DIST%\LEEME.txt" >nul

echo [5/5] Comprimiendo en un .zip...
powershell -NoProfile -Command "Compress-Archive -Path '%DIST%' -DestinationPath '%RAIZ%dist\LaEspadaDeBolivar_Windows.zip' -Force"

echo.
echo Listo:
echo   %DIST%\LaEspadaDeBolivar.exe
echo   %RAIZ%dist\LaEspadaDeBolivar_Windows.zip
echo.
pause
exit /b 0

:sin_qt
echo.
echo No encuentro qmake o windeployqt.
echo Abra la consola "Qt 6.x.x (MinGW 64-bit)" desde el menu Inicio y ejecute este archivo desde alli.
echo.
pause
exit /b 1

:fallo
echo.
echo Algo fallo. Revise los mensajes de arriba.
echo.
pause
exit /b 1
