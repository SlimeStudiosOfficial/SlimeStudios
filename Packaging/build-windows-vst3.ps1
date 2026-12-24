$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
function Check-Exit([string]$Task) {
    if ($LASTEXITCODE -ne 0) { throw "$Task failed: $LASTEXITCODE" }
}
function Fetch-Microsoft([string]$Uri, [string]$Path) {
    Invoke-WebRequest -Uri $Uri -OutFile $Path
    $sig = Get-AuthenticodeSignature $Path
    if ($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notmatch 'Microsoft Corporation') {
        throw "Microsoft publisher verification failed: $Path"
    }
}
python Tools/VerifyProtected.py
Check-Exit 'Protected DSP verification'
$nuget = Join-Path $PWD 'nuget'
nuget install Microsoft.Web.WebView2 -Version 1.0.2903.40 -OutputDirectory "$nuget" -NonInteractive
Check-Exit 'NuGet WebView2 SDK'
cmake -S . -B build-vst3-win -A x64 -DLIL_SLAM2_FORMATS=VST3 "-DJUCE_WEBVIEW2_PACKAGE_LOCATION=$nuget"
Check-Exit 'CMake configuration'
cmake --build build-vst3-win --config Release --parallel 3
Check-Exit 'Native build'
ctest --test-dir build-vst3-win -C Release --output-on-failure
Check-Exit 'Regression tests'
$bundle = 'build-vst3-win/LilSlam2App_artefacts/Release/VST3/Lil Slam2.vst3'
$binary = Join-Path $bundle 'Contents/x86_64-win/Lil Slam2.vst3'
if (-not (Test-Path $binary -PathType Leaf)) { throw 'Expected x64 VST3 module missing' }
python Tools/CheckPE.py "$binary"
Check-Exit 'VST3 architecture check'
New-Item -ItemType Directory -Force Packaging/dependencies, dist/windows | Out-Null
Fetch-Microsoft 'https://go.microsoft.com/fwlink/p/?LinkId=2124703' 'Packaging/dependencies/MicrosoftEdgeWebview2Setup.exe'
Fetch-Microsoft 'https://aka.ms/vc14/vc_redist.x64.exe' 'Packaging/dependencies/vc_redist.x64.exe'
$iscc = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6/ISCC.exe'
if (-not (Test-Path $iscc)) { throw 'Install Inno Setup 6.3+ before building' }
& $iscc 'Packaging/LilSlam2.iss'
Check-Exit 'Windows installer'
$setup = 'dist/windows/Lil_Slam2_3.7.6_Windows_x64_VST3_Setup.exe'
if (-not (Test-Path $setup -PathType Leaf)) { throw 'Installer missing' }
(Get-FileHash $setup -Algorithm SHA256).Hash.ToLower() + '  ' + (Split-Path $setup -Leaf) | Set-Content dist/windows/SHA256.txt
