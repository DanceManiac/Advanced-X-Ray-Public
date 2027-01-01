[CmdletBinding()]
param(
    [Parameter(Mandatory)][string] $BinDirectory,
    [Parameter(Mandatory)][string] $GameDirectory,
    [Parameter(Mandatory)][string] $ProjectDirectory,
    [Parameter(Mandatory)][string] $Scene,
    [Parameter(Mandatory)][ValidateSet('cop','cs','shoc')][string] $Mode,
    [Parameter(Mandatory)][string] $LogDirectory,
    [string] $NextScene,
    [ValidateSet('Both','Editor','Game','Viewport','Play','ExternalPlay','PreparePlay','Installed','World')][string] $Run = 'Both'
)
$ErrorActionPreference = 'Stop'
$BinDirectory = (Resolve-Path -LiteralPath $BinDirectory).Path
$GameDirectory = (Resolve-Path -LiteralPath $GameDirectory).Path
$ProjectDirectory = (Resolve-Path -LiteralPath $ProjectDirectory).Path
if ($Run -ne 'Installed' -and $Scene -ne 'new') { $Scene = (Resolve-Path -LiteralPath $Scene).Path }
$Config = Split-Path $BinDirectory -Leaf
$EngineName = if ($Config -eq 'Release') { 'AdvancedXRay.exe' } else { 'xrEngine.exe' }
$Exe = Join-Path $BinDirectory $EngineName
$Logs = Join-Path $GameDirectory 'mfs_userdata\logs'
$Evidence = [IO.Directory]::CreateDirectory($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($LogDirectory)).FullName
if (Get-Process -Name ([IO.Path]::GetFileNameWithoutExtension($Exe)) -ErrorAction SilentlyContinue | Where-Object Path -eq $Exe) {
    throw "The selected binary is already running: $Exe"
}

function Assert-TestWindow($Process, [string] $Kind) {
    $Process.Refresh()
    if ($Process.HasExited -or $Process.MainWindowTitle -ne 'Fatal error') { return }
    Add-Type -AssemblyName UIAutomationClient
    $Root = [System.Windows.Automation.AutomationElement]::FromHandle($Process.MainWindowHandle)
    $Fields = $Root.FindAll([System.Windows.Automation.TreeScope]::Descendants, [System.Windows.Automation.Condition]::TrueCondition)
    $Failure = Join-Path $Evidence "$Config-$Mode-$Kind-failure.log"
    $Fields | ForEach-Object { $_.Current.Name } | Where-Object { $_ } | Set-Content -LiteralPath $Failure
    $Process.Kill()
    $Process.WaitForExit()
    throw "AXR reported a fatal error. See $Failure"
}
function Wait-TestExit($Process, [int] $Seconds, [string] $Kind) {
    $Deadline = (Get-Date).AddSeconds($Seconds)
    while (!$Process.WaitForExit(500)) {
        Assert-TestWindow $Process $Kind
        if ((Get-Date) -gt $Deadline) { return $false }
    }
    return $true
}
function Find-Log([datetime] $Since) {
    Get-ChildItem -LiteralPath $Logs -File -Filter 'xray*.log' |
        Where-Object LastWriteTime -ge $Since.AddMilliseconds(-100) |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
}
function Save-Evidence($Log, [string] $Kind, $Process) {
    $File = Join-Path $Evidence "$Config-$Mode-$Kind.log"
    $Lines = @(Select-String -LiteralPath $Log.FullName -Pattern 'Engine Mode:|^command line|^Loading DLL: xr(Game|Render_R4)|^renderer renderer_r4|^\* Loading HOM:|^\* SDK acceptance:|^\* SDK level acceptance:|^\* SDK game viewport acceptance:|^\* SDK level play acceptance:|^\* SDK play scene preparation:|^\* SDK world project:|^\* SDK viewport light sample:|^\* SDK installed level:|^\* SDK R4 edited (geometry|lights):|^\* SDK R4 source frame:|^\* SDK profile:|^\* \d+ spawn points are successfully loaded|^\* client : connection accepted|^\* End of synchronization|^- Disconnect|Destroying Direct3D|FATAL ERROR|^\[error\]' | ForEach-Object Line)
    $Lines += "Process exit $($Process.ExitCode)"
    $Lines | Set-Content -LiteralPath $File -Encoding UTF8
    $GameDll = @{ cop = 'xrGame.dll'; cs = 'xrGameCS.dll'; shoc = 'xrGameSoC.dll' }[$Mode]
    if ($Lines -notcontains "Loading DLL: $GameDll" -or $Process.ExitCode -ne 0 -or $Lines -notcontains "# Engine Mode: $Mode" -or
        ($Lines -match 'FATAL ERROR|^\[error\]') -or !($Lines -match '^Loading DLL: xrRender_R4') -or
        !($Lines -match 'Destroying Direct3D')) {
        throw "$Kind failed; see $File"
    }
    $Lines
}
    if (!('AXRSDKTestWindow' -as [type])) {
        Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class AXRSDKTestWindow {
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr window, out uint process);
    [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint key, uint type);
    [DllImport("user32.dll")] public static extern void keybd_event(byte key, byte scan, uint flags, UIntPtr extra);
}
'@
    }
    function Focus-TestGame($Process) {
        [void]$Shell.AppActivate($Process.Id)
        Start-Sleep -Milliseconds 350
        [uint32]$Foreground = 0
        [void][AXRSDKTestWindow]::GetWindowThreadProcessId([AXRSDKTestWindow]::GetForegroundWindow(), [ref]$Foreground)
        return $Foreground -eq $Process.Id
    }
function Send-GameQuit {
        # X-Ray handles Alt+F4 as a normal disconnect followed by KERNEL:quit.
        [AXRSDKTestWindow]::keybd_event(0x12, 0x38, 0, [UIntPtr]::Zero)
        [AXRSDKTestWindow]::keybd_event(0x73, 0x3e, 0, [UIntPtr]::Zero)
        Start-Sleep -Milliseconds 300
        [AXRSDKTestWindow]::keybd_event(0x73, 0x3e, 2, [UIntPtr]::Zero)
        [AXRSDKTestWindow]::keybd_event(0x12, 0x38, 2, [UIntPtr]::Zero)
}
if ($Run -eq 'Installed') {
    if ($Scene -notmatch '^[a-zA-Z0-9_-]+$') { throw 'Specify the installed level name, for example l01_escape' }
    $Since = Get-Date
    $Process = Start-Process -FilePath $Exe -WorkingDirectory $GameDirectory -PassThru -WindowStyle Hidden -ArgumentList (
        '-sdk -sdk_project "' + $ProjectDirectory + '\." -sdk_check_installed ' + $Scene)
    if (!(Wait-TestExit $Process 120 Installed)) { throw "Installed content check timed out: PID $($Process.Id)" }
    $Log = Find-Log $Since
    if (!$Log) { throw 'No fresh installed level log' }
    $Lines = Save-Evidence $Log Installed $Process
    if ($Lines -notcontains '* SDK installed level: PASS') { throw 'Could not read the installed level' }
    $Lines | Where-Object { $_ -like '*SDK installed level:*' }
    return
}
if ($Run -eq 'World') {
    if (!$NextScene -or $Scene -eq 'new') { throw 'Select both authored levels in the acceptance project' }
    $Second = (Resolve-Path -LiteralPath $NextScene).Path
    $Since = Get-Date
    $Process = Start-Process -FilePath $Exe -WorkingDirectory $GameDirectory -PassThru -WindowStyle Normal -ArgumentList (
        '-sdk -sdk_project "' + $ProjectDirectory + '\." -sdk_check_world "' + $Scene + '" -sdk_next_level "' + $Second + '"')
    if (!(Wait-TestExit $Process 240 World)) { throw "World build timed out: PID $($Process.Id)" }
    $Log = Find-Log $Since
    if (!$Log) { throw 'No fresh world build log' }
    $Lines = Save-Evidence $Log World $Process
    if ($Lines -notcontains '* SDK world project: PASS') { throw "World build failed: $($Log.FullName)" }
    Write-Output "$Config $Mode two-level project PASS"
    return
}
if ($Run -eq 'PreparePlay') {
    if ($Scene -eq 'new') { throw 'Select a source scene with geometry, AI map and an empty spawn layer' }
    $Since = Get-Date
    $Process = Start-Process -FilePath $Exe -WorkingDirectory $GameDirectory -PassThru -WindowStyle Normal -ArgumentList (
        '-sdk -sdk_project "' + $ProjectDirectory + '\." -sdk_prepare_play "' + $Scene + '"')
    if (!(Wait-TestExit $Process 120 PreparePlay)) { throw "Scene preparation timed out: PID $($Process.Id)" }
    $Log = Find-Log $Since
    if (!$Log) { throw 'No fresh scene preparation log' }
    $Lines = Save-Evidence $Log PreparePlay $Process
    if ($Lines -notcontains '* SDK play scene preparation: PASS') { throw 'Could not prepare the source scene' }
    Write-Output "$Config $Mode Play source prepared"
    return
}
if ($Run -eq 'ExternalPlay') {
    if ($Scene -eq 'new') { throw 'External Play requires a compiled and authored level' }
    $Since = Get-Date
    $Parent = Start-Process -FilePath $Exe -WorkingDirectory $GameDirectory -PassThru -WindowStyle Normal -ArgumentList (
        '-sdk -sdk_project "' + $ProjectDirectory + '\." "' + $Scene + '" -sdk_check_external_play')
    $Child = $null
    $Shell = New-Object -ComObject WScript.Shell
    $Stopping = $false
    while (!$Parent.WaitForExit(500)) {
        Assert-TestWindow $Parent ExternalPlayEditor
        if (!$Child) {
            $EngineName = [IO.Path]::GetFileName($Exe)
            $Info = Get-CimInstance Win32_Process -Filter "ParentProcessId=$($Parent.Id) AND Name='$EngineName'"
            if ($Info) {
                $Child = Get-Process -Id $Info.ProcessId -ErrorAction SilentlyContinue
                if ($Child) { $null = $Child.Handle } # Retain a process handle through exit for GetExitCodeProcess.
            }
        }
        if ($Child -and !$Child.HasExited) {
            Assert-TestWindow $Child ExternalPlayGame
            $Log = Find-Log $Since
            if (!$Stopping -and $Log -and (Select-String -LiteralPath $Log.FullName -SimpleMatch '* End of synchronization' -Quiet)) {
                $Modules = @($Child.Modules | ForEach-Object ModuleName)
                if ($Modules -contains 'UnifiedEditor.dll' -or $Modules -notcontains 'xrRender_R4.dll') {
                    throw 'The external game did not run independently on R4'
                }
                if (Focus-TestGame $Child) {
                    Send-GameQuit
                    $Stopping = $true
                }
            }
        }
        if ((Get-Date) -gt $Since.AddMinutes(6)) { throw 'External Play timed out' }
    }
    if (!$Stopping -or !$Child.HasExited) { throw 'External Play did not complete a game session' }
    $Output = @{}
    foreach ($File in (Get-ChildItem -LiteralPath $Logs -Filter 'xray*.log' | Where-Object LastWriteTime -ge $Since)) {
        if (Select-String -LiteralPath $File.FullName -Pattern '^command line .*?-sdk_check_external_play' -Quiet) {
            $Output.Editor = Save-Evidence $File ExternalPlayEditor $Parent
        } elseif (Select-String -LiteralPath $File.FullName -Pattern '^command line -sdk_play' -Quiet) {
            $Output.Game = Save-Evidence $File ExternalPlayGame $Child
        }
    }
    if ($Output.Editor -notcontains '* SDK level play acceptance: PASS' -or !($Output.Game -match 'spawn points are successfully loaded') -or
        !($Output.Game -match 'End of synchronization') -or !($Output.Game -match '^- Disconnect')) {
        throw 'External Play did not verify the edited level and editor document'
    }
    Write-Output "$Config $Mode external Play and return PASS"
    return
}
if ($Run -eq 'Play') {
    if ($Scene -eq 'new') { throw 'Play requires an authored level with an actor and navigation' }
    $Shell = New-Object -ComObject WScript.Shell
    $Since = Get-Date
    $Process = Start-Process -FilePath $Exe -WorkingDirectory $GameDirectory -PassThru -WindowStyle Normal -ArgumentList (
        '-sdk -sdk_project "' + $ProjectDirectory + '\." "' + $Scene + '" -sdk_check_level_play')
    $Returned = $false
    while (!$Process.WaitForExit(500)) {
        Assert-TestWindow $Process Play
        $Log = Find-Log $Since
        if (!$Returned -and $Log -and (Select-String -LiteralPath $Log.FullName -SimpleMatch '* End of synchronization' -Quiet)) {
            if (Focus-TestGame $Process) {
                $Scan = [AXRSDKTestWindow]::MapVirtualKey(0x77, 0)
                [AXRSDKTestWindow]::keybd_event(0x77, $Scan, 0, [UIntPtr]::Zero)
                Start-Sleep -Milliseconds 160
                [AXRSDKTestWindow]::keybd_event(0x77, $Scan, 2, [UIntPtr]::Zero)
                $Returned = $true
            }
        }
        if ((Get-Date) -gt $Since.AddMinutes(8)) { throw "Level Play timed out: PID $($Process.Id)" }
    }
    $Log = Find-Log $Since
    if (!$Log) { throw 'No editor Play log' }
    $Lines = Save-Evidence $Log Play $Process
    if (!$Returned -or !($Lines -match 'End of synchronization') -or !($Lines -match '^- Disconnect') -or
        $Lines -notcontains '* SDK level play acceptance: PASS' -or ($Lines -match 'SDK R4 source frame: FAILED') -or
        !(($Lines -join "`n") -match '(?s)- Disconnect.*?SDK R4 source frame: OK, [1-9]\d* models')) { throw "Level Play failed. See $($Log.FullName)" }
    Write-Output "$Config $Mode Play and return PASS"
    return
}
if ($Run -eq 'Viewport') {
    if ($Scene -eq 'new') { throw 'The R4 viewport test requires an authored level' }
    $Image = Join-Path $Evidence "$Config-$Mode-Viewport.png"
    $WindowImage = Join-Path $Evidence "$Config-$Mode-Viewport-editor.png"
    $Since = Get-Date
    $Process = Start-Process -FilePath $Exe -WorkingDirectory $GameDirectory -PassThru -WindowStyle Normal -ArgumentList (
        '-sdk -sdk_project "' + $ProjectDirectory + '\." "' + $Scene + '" -sdk_check_game_image "' + $Image + '"')
    if (!(Wait-TestExit $Process 240 Viewport)) { throw "Viewport test still running: PID $($Process.Id)" }
    $Log = Find-Log $Since
    if (!$Log) { throw 'No fresh viewport log' }
    $Lines = Save-Evidence $Log Viewport $Process
    if ($Lines -notcontains '* SDK game viewport acceptance: PASS' -or
        !($Lines -match '^\* SDK R4 source frame: OK, [1-9]\d* models') -or
        ($Lines -match '^\* SDK R4 source frame: FAILED') -or
        !(Test-Path -LiteralPath $Image) -or (Get-Item -LiteralPath $Image).LastWriteTime -lt $Since -or
        !(Test-Path -LiteralPath $WindowImage) -or (Get-Item -LiteralPath $WindowImage).LastWriteTime -lt $Since) {
        throw "Viewport capture failed. See $($Log.FullName)"
    }
    Write-Output "$Config $Mode viewport PASS"
    return
}
if ($Run -ne 'Game') {
    $Since = Get-Date
    $Process = Start-Process -FilePath $Exe -WorkingDirectory $GameDirectory -PassThru -WindowStyle Hidden -ArgumentList (
        '-sdk -sdk_project "' + $ProjectDirectory + '\." -sdk_check_level "' + $Scene + '"')
    if (!(Wait-TestExit $Process 240 Editor)) { throw "Editor still running: PID $($Process.Id)" }
    $Log = Find-Log $Since
    if (!$Log) { throw 'No fresh SDK log' }
    $Lines = Save-Evidence $Log Editor $Process
    if ($Lines -notcontains '* SDK level acceptance: PASS') { throw "Level acceptance failed: $($Log.FullName)" }
    Write-Output "$Config $Mode editor PASS"
}
if ($Run -ne 'Editor') {
    $Since = Get-Date
    $Process = Start-Process -FilePath $Exe -WorkingDirectory $GameDirectory -ArgumentList '-nogameintro -noprefetch -start server(all/single/alife/new) client(localhost)' -PassThru -WindowStyle Normal
    $Limit = $Since.AddMinutes(6)
    $Shell = New-Object -ComObject WScript.Shell
    $Synchronized = $false
    $NextSave = $Since.AddSeconds(50)
    $Saves = Join-Path $GameDirectory 'mfs_userdata\savedgames'
    $Keys = @(,@(0x0d,0x1c))
    $UserConfig = Join-Path $GameDirectory 'mfs_userdata\user.ltx'
    if (Test-Path -LiteralPath $UserConfig) {
        $Bind = Select-String -LiteralPath $UserConfig -Pattern '^\s*bind\s+quick_save\s+kF(1[0-2]|[1-9])\s*$' | Select-Object -Last 1
        if ($Bind) {
            $Virtual = 0x6f + [int]$Bind.Matches[0].Groups[1].Value
            $Keys += ,@($Virtual, [AXRSDKTestWindow]::MapVirtualKey($Virtual, 0))
        }
    }
    while (!$Process.HasExited -and (Get-Date) -lt $Limit) {
        Assert-TestWindow $Process Game
        $Log = Find-Log $Since
        # The A-Life bootstrap writes all.sav before the client can play. Wait for a player save.
        $NewSave = if (Test-Path -LiteralPath $Saves) {
            Get-ChildItem -LiteralPath $Saves -File | Where-Object {
                $_.Extension -in '.sav', '.scop' -and $_.BaseName -ne 'all' -and $_.Length -gt 0 -and $_.LastWriteTime -ge $Since
            } | Select-Object -First 1
        }
        if ($NewSave -or ($Log -and (Select-String -LiteralPath $Log.FullName -SimpleMatch '* End of synchronization' -Quiet))) {
            $Synchronized = $true
            break
        }
        if ((Get-Date) -ge $NextSave -and (Focus-TestGame $Process)) {
            # Some profiles only create a save after player input. Operate in the private trial profile.
            foreach ($Key in $Keys) {
                [AXRSDKTestWindow]::keybd_event($Key[0], $Key[1], 0, [UIntPtr]::Zero)
                Start-Sleep -Milliseconds 150
                [AXRSDKTestWindow]::keybd_event($Key[0], $Key[1], 2, [UIntPtr]::Zero)
                Start-Sleep -Milliseconds 350
            }
            $NextSave = (Get-Date).AddSeconds(30)
        }
        Start-Sleep -Milliseconds 750
    }
    if (!$Synchronized) { throw "Game did not synchronize: PID $($Process.Id), log $($Log.FullName)" }
    $Process.Refresh()
    $Modules = @($Process.Modules | ForEach-Object ModuleName)
    $LoadedSdk = @($Modules | Where-Object { $_ -in 'UnifiedEditor.dll','xrEUI.dll','xrEProps.dll' })
    for ($Attempt = 0; $Attempt -lt 3 -and !$Process.HasExited; ++$Attempt) {
        if (!(Focus-TestGame $Process)) { continue }
        Send-GameQuit
        [void](Wait-TestExit $Process 12 Game)
    }
    if (!$Process.HasExited) { throw "Game still running: PID $($Process.Id)" }
    $Lines = Save-Evidence $Log Game $Process
    if ($Modules -notcontains 'xrRender_R4.dll' -or $LoadedSdk.Count) {
        throw "Unexpected modules in normal game. R4 present: $($Modules -contains 'xrRender_R4.dll'). SDK: $LoadedSdk"
    }
    Add-Content -LiteralPath (Join-Path $Evidence "$Config-$Mode-Game.log") -Value 'Live modules: R4 present, SDK absent'
    if (!($Lines -match '^\* Loading HOM:.*[\\/]levels[\\/][^\\/]+[\\/]level\.hom') -or
        !($Lines -match 'spawn points are successfully loaded') -or !($Lines -match 'connection accepted') -or
        !($Lines -match 'End of synchronization') -or !($Lines -match '^- Disconnect')) {
        throw "Gameplay and orderly disconnect not verified: $($Log.FullName)"
    }
    Write-Output "$Config $Mode game PASS"
}

