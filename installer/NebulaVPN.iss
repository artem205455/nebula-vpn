#define AppName "Nebula VPN"
#define AppVersion "0.1.0"
[Setup]
AppId={{B1F4BD7A-63F0-45BB-8374-6DDFEBAB1F29}
AppName={#AppName}
AppVersion={#AppVersion}
DefaultDirName={autopf}\Nebula VPN
DisableDirPage=yes
UsePreviousAppDir=no
DefaultGroupName={#AppName}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
OutputDir=..\artifacts
OutputBaseFilename=NebulaVPN-Setup-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
UninstallDisplayIcon={app}\NebulaVPN.exe
[Files]
Source: "..\dist\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
[Icons]
Name: "{group}\Nebula VPN"; Filename: "{app}\NebulaVPN.exe"
Name: "{autodesktop}\Nebula VPN"; Filename: "{app}\NebulaVPN.exe"; Tasks: desktopicon
[Tasks]
Name: desktopicon; Description: "Create a desktop shortcut"; Flags: unchecked
[Run]
Filename: "{app}\NebulaVPN.exe"; Description: "Open Nebula VPN"; Flags: nowait postinstall skipifsilent
[UninstallRun]
Filename: "{app}\NebulaVPN.exe"; Parameters: "/stop"; Flags: runhidden waituntilterminated; RunOnceId: "StopNebula"
[Code]
function PrepareToInstall(var NeedsRestart: Boolean): String;
var ResultCode: Integer;
begin
 Result := '';
 if FileExists(ExpandConstant('{app}\NebulaVPN.exe')) then
 begin
  if not Exec(ExpandConstant('{app}\NebulaVPN.exe'), '/stop', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    Result := 'Could not stop the existing Nebula tunnel.'
  else if ResultCode <> 0 then
    Result := 'Disconnect Nebula VPN before upgrading.';
 end;
end;
