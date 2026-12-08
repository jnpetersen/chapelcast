; ChapelCast installer (Inno Setup 6). Built by CI:
;   iscc /DAppVersion=0.2.0 /DSourceDir=dist\ChapelCast /DOutputDir=out packaging\windows\ChapelCast.iss
; Installs to Program Files, registers "ChapelCast Camera" (64- and 32-bit) and installs the Microsoft C++ runtime.
; NDI Runtime and VB-CABLE are not ours to redistribute: the last page offers their download pages if missing.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\dist\ChapelCast"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\out"
#endif

[Setup]
AppId={{6F1C2B7E-3C55-4B0B-9E0A-2C7A6E1D9C41}
AppName=ChapelCast
AppVersion={#AppVersion}
AppVerName=ChapelCast {#AppVersion}
AppPublisher=ChapelCast (open source)
AppPublisherURL=https://github.com/jnpetersen/chapelcast
DefaultDirName={autopf}\ChapelCast
DefaultGroupName=ChapelCast
DisableProgramGroupPage=yes
LicenseFile={#SourceDir}\LICENSE
OutputDir={#OutputDir}
OutputBaseFilename=ChapelCast-Setup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
UninstallDisplayIcon={app}\ChapelCast.exe
; Zoom keeps the camera DLL loaded: ask to close it (and ChapelCast) before updating.
CloseApplications=yes
RestartApplications=no

[Tasks]
Name: "desktopicon"; Description: "Put a ChapelCast icon on the desktop"; Flags: checkedonce

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Excludes: "*.bat,*.iss,vc_redist.x64.exe"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\vc_redist.x64.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall

[Icons]
Name: "{autoprograms}\ChapelCast"; Filename: "{app}\ChapelCast.exe"
Name: "{autodesktop}\ChapelCast"; Filename: "{app}\ChapelCast.exe"; Tasks: desktopicon

[Run]
Filename: "{tmp}\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Installing the Microsoft C++ runtime…"; Flags: waituntilterminated
Filename: "{sys}\regsvr32.exe"; Parameters: "/s ""{app}\chapelcast_vcam.dll"""; StatusMsg: "Registering ChapelCast Camera…"; Flags: runhidden waituntilterminated
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/s ""{app}\x86\chapelcast_vcam.dll"""; StatusMsg: "Registering ChapelCast Camera (32-bit)…"; Flags: runhidden waituntilterminated
; Last page
Filename: "https://ndi.video/tools/"; Description: "Open the NDI Tools download page (NDI Runtime is not installed)"; Flags: postinstall shellexec nowait; Check: not NdiInstalled
Filename: "https://vb-audio.com/Cable/"; Description: "Open the VB-CABLE download page (needed so Zoom can hear ChapelCast)"; Flags: postinstall shellexec nowait; Check: not VbCableInstalled
Filename: "{app}\ChapelCast.exe"; Description: "Start ChapelCast"; Flags: postinstall nowait skipifsilent runasoriginaluser; Check: NdiInstalled and VbCableInstalled

[UninstallRun]
Filename: "{sys}\regsvr32.exe"; Parameters: "/u /s ""{app}\chapelcast_vcam.dll"""; Flags: runhidden waituntilterminated; RunOnceId: "UnregVcam64"
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/u /s ""{app}\x86\chapelcast_vcam.dll"""; Flags: runhidden waituntilterminated; RunOnceId: "UnregVcam32"

[Code]
function NdiInstalled: Boolean;
begin
  Result := (GetEnv('NDI_RUNTIME_DIR_V6') <> '') or (GetEnv('NDI_RUNTIME_DIR_V5') <> '');
end;

function VbCableInstalled: Boolean;
var
  F: TFindRec;
begin
  Result := FindFirst(ExpandConstant('{sys}\drivers\vbaudio_cable*.sys'), F);
  if Result then FindClose(F);
end;

procedure CurPageChanged(CurPageID: Integer);
var
  Missing: String;
begin
  if CurPageID = wpFinished then begin
    Missing := '';
    if not NdiInstalled then Missing := Missing + #13#10 + '  • NDI Runtime (install NDI Tools)';
    if not VbCableInstalled then Missing := Missing + #13#10 + '  • VB-CABLE (install it, then restart the computer)';
    if Missing <> '' then
      WizardForm.FinishedLabel.Caption :=
        'ChapelCast is installed, but it also needs:' + Missing + #13#10#13#10 +
        'Tick the boxes below to open their download pages. Then start ChapelCast from the Start menu.'
    else
      WizardForm.FinishedLabel.Caption :=
        'ChapelCast is installed.' + #13#10#13#10 +
        'In Zoom choose "ChapelCast Camera" as the camera and "CABLE Output" as the microphone, ' +
        'and turn on "Original sound for musicians".';
  end;
end;
