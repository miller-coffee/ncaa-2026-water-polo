param([switch]$Capture)
$ErrorActionPreference='Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
$sw="C:\Program Files\SOLIDWORKS Corp\SOLIDWORKS\FloXpress\bin\ffmpeg.exe"
$ff="C:\Program Files\SteelSeries\GG\apps\moments\ffmpeg.exe"
$py="$env:USERPROFILE\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
$save='Builds\Windows\WaterPolo\Saved'

if($Capture){
    $exe=(Resolve-Path Builds/Windows/WaterPolo/Binaries/Win64/WaterPolo.exe).Path
    foreach($take in @("ArenaStudy","FourStudy","TrailerStudy")){
        $proc=Start-Process -FilePath $exe -ArgumentList "-$take -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -nosplash -unattended -NoVSync" -WindowStyle Hidden -Wait -PassThru
        if($proc.ExitCode){throw "$take failed"}
    }
}
& $py Tools/TrailerMix.py
if($LASTEXITCODE){throw 'Mix failed'}
& C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /optimize+ /unsafe /out:Intermediate\Trailer.exe Tools\Trailer.cs
if($LASTEXITCODE){throw 'Compositor failed'}
& .\Intermediate\Trailer.exe $sw 2>&1|Tee-Object -FilePath Intermediate/SpotRender.log
if($LASTEXITCODE){throw 'render failed'}
& $ff -v error -y -i Intermediate/Spot.mov -pix_fmt nv12 -c:v h264_qsv -b:v 25M Intermediate/SpotVideo.mp4
if($LASTEXITCODE){throw 'encode failed'}
Get-Item Intermediate/SpotVideo.mp4 |Format-Table Name,Length
& $sw -hide_banner -v error -y -i Intermediate/SpotVideo.mp4 -i Intermediate/SpotMix.wav -map 0:v:0 -map 1:a:0 -c:v copy -c:a aac -b:a 288k -metadata title="NCAA 2026 Water Polo | Game Trailer" -metadata comment="Music by melancholicgeneration694 - Stadium to Lobby" -movflags +faststart Builds/WaterPoloTrailer.mp4
if($LASTEXITCODE){throw 'Trailer mux failed'}
& $sw -hide_banner -i Builds/WaterPoloTrailer.mp4 -f null - 2>&1|Select-String 'Duration:|Stream #0:[01].*: (Video|Audio)|Lsize|error'|ForEach-Object Line
if($LASTEXITCODE){throw 'Trailer decode failed'}
Copy-Item Builds/WaterPoloTrailer.mp4 Content/League -Force -ErrorAction Stop
Copy-Item Builds/WaterPoloTrailer.mp4 Builds/Windows/WaterPolo/Content/League -Force -ErrorAction Stop
Get-Item Builds/WaterPoloTrailer.mp4|Format-Table Name,Length
