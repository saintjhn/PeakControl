$ErrorActionPreference = "Stop"

function Invoke-Checked {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Program failed with exit code $LASTEXITCODE"
    }
}

Push-Location $PSScriptRoot
try {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    $install = if (Test-Path $vswhere) {
        & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    }
    if (-not $install) {
        throw "Install Visual Studio 2022 or 2026 with Desktop development with C++ and the Windows SDK."
    }
    $vsVersion = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion
    $major = ([version]$vsVersion).Major
    $generator = switch ($major) {
        17 { "Visual Studio 17 2022" }
        18 { "Visual Studio 18 2026" }
        default { throw "Unsupported Visual Studio version $vsVersion" }
    }

    $cmake = Join-Path $install "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    if (-not (Test-Path $cmake)) {
        $cmake = (Get-Command cmake.exe -ErrorAction Stop).Source
    }
    $git = (Get-Command git.exe -ErrorAction Stop).Source
    $juceCommit = "dabd5ad13cd869cba41046947fffc8e5ce5cd662"
    if (-not (Test-Path JUCE)) {
        Invoke-Checked $git @("clone", "--depth", "1", "--branch", "8.0.17-security", "https://github.com/juce-framework/JUCE.git", "JUCE")
    }
    $actualCommit = & $git -C JUCE rev-parse HEAD
    if (($LASTEXITCODE -ne 0) -or ($actualCommit -ne $juceCommit)) {
        throw "JUCE revision differs from the pinned release."
    }

    $buildDir = "build-windows-vs$major"
    Invoke-Checked $cmake @("-S", ".", "-B", $buildDir, "-G", $generator, "-A", "x64", "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded")
    Invoke-Checked $cmake @("--build", $buildDir, "--config", "Release", "--target", "PeakControl_VST3_VST3", "--parallel", "4")
    $bundle = "$buildDir\PeakControl_VST3_artefacts\Release\VST3\PeakControl.vst3"
    $plugin = Join-Path $bundle "Contents\x86_64-win\PeakControl.vst3"
    if (-not (Test-Path $plugin -PathType Leaf)) {
        throw "Expected Windows x64 VST3 binary at $plugin"
    }
    $archive = "PeakControl-v0.2.1-windows-x64.zip"
    Compress-Archive -LiteralPath $bundle -DestinationPath $archive -Force
    Get-FileHash -Path $archive -Algorithm SHA256
}
finally {
    Pop-Location
}
