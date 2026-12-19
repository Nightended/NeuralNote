[CmdletBinding()]
param(
    [string]$BuildDir = (Join-Path $PSScriptRoot '../build-zhcn/standalone'),
    [string]$CMake,
    [string]$VisualStudio,
    [string]$MsvcRoot,
    [string]$WindowsSdkRoot,
    [string]$LlvmBin,
    [string]$VulkanSdk = $env:VULKAN_SDK,
    [string[]]$CMakeOption,
    [ValidateSet('NeuralNote_Standalone','NeuralNote_zhcn_smoke')]
    [string]$Target = 'NeuralNote_Standalone',
    [ValidateRange(1, 128)][int]$Jobs = 6
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$build = [System.IO.Path]::GetFullPath($BuildDir)
if ($build -eq $repo) { throw 'Choose a separate CMake build directory.' }

function Find-Tool($Name) {
    (Get-Command $Name -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
}

function Require-File($Path, $Message) {
    if (!$Path -or !(Test-Path -LiteralPath $Path -PathType Leaf)) { throw $Message }
}

$git = Find-Tool git.exe
Require-File $git 'Git for Windows is required.'
$safe = $repo.Replace('\','/')
$expected = 'c24e34beba602a9628951b9400b33f41577e462a'
& $git -c "safe.directory=$safe" -C $repo merge-base --is-ancestor $expected HEAD
if ($LASTEXITCODE) { throw 'This build must use a branch based on the official v2.2.1 release.' }
foreach ($module in @('ThirdParty/JUCE','ThirdParty/muscriptor.cpp')) {
    $tree = & $git -c "safe.directory=$safe" -C $repo ls-tree $expected $module
    $expectedModule = ($tree -split '\s+')[2]
    $modulePath = Join-Path $repo $module
    $actualModule = & $git -c "safe.directory=$safe/$module" -C $modulePath rev-parse HEAD
    if ($LASTEXITCODE -or $actualModule -ne $expectedModule) {
        throw "Incorrect checkout for $module. Run git submodule update --init --recursive from the v2.2.1 branch."
    }
}

if (!$VisualStudio) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $VisualStudio = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    }
}
if (!$MsvcRoot) {
    if (!$VisualStudio) { throw 'MSVC C++ libraries are required. Pass -VisualStudio or -MsvcRoot.' }
    $MsvcRoot = Get-ChildItem -LiteralPath (Join-Path $VisualStudio 'VC/Tools/MSVC') -Directory |
        Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'bin/Hostx64/x64/cl.exe') } |
        Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1 -ExpandProperty FullName
}
Require-File (Join-Path $MsvcRoot 'lib/x64/libcmt.lib') 'MSVC x64 libraries were not found.'

if (!$WindowsSdkRoot) {
    $WindowsSdkRoot = (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots').KitsRoot10
}
$sdkVersion = Get-ChildItem -LiteralPath (Join-Path $WindowsSdkRoot 'Include') -Directory |
    Where-Object { Test-Path -LiteralPath (Join-Path $WindowsSdkRoot "bin/$($_.Name)/x64/rc.exe") } |
    Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1 -ExpandProperty Name
if (!$sdkVersion) { throw 'Windows SDK headers and the x64 resource compiler are required.' }

if (!$CMake) { $CMake = Find-Tool cmake.exe }
if (!$CMake -and $VisualStudio) { $CMake = Join-Path $VisualStudio 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe' }
Require-File $CMake 'CMake 3.24 or later is required.'
$cmakeInfo = & $CMake --version | Select-Object -First 1
if ($cmakeInfo -notmatch 'version (\d+\.\d+)' -or [version]$Matches[1] -lt [version]'3.24') {
    throw 'CMake 3.24 or later is required.'
}
Require-File (Find-Tool ninja.exe) 'Ninja must be available on PATH.'
if (!$LlvmBin -and ($clang = Find-Tool clang-cl.exe)) { $LlvmBin = Split-Path -Parent $clang }
if (!$LlvmBin -and $VisualStudio) { $LlvmBin = Join-Path $VisualStudio 'VC/Tools/Llvm/x64/bin' }
Require-File (Join-Path $LlvmBin 'clang-cl.exe') 'LLVM clang-cl is required. Upstream builds with LLVM 22.'
$linker = Join-Path $LlvmBin 'lld-link.exe'
Require-File $linker 'LLVM lld-link is required.'
if (!$VulkanSdk) { throw 'Set VULKAN_SDK or pass -VulkanSdk to enable GPU acceleration.' }
Require-File (Join-Path $VulkanSdk 'Bin/glslc.exe') 'The Vulkan SDK must contain glslc.exe.'
Require-File (Join-Path $VulkanSdk 'Lib/vulkan-1.lib') 'The Vulkan SDK x64 import library was not found.'

$env:Path = "$LlvmBin;$MsvcRoot\bin\Hostx64\x64;$WindowsSdkRoot\bin\$sdkVersion\x64;$env:Path"
$env:INCLUDE = "$MsvcRoot\include;$WindowsSdkRoot\Include\$sdkVersion\ucrt;$WindowsSdkRoot\Include\$sdkVersion\shared;$WindowsSdkRoot\Include\$sdkVersion\um;$WindowsSdkRoot\Include\$sdkVersion\winrt"
$env:LIB = "$MsvcRoot\lib\x64;$WindowsSdkRoot\Lib\$sdkVersion\ucrt\x64;$WindowsSdkRoot\Lib\$sdkVersion\um\x64"
$env:CC = 'clang-cl'
$env:CXX = 'clang-cl'
$env:RC = 'rc'
$env:VULKAN_SDK = $VulkanSdk

$options = @(
    '-DCMAKE_BUILD_TYPE=Release', '-DNEURALNOTE_ZHCN_STANDALONE=ON',
    '-DNEURALNOTE_SYMBOLS=OFF', '-DLTO=OFF', '-DNEURALNOTE_ASIO=ON',
    '-DMUSCRIPTOR_VULKAN=ON', '-DMUSCRIPTOR_CPU_VARIANTS=ON',
    "-DCMAKE_LINKER=$linker"
)

& $CMake -S $repo -B $build -G Ninja @options @CMakeOption
if ($LASTEXITCODE) { throw "CMake configure failed ($LASTEXITCODE)." }
& $CMake --build $build --target $Target --parallel $Jobs
if ($LASTEXITCODE) { throw "$Target build failed ($LASTEXITCODE)." }
if ($Target -eq 'NeuralNote_Standalone') {
    Get-Item -LiteralPath (Join-Path $build 'NeuralNote_artefacts/Release/Standalone/NeuralNote zh-CN.exe')
} else {
    Get-Item -LiteralPath (Join-Path $build 'NeuralNote_zhcn_smoke.exe')
}
