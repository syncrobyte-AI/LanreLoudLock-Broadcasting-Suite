; LANRE LOUDLOCK V4 - PROFESSIONAL WINDOWS INSTALLER SCRIPT
; Compiles via Inno Setup 6

#define MyAppName "Lanre LoudLock v4"
#define MyAppVersion "4.0.0"
#define MyAppPublisher "Lanre LoudLock Inc."
#define MyAppURL "https://www.lanreloudlock.com"
#define MyAppExeName "Lanre LoudLock v4.exe"

[Setup]
AppId={{D3B2C9A1-83AF-4FFC-8B3F-8C7E4FDF120B}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={autopf}\{#MyAppName}
DisableDirPage=yes
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
OutputDir=..\build\installer
OutputBaseFilename=Lanre_LoudLock_v4_Setup
Compression=lzma
SolidCompression=yes
WizardStyle=modern
ArchitecturesInstallIn64BitMode=x64
UninstallDisplayIcon={app}\{#MyAppExeName}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Types]
Name: "full"; Description: "Full Installation (Recommended)"
Name: "standalone"; Description: "Standalone Application Only"
Name: "plugins"; Description: "VST Plugins Only"
Name: "custom"; Description: "Custom Installation"; Flags: iscustom

[Components]
Name: "app"; Description: "Standalone Loudness Management Application"; Types: full standalone custom; Flags: fixed
Name: "vst2"; Description: "VST2 audio plugin (.dll) for OBS/vMix"; Types: full plugins custom
Name: "vst3"; Description: "VST3 audio plugin (.vst3) for DAWs/vMix"; Types: full plugins custom

[Dirs]
Name: "{userappdata}\LanreLoudLock"
Name: "{userappdata}\LanreLoudLock\presets"
Name: "{userappdata}\LanreLoudLock\logs"

[Files]
; Standalone Executable and static local GUI files
Source: "..\build\bin\Release\Lanre LoudLock v4.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app
Source: "..\gui\*"; DestDir: "{app}\gui"; Flags: recursesubdirs createallsubdirs ignoreversion; Components: app

; VST2 & VST3 plugin files
Source: "..\build\bin\Release\Lanre LoudLock v4.dll"; DestDir: "{code:GetVST2Dir}"; Flags: ignoreversion; Components: vst2
Source: "..\build\bin\Release\Lanre LoudLock v4.vst3"; DestDir: "{commoncf}\VST3"; Flags: ignoreversion; Components: vst3

; Default presets copies
Source: "..\presets\*"; DestDir: "{userappdata}\LanreLoudLock\presets"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\{cm:UninstallProgram,{#MyAppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent

[Code]
var
  VST2DirPage: TInputDirWizardPage;

procedure InitializeWizard;
begin
  // Create a custom page to select VST2 plugin installation directory
  VST2DirPage := CreateInputDirPage(wpSelectComponents,
    'Select VST2 Plugin Directory',
    'Where should the VST2 plugin (.dll) be installed?',
    'Select the folder where your VST2 hosts (like OBS, vMix, Reaper) scan for plugins, then click Next.',
    False, '');
  VST2DirPage.Add('Directory:');
  
  // Set default VST2 scan path
  VST2DirPage.Values[0] := ExpandConstant('{commonpf}\Steinberg\VSTPlugins');
end;

function GetVST2Dir(Param: String): String;
begin
  Result := VST2DirPage.Values[0];
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  // Only show the VST2 directory selection page if the VST2 component is checked
  if (PageID = VST2DirPage.ID) and (not WizardIsComponentSelected('vst2')) then
    Result := True
  else
    Result := False;
end;
