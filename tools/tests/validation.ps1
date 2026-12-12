#requires -Version 5.1
# Run against a small isolated basis tree, without modifying installed or repository assets.
$ErrorActionPreference = 'Stop'
$validator = (Get-Item -LiteralPath (Join-Path $PSScriptRoot '..\validate.ps1')).FullName
$tempRoot = (Get-Item -LiteralPath ([IO.Path]::GetTempPath())).FullName
$fixture = Join-Path $tempRoot ('wto-validation-' + [guid]::NewGuid().ToString('N'))
$utf8 = [Text.UTF8Encoding]::new($false)

function Write-FixtureText([string]$RelativePath, [string]$Text) {
    [IO.File]::WriteAllText((Join-Path $fixture $RelativePath), $Text, $utf8)
}

function New-FixtureRow([string[]]$Values) {
    $cells = foreach ($value in $Values) { "<Cell><Data ss:Type='String'>$value</Data></Cell>" }
    return '<Row>' + ($cells -join '') + '</Row>'
}

function Write-FixtureTable([string]$RelativePath, [string]$Header, [string]$Body) {
    $ss = 'urn:schemas-microsoft-com:office:spreadsheet'
    $count = 1 + [regex]::Matches($Body, '<Row>').Count
    Write-FixtureText $RelativePath @"
<Workbook xmlns="$ss" xmlns:ss="$ss">
 <Worksheet ss:Name="fixture"><Table ss:ExpandedRowCount="$count">
  $Header
  $Body
 </Table></Worksheet>
</Workbook>
"@
}

function Test-ValidationResult([string]$Case, [int]$ExitCode, [int]$Warnings, [int]$Errors) {
    $lines = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $validator -Root $fixture
    $code = $LASTEXITCODE
    $output = $lines -join [Environment]::NewLine
    if ($code -ne $ExitCode -or $output -notmatch "warnings $Warnings, errors $Errors\b") {
        throw "$Case failed (exit $code). $output"
    }
    Write-Host "PASS $Case"
}

New-Item -ItemType Directory -Path $fixture | Out-Null
try {
    foreach ($dir in 'scripts\species','scripts\lua','locale','spawns') {
        New-Item -ItemType Directory -Path (Join-Path $fixture $dir) -Force | Out-Null
    }
    $humanFile = 'scripts\species\humans.xml'
    $squadFile = 'scripts\species\squads.xml'
    $shopFile = 'scripts\lua\reserves.lua'
    $localeFile = 'locale\squads.xml'
    $triggerFile = 'spawns\fixture.triggers'
    $humanHeader = New-FixtureRow @('sysname')
    $human = New-FixtureRow @('soldier')
    $squadHeader = New-FixtureRow (@('sysname') + @(1..12 | ForEach-Object { "member$_" }))
    $squad = "<Row><Cell><Data ss:Type='String'>squad</Data></Cell><Cell ss:Index='13'><Data ss:Type='String'>soldier</Data></Cell></Row>"
    $localeHeader = New-FixtureRow @('sysname','content','description')
    $shop = @"
Reserves = {
    fixture = function()
        --[[ addSquad('ignore_block', 1) ]]
        local label = "addSquad('ignore_text', 1)"
        local help = [[addSquad('ignore_long_text', 1)]]
        -- addSquad('ignore_me', 1)
        addSquad('squad', 1) -- addSquad('ignore_this_too', 1)
    end
}
"@
    $trigger = '<Root><Trigger guid="1"><Action><Name>a_switchTriggerState</Name><Param>activate</Param><Param>1</Param></Action></Trigger></Root>'
    Write-FixtureTable $humanFile $humanHeader $human
    Write-FixtureTable $squadFile $squadHeader $squad
    Write-FixtureTable $localeFile $localeHeader (New-FixtureRow @('squad','Example','Description'))
    Write-FixtureText $shopFile $shop
    Write-FixtureText $triggerFile $trigger
    Test-ValidationResult 'valid sparse sheet and commented Lua calls' 0 0 0

    Write-FixtureTable $humanFile $humanHeader ($human.Replace('</Cell>', '<Comment><Data>note</Data></Comment></Cell>'))
    Write-FixtureTable $squadFile $squadHeader ($squad.Replace('soldier','soldier:soldier'))
    Test-ValidationResult 'ignore Excel cell comments and resolve alternatives' 0 0 0
    Write-FixtureTable $humanFile $humanHeader $human

    Write-FixtureTable $squadFile $squadHeader ($squad.Replace('soldier','missing'))
    Test-ValidationResult 'unknown member12 at column 13' 1 0 1
    Write-FixtureTable $squadFile $squadHeader $squad

    Write-FixtureText $shopFile ($shop.Replace("'squad'", "'missing'"))
    Test-ValidationResult 'unknown shop item' 1 0 1
    Write-FixtureText $shopFile ($shop.Replace("'squad'", "'squad__h120'"))
    Test-ValidationResult 'dynamic variant of a known squad' 0 1 0
    Write-FixtureText $shopFile ($shop.Replace("'squad'", 'variable_id'))
    Test-ValidationResult 'computed shop item ID' 0 1 0
    Write-FixtureText $shopFile $shop

    Write-FixtureTable $humanFile $humanHeader ($human + $human)
    Test-ValidationResult 'duplicate human ID' 1 0 1
    Write-FixtureTable $humanFile $humanHeader $human

    Write-FixtureText $triggerFile ($trigger.Replace('>1<','>999<'))
    Test-ValidationResult 'unknown trigger target' 1 0 1
    Write-FixtureText $triggerFile $trigger

    Write-FixtureTable $localeFile $localeHeader (New-FixtureRow @('another','Other','Description'))
    Test-ValidationResult 'missing shop localization' 0 1 0
    Write-FixtureTable $localeFile $localeHeader (New-FixtureRow @('squad','Example'))
    Test-ValidationResult 'missing shop description' 0 1 0
} finally {
    $resolved = (Resolve-Path -LiteralPath $fixture).Path
    if ($resolved -eq $fixture -and (Split-Path -Leaf $resolved) -match '^wto-validation-[a-f0-9]{32}$') {
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
