# Windows PowerShell 5.1. Read-only. Use -Root <fixture directory> for isolated tests.
param([string]$Root = (Join-Path $PSScriptRoot '..\basis'))

$ErrorActionPreference = 'Stop'
$ss = 'urn:schemas-microsoft-com:office:spreadsheet'
$counts = @{ errors=0; warnings=0; xml=0; maps=0; triggers=0; switches=0; members=0; items=0 }
$catalog = @{}
$members = [Collections.Generic.List[object]]::new()

function Report-Issue([string]$Message, [switch]$Warn) {
    if ($Warn) {
        $counts.warnings++
        Write-Warning "$($file.FullName) - $Message"
    } else {
        $counts.errors++
        Write-Host "ERROR $($file.FullName) - $Message"
    }
}

function Add-CatalogRow($Row, $Sheet, $Number, $Key) {
    # Only the first 13 columns are relevant. Follow sparse indices rather
    # than treating the first non-empty value as an ID.
    $values = @{}
    $column = 0
    foreach ($cell in $Row.ChildNodes) {
        if ($cell.LocalName -ne 'Cell') { continue }
        $column++
        if ($cell.HasAttribute('Index',$ss)) { $column = [int]$cell.GetAttribute('Index',$ss) }
        if ($column -gt 13) { break }
        # Excel may append a Comment with its own Data inside the same Cell.
        $data = $cell.SelectSingleNode('./*[local-name()="Data"]')
        if ($data) { $values[$column] = $data.InnerText.Trim() }
        $column += [int]$cell.GetAttribute('MergeAcross',$ss)
    }
    $id = $values[1]
    if (!$id -or $id -eq 'sysname' -or $id.StartsWith('#')) { return }
    $location = "$Sheet row $Number"
    if ($catalog[$Key].ContainsKey($id)) {
        Report-Issue "$location duplicate ID '$id' (first at $($catalog[$Key][$id].location))" -Warn:($Key -like 'locale/*')
    } else {
        $catalog[$Key][$id] = @{location=$location; title=$values[2]; description=$values[3]}
    }
    if ($Key -eq 'species/squads') {
        foreach ($i in 2..13) {
            # One slot can list alternative human IDs separated by a colon.
            foreach ($name in ($values[$i] -split ':')) {
                if ($name) { $members.Add(@{name=$name.Trim(); at="$location squad '$id' member$($i-1)"}) }
            }
        }
    }
}

function Test-Catalog {
    $file = Get-Item -LiteralPath (Join-Path $base 'scripts\species\squads.xml') -ErrorAction SilentlyContinue
    if ($members.Count -and !$catalog.ContainsKey('species/humans')) {
        Report-Issue 'Cannot check members without humans.xml'
    } else {
        foreach ($member in $members) {
            $counts.members++
            if (!$catalog['species/humans'].ContainsKey($member.name)) {
                Report-Issue "$($member.at) unknown human '$($member.name)'"
            }
        }
    }

    $path = Join-Path $base 'scripts\lua\reserves.lua'
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { return }
    $file = Get-Item -LiteralPath $path
    $kinds = @{ Squad='squads'; Tank='tanks'; Car='cars'; Heli='helicopters' }
    $reported = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    # Static inspection only. Ignore Lua comments and quoted values outside calls.
    $source = [IO.File]::ReadAllText($path,[Text.Encoding]::GetEncoding(1251))
    $pattern = @'
(?x)
  (?:--)?\[(?<equals>=*)\[ [\s\S]*? \]\k<equals>\]   # long text and block comments
| --[^\r\n]*
| "(?:\\.|[^"\\])*" | '(?:\\.|[^'\\])*'
| \badd(?<kind>Squad|Tank|Car|Heli)\s*\(\s*
  (?:(?<q>["'])(?<id>[\w.-]+)\k<q>\s*(?=[,)]))?       # computed values leave id empty
'@
    foreach ($call in [regex]::Matches($source,$pattern)) {
        if (!$call.Groups['kind'].Success) { continue }
        $line = 1 + [regex]::Matches($source.Substring(0,$call.Index),"\n").Count
        $kind = $kinds[$call.Groups['kind'].Value]
        $id = $call.Groups['id'].Value
        if (!$id) { Report-Issue "line $line cannot verify computed $kind ID" -Warn; continue }
        $counts.items++
        if (!$reported.Add("$kind/$id")) { continue }
        $where = "line $line $kind '$id'"
        $table = $catalog["species/$kind"]
        if (!$table -or !$table.ContainsKey($id)) {
            $dynamic = ($id -split '__',2)[0]
            if ($table -and $table.ContainsKey($dynamic)) {
                Report-Issue "$where dynamic variant of '$dynamic' requires runtime validation" -Warn
            } else { Report-Issue "$where missing in species/$kind.xml" }
            continue
        }
        $locale = $catalog["locale/$kind"]
        if (!$locale -or !$locale.ContainsKey($id) -or !$locale[$id].title) {
            Report-Issue "$where missing name in locale/$kind.xml" -Warn
        } elseif (!$locale[$id].description) {
            Report-Issue "$where missing description in locale/$kind.xml" -Warn
        }
    }
}

function Test-Spreadsheet([xml]$Document) {
    $key = $null
    if ($file.FullName.Substring($base.Length).Replace('\','/') -match '^/(?:scripts/)?(species|locale)/(squads|humans|cars|helicopters|tanks)\.xml$') {
        $key = "$($Matches[1])/$($Matches[2])"
        $catalog[$key] = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    }
    $ns = [System.Xml.XmlNamespaceManager]::new($Document.NameTable)
    $ns.AddNamespace('ss', $ss)
    foreach ($table in $Document.SelectNodes('//ss:Table', $ns)) {
        $sheet = $table.ParentNode.GetAttribute('Name', $ss)
        $last = 0
        foreach ($row in $table.SelectNodes('ss:Row', $ns)) {
            $index = $last + 1
            if ($row.HasAttribute('Index', $ss)) {
                $index = [int]$row.GetAttribute('Index', $ss)
                if ($index -le $last) { Report-Issue "$sheet invalid row index $index after $last" }
            }
            $last = $index
            if ($key) { Add-CatalogRow $row $sheet $last $key }
            if ($null -eq $row.SelectSingleNode('ss:Cell[@ss:Index]', $ns)) { continue }
            $column = 0
            foreach ($cell in $row.SelectNodes('ss:Cell', $ns)) {
                $next = $column + 1
                if ($cell.HasAttribute('Index', $ss)) {
                    $next = [int]$cell.GetAttribute('Index', $ss)
                    if ($next -le $column) { Report-Issue "$sheet row $last invalid column $next after $column" }
                }
                $column = $next + [int]$cell.GetAttribute('MergeAcross', $ss)
            }
        }
        # Vanilla workbooks include unused empty sheets with reserved row counts.
        if ($last -gt 0 -and $table.HasAttribute('ExpandedRowCount', $ss)) {
            $expected = [int]$table.GetAttribute('ExpandedRowCount', $ss)
            if ($last -ne $expected) { Report-Issue "$sheet ExpandedRowCount=$expected, last row=$last" }
        }
    }
}

function Test-Map([xml]$Document) {
    if ($Document.DocumentElement.LocalName -cne 'Root') { Report-Issue 'Expected Root element' }
    $ids = @{}
    foreach ($trigger in $Document.SelectNodes('//Trigger')) {
        $counts.triggers++
        $id = $trigger.GetAttribute('guid')
        if ($id -notmatch '^[0-9]+$' -or [long]$id -eq 0) { Report-Issue "Invalid Trigger guid '$id'"; continue }
        if ($ids.ContainsKey([long]$id)) { Report-Issue "Duplicate Trigger guid $id" }
        $ids[[long]$id] = $true
    }
    foreach ($action in $Document.SelectNodes('//Action[normalize-space(Name)="a_switchTriggerState"]')) {
        $counts.switches++
        $target = $action.SelectSingleNode('Param[2]')
        $source = $action.ParentNode.GetAttribute('guid')
        if ($null -eq $target -or $target.InnerText.Trim() -notmatch '^[0-9]+$') {
            Report-Issue "Trigger $source missing or invalid a_switchTriggerState target"
            continue
        }
        $id = [long]$target.InnerText.Trim()
        if ($id -eq 0) { Report-Issue "Trigger $source a_switchTriggerState target 0" -Warn }
        elseif (!$ids.ContainsKey($id)) { Report-Issue "Trigger $source refers to missing Trigger $id" }
    }
}

$base = (Get-Item -LiteralPath $Root).FullName
foreach ($file in Get-ChildItem -LiteralPath $base -File -Recurse) {
    if ($file.Extension -notin '.xml', '.triggers') { continue }
    # Match the backup and non-ASCII path exclusions in deploy.ps1.
    if ($file.FullName.Substring($base.Length) -match '\.bak_|_original\.|[^\x00-\x7F]') { continue }
    try {
        $doc = [System.Xml.XmlDocument]::new()
        $doc.XmlResolver = $null
        $doc.Load($file.FullName)
        if ($file.Extension -eq '.triggers') { $counts.maps++; Test-Map $doc }
        else { $counts.xml++; Test-Spreadsheet $doc }
    } catch { Report-Issue $_.Exception.Message }
}
Test-Catalog
if ($counts.xml + $counts.maps + $counts.errors -eq 0) { throw "No XML or .triggers files under $base" }
Write-Host "Squad members $($counts.members), reserve entries $($counts.items)"
Write-Host "XML $($counts.xml), maps $($counts.maps), triggers $($counts.triggers), switches $($counts.switches), warnings $($counts.warnings), errors $($counts.errors)"
if ($counts.errors) { exit 1 }
