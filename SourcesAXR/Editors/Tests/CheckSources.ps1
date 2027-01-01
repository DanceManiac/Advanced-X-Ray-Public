[CmdletBinding()]
param(
    [Parameter(Mandatory)][string] $SdkRoot,
    [string] $MSBuild = 'MSBuild.exe',
    [string] $ToolchainProps
)
$ErrorActionPreference = 'Stop'
$SdkRoot = (Resolve-Path -LiteralPath $SdkRoot).Path
$Source = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).Path
$Root = Split-Path $Source
$Project = Join-Path $Source 'Editors\SDK.vcxproj'
$Options = @('/nologo','/nr:false','/v:minimal','/p:Configuration=Release','/p:Platform=x64','/p:SDKCheckSources=true')
if ($ToolchainProps) {
    $Options += "/p:ForceImportBeforeCppTargets=$((Resolve-Path -LiteralPath $ToolchainProps).Path)"
}

# Check solution defaults without building or launching a game.
$Solution = Get-Content -LiteralPath (Join-Path $Source 'engine.sln') -Raw
$EditorProjects = @($Project)
foreach ($Name in 'xrFontGenerate','xrEUI','xrEProps','xrAI','xrLC','xrLCLight','xrDO_Light') {
    $EditorProjects += Join-Path $Source "Editors\$Name\$Name.vcxproj"
}
foreach ($OptIn in $EditorProjects) {
    [xml] $Definition = Get-Content -LiteralPath $OptIn -Raw
    $Guid = [regex]::Escape($Definition.SelectSingleNode("//*[local-name()='ProjectGuid']").InnerText)
    foreach ($Configuration in 'Release', 'Mixed', 'Debug') {
        $Key = "$Guid\.$Configuration\|x64"
        if ($Solution -notmatch "$Key\.ActiveCfg = $Configuration\|x64" -or $Solution -match "$Key\.Build\.") {
            throw "$OptIn must be present and opt-in for $Configuration x64"
        }
    }
}
foreach ($Match in [regex]::Matches($Solution, '(?m)^Project\([^\r\n]+?, "([^"]+\.vcxproj)",')) {
    $Path = Join-Path $Source $Match.Groups[1].Value
    if ($Path -notin $EditorProjects -and (Select-String -LiteralPath $Path -Pattern 'ProjectReference.*[\\/](SDK|xrFontGenerate|xrEUI|xrEProps|xrAI|xrLC|xrLCLight|xrDO_Light)\.vcxproj' -Quiet)) {
        throw "Unexpected game dependency on SDK in $Path"
    }
}

$OldPath = $env:PATH
Push-Location $Source
try {
    # Compile native controllers too. The component executable only links the
    # subset it exercises and cannot stand in for the production SDK build.
    $SdkOptions = @($Options | Where-Object { $_ -ne '/p:SDKCheckSources=true' })
    & $MSBuild $Project @Options
    if ($LASTEXITCODE) { throw "Component build failed ($LASTEXITCODE)" }
    & $MSBuild $Project @SdkOptions /p:BuildProjectReferences=false
    if ($LASTEXITCODE) { throw "SDK build failed ($LASTEXITCODE)" }
    $env:PATH = (Join-Path $Root 'OutputDirectory\Binaries\Release') + ';' + $OldPath
    $Exe = Join-Path $Root 'OutputDirectory\Intermediate\Release\SDK\Checks\SDKSourceChecks.exe'
    $Profiles = [ordered]@{CallOfPripyat='map_test.level'; ShadowOfChernobyl='l01_escape.level'; ClearSky='cs'}
    foreach ($Profile in $Profiles.Keys) {
        $Ini = (Resolve-Path -LiteralPath (Join-Path $Root "Game\$Profile\fsgame.ltx")).Path
        & $Exe $Ini $SdkRoot $Profiles[$Profile] -sdk
        if ($LASTEXITCODE) { throw "$Profile failed ($LASTEXITCODE)" }
    }
}
finally {
    $env:PATH = $OldPath
    Pop-Location
}
