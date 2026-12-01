; RATO installer for Windows (Inno Setup 6)
; Built by CI:  iscc /DMyVersion=1.6.0 /DArtefacts=<build\RATO_artefacts\Release> packaging\windows\RATO.iss

#ifndef MyVersion
  #define MyVersion "1.0.0"
#endif
#ifndef Artefacts
  #define Artefacts "..\..\build\RATO_artefacts\Release"
#endif

[Setup]
AppId={{6F1C2A54-9B1E-4B8E-9C61-52A7A0B3D7E1}
AppName=RATO
AppVersion={#MyVersion}
AppPublisher=MAYFAR
AppPublisherURL=https://mayfar.gumroad.com/l/oeilii
DefaultDirName={autopf}\MAYFAR\RATO
DefaultGroupName=MAYFAR
DisableProgramGroupPage=yes
OutputDir=..\..\dist
OutputBaseFilename=RATO-{#MyVersion}-Windows-Setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayName=RATO by MAYFAR
UninstallDisplayIcon={app}\RATO.exe

[Types]
Name: "full"; Description: "VST3 plugin + standalone app"
Name: "custom"; Description: "Choose components"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin (FL Studio, Ableton Live, Cubase, Studio One, Reaper...)"; Types: full custom; Flags: fixed
Name: "app"; Description: "Standalone app"; Types: full custom

[Files]
Source: "{#Artefacts}\VST3\RATO.vst3\*"; DestDir: "{commoncf64}\VST3\RATO.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\RATO.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "INSTALL-Windows.txt"; DestDir: "{app}"; Flags: ignoreversion

[Dirs]
Name: "{commonappdata}\MAYFAR\RATO\Expansions"; Permissions: users-modify

[Icons]
Name: "{group}\RATO"; Filename: "{app}\RATO.exe"; Components: app

[Run]
Filename: "{app}\RATO.exe"; Description: "Open RATO now"; Flags: nowait postinstall skipifsilent unchecked; Components: app
