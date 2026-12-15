# Run before cooking to include the trailer in the Windows build.
$ErrorActionPreference = 'Stop'
$dest = Join-Path $PSScriptRoot '..\Content\League\WaterPoloTrailer.mp4'
$expected = '51B5713049B4CBC30B2EA8ABD200A2187ECB06B0B9536A2809694A53B1D8C0B3'
if (Test-Path -LiteralPath $dest) {
    if ((Get-FileHash -LiteralPath $dest -Algorithm SHA256).Hash -ne $expected) {
        throw "A different trailer exists at $dest. Move it first to keep your copy."
    }
    Write-Host 'The trailer is already installed.'
    return
}
$tmp = [System.IO.Path]::GetTempFileName()
try {
    $url = 'https://github.com/miller-coffee/ncaa-2026-water-polo/releases/download/v0.1.0/WaterPoloTrailer.mp4'
    Invoke-WebRequest -Uri $url -OutFile $tmp -UseBasicParsing
    if ((Get-FileHash -LiteralPath $tmp -Algorithm SHA256).Hash -ne $expected) {
        throw 'The downloaded trailer failed its SHA-256 check.'
    }
    Copy-Item -LiteralPath $tmp -Destination $dest
    Write-Host "Installed $dest"
} finally {
    Remove-Item -LiteralPath $tmp -ErrorAction SilentlyContinue
}
