@echo off
setlocal
cd /d "%~dp0.."
call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
if not exist Intermediate mkdir Intermediate
cl /nologo /std:c++20 /EHsc /W4 /O2 /FoIntermediate\ /Fe:Intermediate\MatchChecks.exe Tests\MatchChecks.cpp Source\WaterPolo\Match.cpp Source\WaterPolo\Simulation.cpp
if errorlevel 1 exit /b 1
Intermediate\MatchChecks.exe
