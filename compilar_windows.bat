@echo off
echo ====================================================
echo   Compilando CYBER PAINTER MOMENTS VST3 (x64)
echo ====================================================
cmake -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
if %errorlevel% neq 0 exit /b %errorlevel%

cmake --build build --config Release --target CyberPainterMoments_VST3 --parallel
if %errorlevel% neq 0 exit /b %errorlevel%

echo.
echo Compilacion terminada. Tu plugin esta en:
echo build\CyberPainterMoments_artefacts\Release\VST3\CYBER PAINTER MOMENTS.vst3
pause
