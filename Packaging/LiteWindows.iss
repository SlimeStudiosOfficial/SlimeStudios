#define AppName "Lil Slam2 Lite"
#define AppVersion "3.8.0"
[Setup]
AppId={{69C6DA7F-6F2D-4E8C-989D-0444CD852F1A}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Slime Studios
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
UninstallFilesDir={commonappdata}\Slime Studios\Lil Slam2 Lite 4x Release\Uninstall
OutputDir={#OutputLocation}
OutputBaseFilename=Lil_Slam2_Lite_3.8.0_Windows_x64_VST3_Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=no
RestartApplications=no
LicenseFile=..\LICENSE
[Files]
Source: "{#BundleLocation}\*"; DestDir: "{app}\Lil Slam2 Lite.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RuntimeLocation}"; Flags: dontcopy
[Code]
function PrepareToInstall(var NeedsRestart: Boolean): String;
var ExitCode: Integer;
begin
  Result := '';
  { Do not replace an earlier private Lite prototype or any unknown bundle. }
  if DirExists(ExpandConstant('{app}\Lil Slam2 Lite.vst3')) and
     (not RegKeyExists(HKLM64, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{69C6DA7F-6F2D-4E8C-989D-0444CD852F1A}_is1')) then begin
    Result := 'An existing Lite plugin with the same filename was found. Nothing was overwritten. Back it up and remove it manually before installing this edition.';
    exit;
  end;
  ExtractTemporaryFile('vc_redist.x64.exe');
  if not Exec(ExpandConstant('{tmp}\vc_redist.x64.exe'), '/install /quiet /norestart', '', SW_HIDE, ewWaitUntilTerminated, ExitCode) then begin
    Result := 'Could not start the Microsoft Visual C++ Runtime installer.';
    exit;
  end;
  if ExitCode = 3010 then NeedsRestart := True
  else if (ExitCode <> 0) and (ExitCode <> 1638) then
    Result := 'Microsoft Visual C++ Runtime installation failed (code ' + IntToStr(ExitCode) + ').';
end;
