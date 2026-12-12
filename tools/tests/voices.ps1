#requires -Version 5.1
param([string]$GameDir='D:\Games\Warfare')
$ErrorActionPreference='Stop'
$root=Join-Path $PSScriptRoot '..\..\basis'
$sounds=Join-Path $GameDir 'basis\sounds'
if (!(Test-Path -LiteralPath $sounds -PathType Container)) { throw "No game sounds in $GameDir" }
$doc=[xml]::new()
$doc.XmlResolver=$null
$doc.Load((Join-Path $root 'scripts\species\voices.xml'))
$pmc = $doc.SelectNodes("//*[local-name()='Row'][*[local-name()='Cell'][1]='us_pmc']")
if ($pmc.Count -ne 1) { throw 'Expected a single us_pmc voice profile' }
$clips = @{}
foreach ($match in [regex]::Matches($pmc[0].OuterXml,'voices/([\w-]+)/([\w-]+)')) {
    if ($match.Groups[1].Value -eq 'death') { continue }
    if ($match.Groups[1].Value -ne 'ru_sso_01') { throw "Wrong PMC voice: $($match.Value)" }
    $clips[$match.Groups[2].Value] = $true
}
if ($clips.Count -ne 62) { throw "Unexpected number of PMC clips: $($clips.Count)" }
foreach ($id in $clips.Keys) {
    $path = Join-Path $root "sounds\voices\ru_sso_01\$id.wav"
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing PMC audio in mod: $id" }
}
$seen=@{}
foreach ($cell in $doc.GetElementsByTagName('Data')) {
    foreach ($match in [regex]::Matches($cell.InnerText,'voices/[\w-]+/[\w-]+')) {
        $name=$match.Value + '.wav'
        if ($seen.ContainsKey($name)) { continue }
        $seen[$name]=$true
        if (!(Test-Path -LiteralPath (Join-Path $root "sounds\$name") -PathType Leaf) -and
            !(Test-Path -LiteralPath (Join-Path $sounds $name) -PathType Leaf)) { throw "Missing $name" }
    }
}
if (!$seen.Count) { throw 'Empty voice catalog' }
Write-Host "Voice references OK: $($seen.Count) distinct WAV files. Language not checked."
