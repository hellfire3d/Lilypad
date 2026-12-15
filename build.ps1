param(
    [string]$MinGW = 'C:\msys64\mingw64',
    [string]$Qt = 'C:\Qt\6.11.0\mingw_64'
)
$ErrorActionPreference = 'Stop'
$build = Join-Path $PSScriptRoot 'build\pc'
$originalPath = $env:Path
try {
    $env:Path = "$MinGW\bin;$originalPath"
    py -3 -B "$PSScriptRoot\tools\studio_sources.py" "$build\_deps\openrbx"
    if ($LASTEXITCODE -ne 0) { throw 'Failed to fetch OpenRBX Studio widgets.' }
    cmake -S $PSScriptRoot -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$Qt;$MinGW" "-DQT_BIN=$Qt/bin"
    if ($LASTEXITCODE -ne 0) { throw 'Configuration failed.' }
    cmake --build $build --parallel 6
    if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
    $sdlLicense = Join-Path $MinGW 'share\licenses\SDL2\LICENSE.txt'
    if (Test-Path -LiteralPath $sdlLicense) {
        Copy-Item -LiteralPath $sdlLicense -Destination (Join-Path $build 'bin\SDL2-LICENSE.txt')
    }
    Write-Output (Join-Path $build 'bin\Lilypad.exe')
    Write-Output (Join-Path $build 'bin\LilypadStudio.exe')
} finally {
    $env:Path = $originalPath
}
