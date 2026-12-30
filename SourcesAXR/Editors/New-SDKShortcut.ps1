[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BinDirectory,
    [Parameter(Mandatory)][string]$GameDirectory,
    [Parameter(Mandatory)][string]$ProjectDirectory,
    [string]$EngineExecutable = 'AdvancedXRay.exe'
)

$ErrorActionPreference = 'Stop'
$Bin = (Get-Item -LiteralPath $BinDirectory).FullName
$Game = (Get-Item -LiteralPath $GameDirectory).FullName
$Project = (Get-Item -LiteralPath $ProjectDirectory).FullName
$Exe = (Get-Item -LiteralPath (Join-Path $Bin $EngineExecutable)).FullName
foreach ($Module in 'UnifiedEditor.dll','xrEProps.dll','xrEUI.dll','xrRender_R4.dll') {
    Get-Item -LiteralPath (Join-Path $Bin $Module) | Out-Null
}
Get-Item -LiteralPath (Join-Path $Game 'fsgame.ltx') | Out-Null
$Options = '-sdk -sdk_project "{0}"' -f (Join-Path $Project '.')
$Shell = New-Object -ComObject WScript.Shell
$Path = Join-Path $Bin 'AXR SDK.lnk'
$Link = $Shell.CreateShortcut($Path)
$Link.TargetPath = $Exe
$Link.WorkingDirectory = $Game
$Link.Arguments = $Options
$Link.Description = 'AXR SDK | UnifiedEditor'
$Link.Save()
Write-Output $Path
