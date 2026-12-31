# Build on an x64 Windows host with the Visual Studio C++ workload and LLVM.
param([switch]$NetworkTest)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
Set-Location "$PSScriptRoot\..\.."
$build = "$PWD\.blood\release\windows-x64"
$dist = "$PWD\.blood\release\dist"
$app = "$build\app"
New-Item -ItemType Directory -Force $app, $dist | Out-Null

function Expand-VerifiedPackage($Url, $Sha256, $Name) {
    $zip = "$build\$Name.zip"
    Invoke-WebRequest -Uri $Url -OutFile $zip
    if ((Get-FileHash $zip).Hash -ne $Sha256) { throw "Invalid download of $Name" }
    7z x -y $zip "-o$build\$Name" | Out-Null
}

Expand-VerifiedPackage 'https://github.com/anomalyco/blood/releases/download/v0.0.26/blood-0.0.26-windows-x86_64.zip' '99ce754484151e748bb0a02d67c5e2889c25ba56f1b1a805a28bc4d96d3f3cbb' 'compiler'
Expand-VerifiedPackage 'https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-VC.zip' 'af347939395a58b365846aaea27391e69f9ec9d4dd650d6ac40802159b418a6e' 'sdl'

$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ build tools not found' }
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
$sdl = "$build\sdl\SDL2-2.32.10"
$env:Path = "$build\compiler\bin;$env:ProgramFiles\LLVM\bin;$env:Path"
$env:INCLUDE = "$sdl\include;$env:INCLUDE"
$env:LIB = "$build;$sdl\lib\x64;$env:LIB"
$env:BLOOD_CPU = 'generic'
$env:BLOOD_CC = "$env:ProgramFiles\LLVM\bin\clang.exe"
blood --version
blood pkg fetch
git diff --exit-code HEAD -- package.lock
blood --frozen check
if ($NetworkTest) {
    python -c "import sys; sys.path.insert(0, 'tools'); import hosted_https; hosted_https.checked_folder()"
    & $env:BLOOD_CC -std=c11 tools/test-transport.c -o "$build\test-transport.exe" -lruntimeobject -luuid -luser32
    & "$build\test-transport.exe"
    $env:Path = "$app;$sdl\lib\x64;$env:Path"
    python tools/test-network --hosted
    exit $LASTEXITCODE
}
blood --frozen build --release -o "$app\Pagehound.exe"

Copy-Item assets, LICENSE, NOTICE, PRIVACY.md -Destination $app -Recurse -Force
Copy-Item "$sdl\lib\x64\SDL2.dll" $app
Copy-Item "$sdl\LICENSE.txt" "$app\SDL2-2.32.10-LICENSE.txt"
$runtime = @(Get-Item "$env:VCToolsRedistDir\x64\Microsoft.VC*.CRT\vcruntime140.dll")
if ($runtime.Count -ne 1) { throw 'Expected one x64 VC runtime' }
Copy-Item $runtime[0].FullName $app
foreach ($dep in (dumpbin /dependents "$app\PagehoundAudio.dll" "$app\Pagehound.exe" "$app\SDL2.dll")) {
    if ($dep -match '^\s*((?:vcruntime|msvcp).*\.dll)\s*$' -and !(Test-Path "$app\$($Matches[1])")) {
        throw "Missing redistributable $dep"
    }
}
magick assets/pagehound.png -define icon:auto-resize=128,64,48,32,16 "$build\Pagehound.ico"
$version = (Select-String -Path package.blood -Pattern '^    version: "([0-9.]+)"').Matches[0].Groups[1].Value
$out = "$dist\Pagehound-Windows-x64-Setup.exe"
& "${env:ProgramFiles(x86)}\NSIS\makensis.exe" /V2 /DCPU=AMD64 "/DVERSION=$version" "/DOUTPUT=$out" "/DPAYLOAD=$app" "/DAPPICON=$build\Pagehound.ico" windows\installer.nsi
7z t $out
