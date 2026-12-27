; ChapelCast installer (Inno Setup 6). Built by CI:
;   iscc /DAppVersion=0.2.0 /DSourceDir=dist\ChapelCast /DOutputDir=out packaging\windows\ChapelCast.iss
; Installs to Program Files, registers "ChapelCast Camera" (64- and 32-bit) and installs the Microsoft C++ runtime.
; NDI Runtime and VB-CABLE are not ours to include: ChapelCast opens its Setup window on first start and
; installs them from their makers (or links to their pages).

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
Filename: "{app}\ChapelCast.exe"; Description: "Start ChapelCast and finish the setup"; Flags: postinstall nowait skipifsilent runasoriginaluser

[UninstallRun]
Filename: "{sys}\regsvr32.exe"; Parameters: "/u /s ""{app}\chapelcast_vcam.dll"""; Flags: runhidden waituntilterminated; RunOnceId: "UnregVcam64"
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/u /s ""{app}\x86\chapelcast_vcam.dll"""; Flags: runhidden waituntilterminated; RunOnceId: "UnregVcam32"

[Messages]
FinishedLabel=ChapelCast is installed. When it starts, it checks for the two other things it needs (the NDI Runtime and VB-CABLE) and can install them for you.
FinishedLabelNoIcons=ChapelCast is installed. When it starts, it checks for the two other things it needs (the NDI Runtime and VB-CABLE) and can install them for you.
