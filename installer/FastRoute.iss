; Inno Setup script for FastRoute. Build it with tools\package.cmd, which stages the application into
; dist\FastRoute (cmake --install) and runs:
;   ISCC.exe /DAppVersion=<version> installer\FastRoute.iss
; Output: dist\FastRoute-<version>-windows-Setup.exe
;
; The installer asks whether to install for the current user only (no administrator rights, into
; %LOCALAPPDATA%\Programs) or for all users (Program Files). {auto*} folders and HKA registry keys
; follow that choice.
;
; The in-app updater (src/ui/UpdateChecker.cpp) runs this installer with
;   /SILENT /SP- /SUPPRESSMSGBOXES /NOCANCEL /NORESTART /CLOSEAPPLICATIONS /CURRENTUSER|/ALLUSERS
; and the last [Run] entry starts FastRoute again afterwards.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#define StageDir "..\dist\FastRoute"

[Setup]
; Never change AppId: it identifies the installation for upgrades and uninstalling.
AppId={{6F1B7C2E-4A8D-4E59-9C3B-2D7E8A1F5B40}
AppName=FastRoute
AppVersion={#AppVersion}
AppVerName=FastRoute {#AppVersion}
AppPublisher=FastRoute
AppPublisherURL=https://github.com/Vikvoch/FastRoute
AppSupportURL=https://github.com/Vikvoch/FastRoute/issues
AppUpdatesURL=https://github.com/Vikvoch/FastRoute/releases
VersionInfoVersion={#AppVersion}
DefaultDirName={autopf}\FastRoute
DefaultGroupName=FastRoute
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; Qt 6.8 needs Windows 10 or later.
MinVersion=10.0
OutputDir=..\dist
OutputBaseFilename=FastRoute-{#AppVersion}-windows-Setup
SetupIconFile=..\resources\FastRoute.ico
UninstallDisplayIcon={app}\FastRoute.exe
UninstallDisplayName=FastRoute
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
ChangesAssociations=yes
CloseApplications=yes
RestartApplications=no
ShowLanguageDialog=auto

; Language names are FastRoute's UI culture codes: the chosen one is stored for the application's first run.
[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "cs"; MessagesFile: "compiler:Languages\Czech.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "fi"; MessagesFile: "compiler:Languages\Finnish.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "lt"; MessagesFile: "languages\Lithuanian.isl"
Name: "no"; MessagesFile: "compiler:Languages\Norwegian.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "sv"; MessagesFile: "compiler:Languages\Swedish.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\FastRoute"; Filename: "{app}\FastRoute.exe"
Name: "{autodesktop}\FastRoute"; Filename: "{app}\FastRoute.exe"; Tasks: desktopicon

[Registry]
; .qrt documents open in FastRoute.
Root: HKA; Subkey: "Software\Classes\.qrt"; ValueType: string; ValueName: ""; ValueData: "FastRoute.Document"; Flags: uninsdeletevalue uninsdeletekeyifempty
Root: HKA; Subkey: "Software\Classes\.qrt\OpenWithProgids"; ValueType: string; ValueName: "FastRoute.Document"; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty
Root: HKA; Subkey: "Software\Classes\FastRoute.Document"; ValueType: string; ValueName: ""; ValueData: "FastRoute document"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\FastRoute.Document\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\FastRouteDocument.ico"
Root: HKA; Subkey: "Software\Classes\FastRoute.Document\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\FastRoute.exe"" ""%1"""
Root: HKA; Subkey: "Software\Classes\Applications\FastRoute.exe\SupportedTypes"; ValueType: string; ValueName: ".qrt"; ValueData: ""; Flags: uninsdeletekey
; Language chosen in the installer: FastRoute uses it on first run (src/app/main.cpp).
Root: HKA; Subkey: "Software\FastRoute"; ValueType: string; ValueName: "InstallerLanguage"; ValueData: "{language}"; Flags: uninsdeletekey

[Run]
Filename: "{app}\FastRoute.exe"; Description: "{cm:LaunchProgram,FastRoute}"; Flags: nowait postinstall skipifsilent
; After a silent update started from FastRoute: start it again, as the user (not elevated).
Filename: "{app}\FastRoute.exe"; Flags: nowait runasoriginaluser skipifnotsilent
