# Builds PointLightResizer and stages an MO2-installable mod in .\dist.
# Everything (build tree, vcpkg packages, vcpkg download/binary caches) stays inside this folder.
param(
	[ValidateSet('Release', 'Debug')]
	[string]$Config = 'Release'
)
$ErrorActionPreference = 'Stop'

$root = $PSScriptRoot
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio with the C++ workload was not found.' }

Import-Module (Join-Path $vs 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null

$env:VCPKG_ROOT = Join-Path $vs 'VC\vcpkg'
$env:VCPKG_DOWNLOADS = Join-Path $root '.vcpkg\downloads'
$env:VCPKG_DEFAULT_BINARY_CACHE = Join-Path $root '.vcpkg\binary-cache'
New-Item -ItemType Directory -Force $env:VCPKG_DOWNLOADS, $env:VCPKG_DEFAULT_BINARY_CACHE | Out-Null

$buildDir = Join-Path $root "build\$Config"
cmake -S $root -B $buildDir -G Ninja `
	"-DCMAKE_BUILD_TYPE=$Config" `
	"-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake" `
	'-DVCPKG_TARGET_TRIPLET=x64-windows-static-md' `
	"-DVCPKG_INSTALLED_DIR=$root\.vcpkg\installed"
if ($LASTEXITCODE) { throw "CMake configure failed ($LASTEXITCODE)" }

cmake --build $buildDir --target PointLightResizer
if ($LASTEXITCODE) { throw "Build failed ($LASTEXITCODE)" }

# Stage mod folder: dist\PointLightResizer\SKSE\Plugins\...
$mod = Join-Path $root 'dist\PointLightResizer'
$plugins = Join-Path $mod 'SKSE\Plugins'
if (Test-Path $mod) { Remove-Item -Recurse -Force $mod }
New-Item -ItemType Directory -Force $plugins | Out-Null
Copy-Item (Join-Path $buildDir 'PointLightResizer.dll') $plugins
if (Test-Path (Join-Path $buildDir 'PointLightResizer.pdb')) { Copy-Item (Join-Path $buildDir 'PointLightResizer.pdb') $plugins }
Copy-Item (Join-Path $root 'data\PointLightResizer.ini') $plugins

$zip = Join-Path $root 'dist\PointLightResizer.zip'
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path (Join-Path $mod '*') -DestinationPath $zip
Write-Host "Built $Config -> $zip"
