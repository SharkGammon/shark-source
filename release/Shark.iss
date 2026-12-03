; Shark.iss - Inno Setup script for the SHARK 1.0 Windows installer.
; STATUS: written but NOT TESTED (Inno Setup was not installed on the build machine when this was written).
;
; Build:  1) run  release\scripts\make-package.ps1  (creates release\Shark-1.0\)
;         2) "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" release\Shark.iss
;         -> release\Shark-1.0-Setup.exe
; The installer copies the same folder as the portable zip. It writes nothing to the user's profile
; (settings live in %USERPROFILE%\.gnubg and are kept when SHARK is uninstalled).

#define AppName "SHARK"
#define AppVersion "1.0"
#define AppURL "https://sharkgammon.com"

[Setup]
; a fixed GUID identifies the program for upgrades/uninstall; do not change it between releases
AppId={{6F0B2D3E-5A41-4C7E-9B0F-3D8E1A7C52A4}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=SHARK
AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}
AppUpdatesURL={#AppURL}
DefaultDirName={autopf}\Shark
DefaultGroupName=SHARK
DisableProgramGroupPage=yes
; licence page shows the GNU GPL text
LicenseFile=Shark-1.0\COPYING
InfoAfterFile=Shark-1.0\SHARK-NOTICE.txt
OutputDir=.
OutputBaseFilename=Shark-1.0-Setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; normal install for all users (asks for admin); the user may choose "only for me" in the dialog
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
UninstallDisplayIcon={app}\bin\gnubg.exe
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "Shark-1.0\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
; the start folder is bin (the program also finds its data when started from anywhere)
Name: "{autoprograms}\SHARK"; Filename: "{app}\bin\gnubg.exe"; WorkingDir: "{app}\bin"
Name: "{autodesktop}\SHARK"; Filename: "{app}\bin\gnubg.exe"; WorkingDir: "{app}\bin"; Tasks: desktopicon

[Run]
Filename: "{app}\bin\gnubg.exe"; WorkingDir: "{app}\bin"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

; No [UninstallDelete] for %USERPROFILE%\.gnubg on purpose: the user's settings and matches stay.

