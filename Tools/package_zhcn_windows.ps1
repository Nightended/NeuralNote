[CmdletBinding()]
param(
    [string]$BuildDir = (Join-Path $PSScriptRoot '../build-zhcn/standalone'),
    [string]$OutputDir = (Join-Path $PSScriptRoot '../build-zhcn/release'),
    [string]$InnoCompiler,
    [string]$ChineseMessages
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$output = [System.IO.Path]::GetFullPath($OutputDir)
$exe = Join-Path $BuildDir 'NeuralNote_artefacts/Release/Standalone/NeuralNote zh-CN.exe'
$exeInfo = Get-Item -LiteralPath $exe
if ($exeInfo.VersionInfo.FileVersion -ne '2.2.1') { throw 'Expected a 2.2.1 executable.' }

$payload = Join-Path $output 'NeuralNote-2.2.1-zh-CN-Windows-x64'
$licenseDir = Join-Path $payload 'Licenses'
New-Item -ItemType Directory -Path $licenseDir -Force | Out-Null
Copy-Item -LiteralPath $exe -Destination $payload
Copy-Item -LiteralPath (Join-Path $repo 'docs/README-zh-CN.md') -Destination $payload
$licenses = [ordered]@{
    'LICENSE' = 'NeuralNote.txt'
    'Installers/license.txt' = 'Upstream-installer.txt'
    'ThirdParty/JUCE/LICENSE.md' = 'JUCE.md'
    'ThirdParty/muscriptor.cpp/LICENSE' = 'MuScriptor.txt'
    'ThirdParty/TinySoundFont/LICENSE' = 'TinySoundFont.txt'
    'NeuralNote/Assets/Fonts/Inter-LICENSE.txt' = 'Inter.txt'
    'NeuralNote/Assets/Fonts/JetBrainsMono-OFL.txt' = 'JetBrains-Mono.txt'
    'NeuralNote/Assets/Locales/NN-Chinese-OFL.txt' = 'NN-Chinese.txt'
}
foreach ($entry in $licenses.GetEnumerator()) {
    Copy-Item -LiteralPath (Join-Path $repo $entry.Key) -Destination (Join-Path $licenseDir $entry.Value)
}

$zip = "$payload-Portable.zip"
Compress-Archive -LiteralPath $payload -DestinationPath $zip -Force

if (!$InnoCompiler) {
    $InnoCompiler = (Get-Command ISCC.exe -ErrorAction SilentlyContinue | Select-Object -First 1).Source
}
if (!$InnoCompiler) {
    $InnoCompiler = @(
        "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
        "$env:ProgramFiles\Inno Setup 7\ISCC.exe"
        "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
    ) | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
}
$artifacts = @($exeInfo.FullName, $zip)
if ($InnoCompiler) {
    $script = Join-Path $repo 'Installers/Windows/neuralnote-zhcn.iss'
    $arguments = @("/DPayloadDir=$payload", "/O$output")
    if ($ChineseMessages) {
        $arguments += "/DChineseMessages=$((Resolve-Path -LiteralPath $ChineseMessages).Path)"
    }
    & $InnoCompiler @arguments $script
    if ($LASTEXITCODE) { throw "Inno Setup compilation failed ($LASTEXITCODE)." }
    $artifacts += "$payload-Setup.exe"
} else {
    Write-Warning 'No Inno Setup compiler was found. The portable ZIP is ready.'
}
$artifacts | ForEach-Object {
    $file = Get-Item -LiteralPath $_
    '{0} *{1}' -f (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant(), $file.Name
} | Set-Content -LiteralPath (Join-Path $output 'SHA256SUMS.txt') -Encoding ascii
Get-Item -LiteralPath $artifacts
