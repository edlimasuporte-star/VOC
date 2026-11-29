; Instalador Windows do VOC (Inno Setup 6)
; Compilar: iscc /DAppVersion=1.0.0 /DArtDir=<pasta Release dos artefatos> /DOutDir=<saida> installer\windows\VOC.iss
#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef ArtDir
  #define ArtDir "..\..\build\VOC_artefacts\Release"
#endif
#ifndef OutDir
  #define OutDir "..\..\dist"
#endif

[Setup]
AppId={{6E1F4A2B-9C3D-4E5F-8A7B-0C1D2E3F4A5B}
AppName=VOC
AppVersion={#AppVersion}
AppVerName=VOC {#AppVersion}
AppPublisher=THEEDLIMA
AppPublisherURL=https://github.com/edlimasuporte-star/VOC
DefaultDirName={autopf}\THEEDLIMA\VOC
DefaultGroupName=THEEDLIMA
DisableProgramGroupPage=yes
LicenseFile=..\common\license.txt
OutputDir={#OutDir}
OutputBaseFilename=VOC-{#AppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayName=VOC {#AppVersion}

[Types]
Name: "full"; Description: "VST3 plug-in and standalone app"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (Common Files\VST3)"; Types: full custom
Name: "standalone"; Description: "Standalone app"; Types: full

[Files]
Source: "{#ArtDir}\VST3\VOC.vst3\*"; DestDir: "{commoncf64}\VST3\VOC.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#ArtDir}\Standalone\VOC.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "..\common\license.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\VOC"; Filename: "{app}\VOC.exe"; Components: standalone
Name: "{group}\Uninstall VOC"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\VOC.exe"; Description: "Launch the VOC standalone app"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked
