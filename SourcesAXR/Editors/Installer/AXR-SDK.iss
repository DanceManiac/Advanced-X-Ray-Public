#define BinDir "..\..\..\OutputDirectory\Binaries\Release"
#define CrtDir GetEnv("AXR_CRT_DIR")
#define SdkVersion GetEnv("AXR_SDK_VERSION")
#if SdkVersion == ""
  #undef SdkVersion
  #define SdkVersion "0.1.1"
#endif

[Setup]
AppId={{F851778A-FD1A-422A-BAE1-1ABF64E7D37C}
AppName=AXR SDK
AppVersion={#SdkVersion}
DefaultDirName={localappdata}\Programs\AXR SDK
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=..\..\..\OutputDirectory\Installer
OutputBaseFilename=AXR-SDK-Setup-x64
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
UninstallDisplayIcon={app}\bin\AdvancedXRay.exe
DisableProgramGroupPage=yes
CloseApplications=yes

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "{#BinDir}\AdvancedXRay.exe"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\UnifiedEditor.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrAPI.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrCDB.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrCore.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrEProps.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrEUI.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrGame.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrGameCS.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrGameSoC.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrGameSpy.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrNetServer.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrParticles.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrPhysics.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrRender_R4.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrScripts.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrSound.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrXMLParser.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrAI.exe"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrDO_Light.exe"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrFontGenerate.exe"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrLC.exe"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\xrLCLight.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\imgui.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\jpeg62.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\ode.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\OpenAL32.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\tbb.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\D3DCompiler_43.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\d3dx11_43.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#BinDir}\d3dx9_43.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#CrtDir}\*.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "..\New-SDKShortcut.ps1"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\..\LICENSE.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{userprograms}\AXR SDK"; Filename: "{sys}\WindowsPowerShell\v1.0\powershell.exe"; Parameters: "-NoProfile -STA -WindowStyle Hidden -ExecutionPolicy RemoteSigned -File ""{app}\New-SDKShortcut.ps1"" -Launch -BinDirectory ""{app}\bin"""; IconFilename: "{app}\bin\AdvancedXRay.exe"
Name: "{userdesktop}\AXR SDK"; Filename: "{sys}\WindowsPowerShell\v1.0\powershell.exe"; Parameters: "-NoProfile -STA -WindowStyle Hidden -ExecutionPolicy RemoteSigned -File ""{app}\New-SDKShortcut.ps1"" -Launch -BinDirectory ""{app}\bin"""; IconFilename: "{app}\bin\AdvancedXRay.exe"; Tasks: desktopicon

[UninstallDelete]
Type: files; Name: "{app}\bin\AXR SDK.lnk"
