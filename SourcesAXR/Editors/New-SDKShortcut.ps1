[CmdletBinding(DefaultParameterSetName='Create')]
param(
    [Parameter(Mandatory)][string]$BinDirectory,
    [Parameter(Mandatory, ParameterSetName='Create')][string]$GameDirectory,
    [Parameter(Mandatory, ParameterSetName='Create')][string]$ProjectDirectory,
    [Parameter(Mandatory, ParameterSetName='Launch')][switch]$Launch,
    [string]$EngineExecutable = 'AdvancedXRay.exe'
)

$ErrorActionPreference = 'Stop'
if ($Launch -and !(Test-Path -LiteralPath (Join-Path $BinDirectory 'UnifiedEditor.dll') -PathType Leaf)) {
    throw 'Open SourcesAXR\engine.sln in Visual Studio 2022, select Release | x64 and build the SDK project.'
}
$Bin = (Get-Item -LiteralPath $BinDirectory).FullName
$Exe = (Get-Item -LiteralPath (Join-Path $Bin $EngineExecutable)).FullName
foreach ($Module in 'UnifiedEditor.dll','xrEProps.dll','xrEUI.dll','xrRender_R4.dll') {
    Get-Item -LiteralPath (Join-Path $Bin $Module) | Out-Null
}
$Shell = New-Object -ComObject WScript.Shell
$Path = Join-Path $Bin 'AXR SDK.lnk'
$Link = $Shell.CreateShortcut($Path)
if ($Launch) {
    if ($Link.TargetPath -eq $Exe -and $Link.WorkingDirectory -and
        (Test-Path -LiteralPath (Join-Path $Link.WorkingDirectory 'fsgame.ltx') -PathType Leaf) -and
        $Link.Arguments -match '^-sdk -sdk_project "([^"]+)"$' -and
        (Test-Path -LiteralPath $Matches[1] -PathType Container)) {
        Start-Process -FilePath $Exe -WorkingDirectory $Link.WorkingDirectory -ArgumentList $Link.Arguments
        return
    }
    Add-Type -AssemblyName System.Windows.Forms
    $Picker = New-Object System.Windows.Forms.FolderBrowserDialog
    try {
        $Picker.ShowNewFolderButton = $false
        $Picker.Description = 'Select the AXR game directory containing fsgame.ltx and the installed game data.'
        if ($Picker.ShowDialog() -ne 'OK') { return }
        $GameDirectory = $Picker.SelectedPath
        Get-Item -LiteralPath (Join-Path $GameDirectory 'fsgame.ltx') | Out-Null
        $Picker.Description = 'Select the SDK project root containing rawdata or the resource library for your game.'
        if ($Picker.ShowDialog() -ne 'OK') { return }
        $ProjectDirectory = $Picker.SelectedPath
    } finally {
        $Picker.Dispose()
    }
}
$Game = (Get-Item -LiteralPath $GameDirectory).FullName
$Project = (Get-Item -LiteralPath $ProjectDirectory).FullName
Get-Item -LiteralPath (Join-Path $Game 'fsgame.ltx') | Out-Null
$Options = '-sdk -sdk_project "{0}"' -f (Join-Path $Project '.')
$Link.TargetPath = $Exe
$Link.WorkingDirectory = $Game
$Link.Arguments = $Options
$Link.Description = 'AXR SDK | UnifiedEditor'
$Link.Save()
if ($Launch) {
    Start-Process -FilePath $Exe -WorkingDirectory $Game -ArgumentList $Options
} else {
    Write-Output $Path
}
