# Optional offline rebuild. Run from the project in PowerShell 7. Needs Python
# with NumPy, VS C++ Build Tools and the downloaded Kokoro assets in the README.
param([string]$Python = "$env:USERPROFILE\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe")
$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot\.."
try {
    $Folder = 'Intermediate\Voices'
    foreach ($File in 'onnxruntime_c_api.h','config.json','kokoro-v1.0.onnx','voices-v1.0.bin') {
        if (!(Test-Path -LiteralPath "$Folder\$File")) { throw "Missing voice input $File" }
    }
    $Batch = @'
@echo off
call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++17 /O2 /IIntermediate\Voices /FoIntermediate\Voices\ /Fe:Intermediate\Voices\RenderVoices.exe Tools\RenderVoices.cpp
'@
    Set-Content -LiteralPath "$Folder\Build.cmd" -Value $Batch -Encoding ascii
    & "$Folder\Build.cmd"
    if ($LASTEXITCODE) { throw "Unable to compile renderer" }
    & $Python Tools\Booth.py
    if ($LASTEXITCODE) { throw "Could not plan voice cues" }
    Push-Location $Folder
    try {
        foreach ($Job in '0.txt','1.txt','2.txt','reactions.txt') {
            & .\RenderVoices.exe $Job 5
            if ($LASTEXITCODE) { throw "Voice synthesis failed for $Job" }
        }
    } finally { Pop-Location }
    & $Python Tools\Booth.py pack
    if ($LASTEXITCODE) { throw "Voice bank failed validation" }
} finally { Pop-Location }
