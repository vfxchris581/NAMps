; Usage: iscc /DVersion=0.1.0 /DArtefacts=<dir with "Standalone" and "VST3"> installer\windows.iss
[Setup]
AppId={{4065BC72-4C53-45E6-A3D6-BAEDE16A520E}
AppName=NAMps
AppVersion={#Version}
AppPublisher=vfxchris581
DefaultDirName={autopf}\NAMps
DefaultGroupName=NAMps
UsePreviousAppDir=no
UsePreviousGroup=no
SetupIconFile={#Artefacts}\..\JuceLibraryCode\icon.ico
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=..\dist
OutputBaseFilename=NAMps-{#Version}-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\NAMps.exe
[Components]
Name: app; Description: Standalone app; Types: full custom
Name: vst3; Description: VST3 plugin; Types: full custom
[Files]
Source: "{#Artefacts}\Standalone\NAMps.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Artefacts}\VST3\NAMps.vst3\*"; DestDir: "{commoncf64}\VST3\NAMps.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs
Source: "..\docs\Circuit-Manual.pdf"; DestDir: "{app}"; DestName: "Circuit Bench Manual.pdf"; Flags: ignoreversion
[Icons]
Name: "{group}\Circuit Bench Manual"; Filename: "{app}\Circuit Bench Manual.pdf"
Name: "{group}\NAMps"; Filename: "{app}\NAMps.exe"; Components: app
[Run]
Filename: "{app}\NAMps.exe"; Description: "Start NAMps"; Flags: nowait postinstall skipifsilent; Components: app
