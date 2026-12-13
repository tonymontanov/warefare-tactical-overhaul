# Session-only presets for Warfare. Retain the game's XML layout and any unrelated changes.
function Set-WtoVideoOptions([string]$Xml, [hashtable]$Values, [hashtable]$Expected = @{}) {
    $doc = [xml]$Xml
    foreach ($key in $Values.Keys) {
        $nodes = $doc.SelectNodes("/GameOptions/render.$key")
        $pattern = '<render\.' + $key + '>[01]</render\.' + $key + '>'
        if ($nodes.Count -ne 1 -or [regex]::Matches($Xml,$pattern).Count -ne 1) {
            throw "Unsupported render.$key in gameoptions.xml"
        }
        if ($Expected.ContainsKey($key) -and $nodes[0].InnerText -ne $Expected[$key]) { continue }
        $Xml = $Xml -creplace $pattern, "<render.$key>$($Values[$key])</render.$key>"
    }
    return $Xml
}

function Write-WtoOptions([string]$Path, [string]$Content) {
    $temp = "$Path.$([guid]::NewGuid().ToString('N')).tmp"
    try {
        [IO.File]::WriteAllText($temp,$Content,[Text.Encoding]::GetEncoding(28591))
        [IO.File]::Replace($temp,$Path,[NullString]::Value)
    } finally {
        if ([IO.File]::Exists($temp)) { [IO.File]::Delete($temp) }
    }
}

function Invoke-WtoGraphics([string]$Profiles, [string]$Preset, [scriptblock]$Run) {
    $id = [IO.File]::ReadAllText((Join-Path $Profiles current))
    if ($id -cnotmatch '\A[0-9a-fA-F]{32}\z') { throw 'Unknown Warfare profile' }
    $path = Join-Path $Profiles "$id\gameoptions.xml"
    $marker = "$path.wto-session"
    $encoding = [Text.Encoding]::GetEncoding(28591)
    $sets = @{
        Models = @{forcedLowLOD=1}
        Shadows = @{shadows=0}
        Battle = @{forcedLowLOD=1; shadows=0}
    }
    function Restore-WtoOptions {
        $state = [IO.File]::ReadAllText($marker,$encoding)
        $name, $saved = $state -split "`n",2
        if (!$sets.ContainsKey($name)) { throw "Invalid session file $marker" }
        $original = [xml]$saved
        $values = @{}
        foreach ($key in $sets[$name].Keys) {
            $v = $original.SelectSingleNode("/GameOptions/render.$key").InnerText
            if ($v -notmatch '^[01]$') { throw "Invalid saved render.$key" }
            $values[$key] = $v
        }
        $latest = [IO.File]::ReadAllText($path,$encoding)
        $restored = Set-WtoVideoOptions $latest $values $sets[$name]
        if ($restored -cne $latest) { Write-WtoOptions $path $restored }
        [IO.File]::Delete($marker)
    }
    if ([IO.File]::Exists($marker)) { Restore-WtoOptions }
    if ($Preset -eq 'Default') { & $Run; return }
    if (!$sets.ContainsKey($Preset)) { throw "Unknown graphics preset $Preset" }
    $xml = [IO.File]::ReadAllText($path,$encoding)
    $changed = Set-WtoVideoOptions $xml $sets[$Preset]
    if ($changed -ceq $xml) { & $Run; return }
    [IO.File]::WriteAllText($marker,"$Preset`n$xml",$encoding)
    try {
        Write-WtoOptions $path $changed
        & $Run
    } finally {
        Restore-WtoOptions
    }
}
