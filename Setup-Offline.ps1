$ErrorActionPreference = 'Stop'
try {
    $clip = $env:DUST_SETUP_CLIP
    $interactive = !$clip
    if ($interactive) {
        Add-Type -AssemblyName System.Windows.Forms
        $picker = New-Object Windows.Forms.OpenFileDialog
        $picker.Title = 'Select the original LightBlack008.mov from the CinePacks sample'
        $picker.Filter = 'QuickTime movies (*.mov)|*.mov'
        if ($picker.ShowDialog() -ne 'OK') { Write-Host 'Setup cancelled.'; exit 0 }
        $clip = $picker.FileName
        $picker.Dispose()
    }
    $clip = (Resolve-Path -LiteralPath $clip).Path
    $resolve = Join-Path $env:ProgramFiles 'Blackmagic Design\DaVinci Resolve'
    if ($env:DUST_RESOLVE_DIR) { $resolve = $env:DUST_RESOLVE_DIR }
    if (!(Test-Path -LiteralPath (Join-Path $resolve 'Resolve.exe')) -and $interactive) {
        $picker = New-Object Windows.Forms.OpenFileDialog
        $picker.Title = 'Select Resolve.exe from your DaVinci Resolve installation'
        $picker.Filter = 'Resolve (Resolve.exe)|Resolve.exe'
        if ($picker.ShowDialog() -ne 'OK') { Write-Host 'Setup cancelled.'; exit 0 }
        $resolve = Split-Path -LiteralPath $picker.FileName
        $picker.Dispose()
    }
    foreach ($dll in 'avformat-60.dll','avcodec-60.dll','avutil-58.dll','swscale-7.dll') {
        if (!(Test-Path -LiteralPath (Join-Path $resolve $dll))) {
            throw 'This Resolve installation lacks the compatible decoder files. Use the standard Setup ZIP from the release page.'
        }
    }
    $bundle = Join-Path $PSScriptRoot 'LightBlackDustShuffle.ofx.bundle'
    $tools = Join-Path $PSScriptRoot 'tools'
    $temp = Join-Path $PSScriptRoot ('texture-build-' + [Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $temp | Out-Null
    try {
        $pathBefore = $env:PATH
        try {
            $env:PATH = "$resolve;$pathBefore"
            Write-Host 'Reading and cropping the 132 original frames...'
            & (Join-Path $tools 'extract_resolve.exe') $clip (Join-Path $temp 'LightBlack.rgbpack')
            if ($LASTEXITCODE -ne 0) { throw 'Frame extraction failed. Check the message above.' }
        } finally {
            $env:PATH = $pathBefore
        }
        Push-Location -LiteralPath $temp
        try {
            Write-Host 'Building fine dust cleanup masks...'
            & (Join-Path $tools 'prepare_cleanup.exe') > $null
            if ($LASTEXITCODE -ne 0) { throw 'Cleanup mask generation failed.' }
        } finally {
            Pop-Location
        }
        $resource = Join-Path $bundle 'Contents\Resources'
        New-Item -ItemType Directory -Force -Path $resource | Out-Null
        Move-Item -LiteralPath (Join-Path $temp 'LightBlackClean.rgbpack') -Destination $resource -Force
    } finally {
        foreach ($name in 'LightBlack.rgbpack','LightBlackClean.rgbpack') {
            $scratchFile = Join-Path $temp $name
            if (Test-Path -LiteralPath $scratchFile) { Remove-Item -LiteralPath $scratchFile }
        }
        Remove-Item -LiteralPath $temp
    }
    Write-Host 'Setup complete. Quit Resolve and copy the selected bundle into:'
    Write-Host 'C:\Program Files\Common Files\OFX\Plugins'
    if ($interactive) { & explorer.exe ('/select,' + [char]34 + $bundle + [char]34) }
} catch {
    Write-Host $_.Exception.Message
    exit 1
}
