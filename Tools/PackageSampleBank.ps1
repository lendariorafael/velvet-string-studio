param(
    [Parameter(Mandatory = $true)][string] $Archive,
    [Parameter(Mandatory = $true)][string] $License,
    [Parameter(Mandatory = $true)][string] $WorkDirectory,
    [Parameter(Mandatory = $true)][string] $PackageDirectory,
    [Parameter(Mandatory = $true)][string] $AcousticDirectory
)

$ErrorActionPreference = "Stop"
$expanded = Join-Path $WorkDirectory "expanded"
$stage = Join-Path $WorkDirectory "stage"
New-Item -ItemType Directory -Force -Path $expanded, $stage, $PackageDirectory | Out-Null
Expand-Archive -LiteralPath $Archive -DestinationPath $expanded

$maps = @(Get-ChildItem -LiteralPath $expanded -Recurse -File -Filter "ord.sfz")
$primary = $maps | Where-Object { $_.Directory.Name -eq "maps_green" } | Select-Object -First 1
$secondary = $maps | Where-Object { $_.Directory.Name -eq "maps_black" } | Select-Object -First 1
if (-not $primary -or -not $secondary) {
    throw "The expected region maps were not found in the archive."
}

$root = $primary.Directory.Parent.Parent.Parent.FullName
$mapDestination = Join-Path $stage "Maps"
New-Item -ItemType Directory -Force -Path $mapDestination | Out-Null
Copy-Item -LiteralPath $primary.FullName -Destination (Join-Path $mapDestination "primary.sfz")
Copy-Item -LiteralPath $secondary.FullName -Destination (Join-Path $mapDestination "secondary.sfz")

$copied = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
foreach ($map in @($primary, $secondary)) {
    foreach ($line in (Get-Content -LiteralPath $map.FullName)) {
        $line = $line.Trim()
        if ($line -notmatch "^sample=") { continue }
        if ($line -notmatch "^sample=[.][.]/Samples/(.+)$") {
            throw "Unexpected sample reference in region map."
        }
        $relative = $Matches[1].Trim()
        if ($relative.Contains("..")) { throw "Unexpected sample path." }
        if (-not $copied.Add($relative)) { continue }
        $source = Join-Path (Join-Path $root "Samples") $relative
        if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
            throw "A referenced audio file is missing: $relative"
        }
        $destination = Join-Path (Join-Path $stage "Samples") $relative
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $destination) | Out-Null
        Copy-Item -LiteralPath $source -Destination $destination
    }
}
if ($copied.Count -eq 0) { throw "No audio files were copied." }
Copy-Item -LiteralPath $License -Destination (Join-Path $stage "LICENSE.txt")
& (Join-Path $PSScriptRoot "PackageAcoustics.ps1") -SourceDirectory $AcousticDirectory -StageDirectory $stage
Compress-Archive -Path (Join-Path $stage "*") -DestinationPath (Join-Path $PackageDirectory "SampleBank.zip") -CompressionLevel Fastest
Copy-Item -LiteralPath (Join-Path $PSScriptRoot "InstallSampleBank.cmd") -Destination (Join-Path $PackageDirectory "Install Sample Bank.cmd")
Write-Host "Packaged $($copied.Count) audio files."
