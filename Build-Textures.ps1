param([Parameter(Mandatory)][string]$Clip, [switch]$Preview)
$ErrorActionPreference = 'Stop'
$clipPath = (Resolve-Path -LiteralPath $Clip).Path
$ofx = Join-Path $PSScriptRoot 'src\dust\ofx'
$bundled = Join-Path $PSScriptRoot 'LightBlackDustShuffle.ofx.bundle'
$bundle = if (Test-Path -LiteralPath $bundled) { $bundled } else { Join-Path $ofx 'build\LightBlackDustShuffle.ofx.bundle' }
if (!(Test-Path -LiteralPath (Join-Path $bundle 'Contents\Win64\LightBlackDustShuffle.ofx'))) {
    throw 'Build the OFX binary first, or extract the Windows release.'
}
function Run-Step([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed with exit code $LASTEXITCODE." }
}
Push-Location $ofx
try {
    New-Item -ItemType Directory -Force -Path assets | Out-Null
    Run-Step ffmpeg @('-hide_banner','-loglevel','error','-nostdin','-y','-i',$clipPath,'-map','0:v:0','-vf','crop=2160:2160:840:0,scale=1440:1440:in_range=tv:out_range=pc:flags=lanczos,format=rgb24','-c:v','png','-pred','mixed','-compression_level','5','-threads','8','-fps_mode','passthrough','-start_number','0','assets\LightBlack%04d.png')
    Run-Step python @('prepare_pack.py')
    if (Test-Path -LiteralPath 'prepare_cleanup.exe') {
        Run-Step '.\prepare_cleanup.exe' @()
    } else {
        Run-Step python @('generate.py')
        Run-Step cmd @('/d','/c','prepare_cleanup.cmd')
    }
    $resource = Join-Path $bundle 'Contents\Resources'
    New-Item -ItemType Directory -Force -Path $resource | Out-Null
    Copy-Item -LiteralPath 'LightBlackClean.rgbpack' -Destination $resource -Force
    if ($Preview) {
        New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot 'outputs') | Out-Null
        Run-Step python @('prepare_preview.py')
        Run-Step python @('build_preview.py')
    }
} finally {
    Pop-Location
}
