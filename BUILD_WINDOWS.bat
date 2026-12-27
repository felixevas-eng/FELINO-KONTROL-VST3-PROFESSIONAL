@echo off
cd /d "%~dp0"
cmake -B build -A x64 -DFELINO_TESTS=ON || goto :error
cmake --build build --config Release --parallel || goto :error
build\FelinoKontrolTests_artefacts\Release\FelinoKontrolTests.exe || goto :error
echo.
echo Plugin creado en: build\FelinoKontrol_artefacts\Release\VST3
pause
exit /b 0
:error
echo Ha fallado la compilacion o una prueba. Revisa los mensajes anteriores.
pause
exit /b 1
