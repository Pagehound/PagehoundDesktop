param([ValidateSet('arm64', 'x64')][string]$Arch)

$ErrorActionPreference = 'Stop'
if ([Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString() -ne $Arch) {
    throw 'Test runner and target architecture differ'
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
$process = Start-Process "$app\Pagehound.exe" -WorkingDirectory $env:TEMP -PassThru
try {
    if ($process.WaitForExit(6000)) { throw "Launch failed with $($process.ExitCode)" }
    $process.Refresh()
    if (!$process.MainWindowHandle.ToInt64()) { throw 'No Pagehound window' }
    $retry = Start-Process $setup -ArgumentList '/S' -Wait -PassThru
    if ($retry.ExitCode -eq 0 -or !(Test-Path "$app\Pagehound.exe")) { throw 'Expected locked app protection' }
} finally {
    if (!$process.HasExited) { $process.Kill(); $process.WaitForExit() }
}
Test-Installer "$app\Uninstall.exe"
for ($i = 0; $i -lt 30 -and ((Test-Path $app) -or (Test-Path $shortcut) -or (Test-Path $key)); $i++) {
    Start-Sleep -Milliseconds 500
}
if ((Test-Path $app) -or (Test-Path $shortcut) -or (Test-Path $key)) { throw 'Uninstall incomplete' }
