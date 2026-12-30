[CmdletBinding()]
param(
    [Parameter(Mandatory)][string] $Engine,
    [Parameter(Mandatory)][string] $GameDirectory,
    [Parameter(Mandatory)][string] $ProjectDirectory,
    [Parameter(Mandatory)][string] $Evidence
)
$ErrorActionPreference = 'Stop'
$Engine = (Resolve-Path -LiteralPath $Engine).Path
$GameDirectory = (Resolve-Path -LiteralPath $GameDirectory).Path
$ProjectDirectory = (Resolve-Path -LiteralPath $ProjectDirectory).Path
$Evidence = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Evidence)
if (!('AXRClipboardDesktop' -as [type])) {
Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
public static class AXRClipboardDesktop
{
    [DllImport("user32",SetLastError=true)] static extern IntPtr CreateWindowStationW(IntPtr name,uint flags,uint access,IntPtr security);
    [DllImport("user32")] static extern IntPtr GetProcessWindowStation();
    [DllImport("user32",SetLastError=true)] static extern bool SetProcessWindowStation(IntPtr station);
    [DllImport("user32",CharSet=CharSet.Unicode,SetLastError=true)] static extern IntPtr CreateDesktopW(string name,IntPtr device,IntPtr mode,uint flags,uint access,IntPtr security);
    [DllImport("user32",CharSet=CharSet.Unicode,SetLastError=true)] static extern bool GetUserObjectInformationW(IntPtr obj,int index,StringBuilder value,int size,out int needed);
    [DllImport("user32")] static extern bool CloseDesktop(IntPtr desktop);
    [DllImport("user32")] static extern bool CloseWindowStation(IntPtr station);
    [DllImport("kernel32")] static extern bool CloseHandle(IntPtr handle);
    [DllImport("kernel32", SetLastError=true)] static extern bool GetExitCodeProcess(IntPtr process, out int code);
    [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
    struct StartupInfo
    {
        public int size;
        public string reserved, desktop, title;
        public int x,y,width,height,cols,rows,fill,flags;
        public short show, extra;
        public IntPtr reserved2,stdin,stdout,stderr;
    }
    [StructLayout(LayoutKind.Sequential)]
    struct ProcessInfo { public IntPtr process, thread; public int pid, tid; }
    [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool CreateProcessW(string app,StringBuilder cmd,IntPtr procSec,IntPtr threadSec,bool inherit,
        uint flags,IntPtr env,string cwd,ref StartupInfo startup,out ProcessInfo info);
    static void Require(bool ok) { if (!ok) throw new Win32Exception(Marshal.GetLastWin32Error()); }

    public static int Run(string engine,string args,string cwd)
    {
        // The current logon has a system-assigned noninteractive window station.
        IntPtr station = CreateWindowStationW(IntPtr.Zero, 0, 0x37f, IntPtr.Zero);
        Require(station != IntPtr.Zero);
        IntPtr desktop = IntPtr.Zero;
        try
        {
            var name = new StringBuilder(256);
            int needed;
            Require(GetUserObjectInformationW(station, 2, name, name.Capacity*2, out needed));
            if (!name.ToString().StartsWith("Service-", StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException("Expected a noninteractive window station");
            string test = "AXRClipboard-" + Guid.NewGuid().ToString("N");
            IntPtr original = GetProcessWindowStation();
            Require(SetProcessWindowStation(station));
            try { desktop = CreateDesktopW(test, IntPtr.Zero, IntPtr.Zero, 0, 0x1ff, IntPtr.Zero); Require(desktop != IntPtr.Zero); }
            finally { Require(SetProcessWindowStation(original)); }
            var startup = new StartupInfo { size=Marshal.SizeOf(typeof(StartupInfo)), desktop=name+"\\"+test };
            ProcessInfo info;
            Require(CreateProcessW(engine, new StringBuilder("\""+engine+"\" "+args), IntPtr.Zero, IntPtr.Zero,
                false, 0, IntPtr.Zero, cwd, ref startup, out info));
            try
            {
                using (var child = Process.GetProcessById(info.pid))
                {
                    if (!child.WaitForExit(90000))
                    {
                        child.Kill(); child.WaitForExit();
                        throw new TimeoutException("The isolated SDK did not finish.");
                    }
                    int code;
                    Require(GetExitCodeProcess(info.process, out code));
                    return code;
                }
            }
            finally { CloseHandle(info.thread); CloseHandle(info.process); }
        }
        finally { if (desktop != IntPtr.Zero) CloseDesktop(desktop); CloseWindowStation(station); }
    }
}
'@
}
$since = Get-Date
$arguments = '-sdk -sdk_project "' + $ProjectDirectory + '\." -sdk_check_workspaces -sdk_check_clipboard'
$code = [AXRClipboardDesktop]::Run($Engine, $arguments, $GameDirectory)
$log = Get-ChildItem -LiteralPath (Join-Path $GameDirectory 'mfs_userdata\logs') -Filter 'xray*.log' -File |
    Where-Object LastWriteTime -ge $since.AddMilliseconds(-100) | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (!$log) { throw "The isolated SDK exited with code $code without a log." }
$lines = @(Select-String -LiteralPath $log.FullName -Pattern 'SDK check .*clipboard|SDK workspace checks|FATAL ERROR|^\[error\]' | ForEach-Object Line)
$lines += "Process exit $code"
$lines | Set-Content -LiteralPath $Evidence -Encoding UTF8
if ($code -ne 0 -or $lines -notcontains '* SDK check copy, paste and undo with Windows clipboard: OK' -or
    $lines -notcontains '* SDK check cut, paste and undo with Windows clipboard: OK' -or
    $lines -notcontains '* SDK check release test selection from private clipboard: OK') { throw "Clipboard check failed. See $Evidence" }
$lines
