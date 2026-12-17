@echo off
rem ============================================================================
rem  Impulse (NINE HANDS | DSP) - compilation locale Windows
rem  Prerequis : Visual Studio 2022 (charge "Developpement Desktop en C++"), CMake 3.22+, Git
rem  Option : set JUCE_DIR=C:\chemin\vers\JUCE  (sinon JUCE 8.0.15 est telecharge automatiquement)
rem  Option : set VST3_DEST=C:\dossier\VST3     (copie du Impulse.vst3 a la fin)
rem ============================================================================
setlocal
cd /d "%~dp0"

set CMAKE_EXTRA=
if defined JUCE_DIR set CMAKE_EXTRA=-DJUCE_LOCAL_DIR="%JUCE_DIR%"

cmake -S . -B build -G "Visual Studio 17 2022" -A x64 %CMAKE_EXTRA%
if errorlevel 1 goto :err
cmake --build build --config Release --target Impulse_VST3 --parallel
if errorlevel 1 goto :err

set OUT=build\Impulse_artefacts\Release\VST3\Impulse.vst3
echo.
echo Plugin compile : %OUT%
if defined VST3_DEST (
  xcopy /E /I /Y "%OUT%" "%VST3_DEST%\Impulse.vst3" >nul && echo Copie dans %VST3_DEST%\Impulse.vst3
)
echo Done
exit /b 0

:err
echo.
echo ECHEC de la compilation
exit /b 1
