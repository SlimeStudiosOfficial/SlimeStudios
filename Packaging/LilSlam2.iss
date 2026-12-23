#define AppName "Lil Slam2"
#define AppVersion "3.7.5"
[Setup]
AppId={{AAB0C037-46E8-4F19-8DB9-8CB0719B5D2A}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Independent Audio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DefaultGroupName={#AppName}
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
UninstallFilesDir={commonappdata}\Independent Audio\Lil Slam2\Uninstall
OutputDir=..\dist\windows
OutputBaseFilename=Lil_Slam2_3.7.5_Windows_x64_VST3_Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no
[Files]
Source: "..\build-vst3-win\LilSlam2App_artefacts\Release\VST3\Lil Slam2.vst3\*"; DestDir: "{app}\Lil Slam2.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "dependencies\MicrosoftEdgeWebview2Setup.exe"; Flags: dontcopy
Source: "dependencies\vc_redist.x64.exe"; Flags: dontcopy
[Code]
const
  WebViewKey = 'SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';
function WebViewInstalled: Boolean;
var Version: String;
begin
  Result := (RegQueryStringValue(HKLM32, WebViewKey, 'pv', Version) and (Version <> '') and (Version <> '0.0.0.0')) or
            (RegQueryStringValue(HKCU, WebViewKey, 'pv', Version) and (Version <> '') and (Version <> '0.0.0.0'));
end;
function PrepareToInstall(var NeedsRestart: Boolean): String;
var ExitCode: Integer;
begin
  Result := '';
  if not WebViewInstalled then begin
    ExtractTemporaryFile('MicrosoftEdgeWebview2Setup.exe');
    if not Exec(ExpandConstant('{tmp}\MicrosoftEdgeWebview2Setup.exe'), '/silent /install', '', SW_HIDE, ewWaitUntilTerminated, ExitCode) then begin
      Result := 'Could not start Microsoft WebView2 setup. Please install the Evergreen WebView2 Runtime and run this installer again.';
      exit;
    end;
    if not WebViewInstalled then begin
      Result := 'Microsoft WebView2 Runtime is required. Connect to the internet or install the runtime manually and retry.';
      exit;
    end;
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
