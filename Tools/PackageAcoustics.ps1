param(
    [Parameter(Mandatory = $true)][string] $SourceDirectory,
    [Parameter(Mandatory = $true)][string] $StageDirectory
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.IO.Compression.FileSystem

foreach ($instrument in @("nylon", "steel")) {
    $prefix = Join-Path $SourceDirectory $instrument
    $mapText = Get-Content -LiteralPath "$prefix.sfz" -Raw
    $archive = [System.IO.Compression.ZipFile]::OpenRead("$prefix.zip")
    try {
        $entries = [System.Collections.Generic.Dictionary[string, System.IO.Compression.ZipArchiveEntry]]::new([System.StringComparer]::OrdinalIgnoreCase)
        foreach ($entry in $archive.Entries) {
            if ($entry.Name.EndsWith(".wav", [System.StringComparison]::OrdinalIgnoreCase)) {
                if ($entries.ContainsKey($entry.Name)) { throw "Duplicate WAV filename: $($entry.Name)" }
                $entries.Add($entry.Name, $entry)
            }
        }

        $folder = if ($instrument -eq "nylon") { "AcousticNylon" } else { "AcousticSteel" }
        $sampleDir = Join-Path (Join-Path $StageDirectory "Samples") $folder
        $mapDir = Join-Path $StageDirectory "Maps"
        New-Item -ItemType Directory -Force -Path $sampleDir, $mapDir | Out-Null
        $seen = [System.Collections.Generic.HashSet[string]]::new()
        $lines = [System.Collections.Generic.List[string]]::new()
        $masterCount = 0
        $group = ""
        foreach ($line in ($mapText -split "`n")) {
            $line = $line.Trim()
            if ($line.StartsWith("<master>")) {
                $masterCount++
                if ($masterCount -gt 1) { break }
            }
            if ($line.StartsWith("<group>")) { $group = $line }
            if ($masterCount -ne 1 -or -not $line.StartsWith("<region>")) { continue }
            if ($instrument -eq "nylon" -and $group -notmatch "sw_last=24(\s|$)") { continue }
            if ($line -notmatch "^<region> key=(\d+) sample=(\S+)") { throw "Unexpected acoustic region: $line" }
            $note = [int] $Matches[1]
            $name = [System.IO.Path]::ChangeExtension($Matches[2], ".wav")
            if ($name -notmatch "Vel0([123])") { throw "Missing velocity layer: $name" }
            $layer = [int] $Matches[1]
            if (-not $seen.Add("$note-$layer")) { continue }
            if (-not $entries.ContainsKey($name)) { throw "Missing WAV: $name" }
            $entry = $entries[$name]
            [System.IO.Compression.ZipFileExtensions]::ExtractToFile($entry, (Join-Path $sampleDir $name), $false)

            if ($instrument -eq "nylon") {
                $ranges = @(@(1,42), @(43,85), @(86,127))
            } else {
                $ranges = @(@(1,48), @(49,96), @(97,127))
            }
            $range = $ranges[$layer - 1]
            $lines.Add("<region>")
            $lines.Add("sample=../Samples/$folder/$name")
            $lines.Add("key=$note")
            $lines.Add("lovel=$($range[0])")
            $lines.Add("hivel=$($range[1])")
        }
        $expected = if ($instrument -eq "nylon") { 132 } else { 135 }
        if ($seen.Count -ne $expected) { throw "Unexpected $instrument region count: $($seen.Count)" }
        [System.IO.File]::WriteAllLines((Join-Path $mapDir "$instrument.sfz"), $lines, [System.Text.UTF8Encoding]::new($false))
        Copy-Item -LiteralPath "$prefix.LICENSE" -Destination (Join-Path $StageDirectory "LICENSE-$instrument.txt")
        Write-Host "Packaged $($seen.Count) $instrument regions."
    } finally {
        $archive.Dispose()
    }
}
