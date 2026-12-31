param([ValidateSet('arm64', 'x64')][string]$Arch)

$ErrorActionPreference = 'Stop'
if ([Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString() -ne $Arch) {
    throw 'Test runner and target architecture differ'
}
$checkSize = $env:GITHUB_ACTIONS -eq 'true'
$root = Join-Path ([Environment]::GetFolderPath('ApplicationData')) 'Pagehound'
$settings = Join-Path $root 'Desktop'
if (Test-Path -LiteralPath $settings) { throw 'Requires a fresh Pagehound profile' }
if ($checkSize) {
    if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or $env:GITHUB_JOB -ne 'smoke' -or $env:RUNNER_ARCH -ne $Arch) {
        throw 'Window checks require the native hosted installer job'
    }
    if (Test-Path -LiteralPath $root) { throw 'Requires a clean roaming data folder' }
    Add-Type -Path "$PSScriptRoot\WindowProbe.cs"
}

function Close-PagehoundWindow($Process) {
    # Let the application process the configure event before WM_CLOSE.
    Start-Sleep -Milliseconds 1000
    if (!$Process.CloseMainWindow() -or !$Process.WaitForExit(15000) -or $Process.ExitCode -ne 0) {
        throw 'Pagehound did not exit normally'
    }
}

$setup = (Resolve-Path "dist\Pagehound-Windows-$Arch-Setup.exe").Path
$app = "$env:LOCALAPPDATA\Programs\Pagehound"
$shortcut = [IO.Path]::Combine([Environment]::GetFolderPath('Programs'), 'Pagehound.lnk')
$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\PagehoundDesktop'
if ((Test-Path $app) -or (Test-Path $key) -or (Test-Path $shortcut)) { throw 'Requires clean runner' }

function Test-Installer($Path) {
    $process = Start-Process $Path -ArgumentList '/S' -Wait -PassThru
    if ($process.ExitCode -ne 0) { throw "$Path exited with $($process.ExitCode)" }
}

# Check a fresh install and an in-place reinstall before removing it.
Test-Installer $setup
Test-Installer $setup
foreach ($path in @($shortcut, $key, "$app\assets\pagehound.png", "$app\assets\appearance.json", "$app\PRIVACY.md")) {
    if (!(Test-Path $path)) { throw "Missing $path" }
}
$expected = if ($Arch -eq 'arm64') { 0xaa64 } else { 0x8664 }
foreach ($file in @('Pagehound.exe', 'PagehoundAudio.dll', 'SDL2.dll')) {
    $bytes = [IO.File]::ReadAllBytes("$app\$file")
    $offset = [BitConverter]::ToInt32($bytes, 0x3c)
    if ([BitConverter]::ToUInt16($bytes, $offset + 4) -ne $expected) { throw "Wrong architecture for $file" }
}
if (Test-Path "$app\fixtures") { throw "Unexpected sample library" }
$audio = Start-Process "$app\Pagehound.exe" -ArgumentList "--check-audio", "fixtures/audio" -WorkingDirectory $PWD -PassThru
if (!$audio.WaitForExit(30000) -or $audio.ExitCode -ne 0) { throw "Decoder test failed" }
if ($checkSize) { New-Item -ItemType Directory -Path $root | Out-Null }
$process = $null
try {
    $process = Start-Process "$app\Pagehound.exe" -WorkingDirectory $env:TEMP -PassThru
    if ($process.WaitForExit(6000)) { throw "Launch failed with $($process.ExitCode)" }
    $process.Refresh()
    if (!$process.MainWindowHandle.ToInt64()) { throw 'No Pagehound window' }
    $retry = Start-Process $setup -ArgumentList '/S' -Wait -PassThru
    if ($retry.ExitCode -eq 0 -or !(Test-Path "$app\Pagehound.exe")) { throw 'Expected locked app protection' }
    if ($checkSize) {
        [WindowProbe]::Check($process, 640, 408, $true)
        Close-PagehoundWindow $process
        $size = Get-Content -Raw -LiteralPath "$settings\window.json" | ConvertFrom-Json
        if ([Math]::Abs($size.width - 640) -gt 1 -or [Math]::Abs($size.height - 408) -gt 1) {
            throw 'Window dimensions were not saved'
        }
        $process = Start-Process "$app\Pagehound.exe" -WorkingDirectory $env:TEMP -PassThru
        [WindowProbe]::Check($process, $size.width, $size.height, $false)
        Close-PagehoundWindow $process
        Write-Host "Restored $($size.width) x $($size.height) points on $Arch"
    }
} finally {
    if ($process -and !$process.HasExited) { $process.Kill(); $process.WaitForExit() }
    if ($checkSize) { Remove-Item -LiteralPath $root -Recurse -Force }
    Test-Installer "$app\Uninstall.exe"
}
for ($i = 0; $i -lt 30 -and ((Test-Path $app) -or (Test-Path $shortcut) -or (Test-Path $key)); $i++) {
    Start-Sleep -Milliseconds 500
}
if ((Test-Path $app) -or (Test-Path $shortcut) -or (Test-Path $key)) { throw 'Uninstall incomplete' }
