#define MyAppName "Zerg"
#define MyAppVersion "0.3.1"
#define MyAppPublisher "Zerg"
#define MyAppExeName "Zerg.exe"

[Setup]
AppId={{8D6B4A31-9E7C-4F1E-B84A-3B512D90A101}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
; Per-user install in LocalAppData so silent in-place .exe auto-updates require zero UAC prompts.
DefaultDirName={localappdata}\{#MyAppName}
DefaultGroupName={#MyAppName}
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=Zerg-Setup-{#MyAppVersion}
SetupIconFile=..\resources\zerg.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
Compression=lzma2/fast
SolidCompression=yes
WizardStyle=modern
DisableProgramGroupPage=yes
CloseApplications=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "..\build\bin\Zerg.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\bin\*.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\bin\*.bin"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\bin\*.pak"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\bin\*.dat"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\bin\*.json"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\build\bin\locales\*"; DestDir: "{app}\locales"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent
