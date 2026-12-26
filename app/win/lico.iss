; Instalator Inno Setup: ISCC /DLicoVer=0.9 /DLicoSrc=<folder z Lico.exe> /DLicoOut=<folder wyniku> lico.iss
[Setup]
AppId={{7B0B9C1E-52C4-4C36-9D0B-6E0F6D7C1A52}
AppName=Lico
AppVersion={#LicoVer}
AppPublisher=Lico
; pełny opis pliku instalatora; bez niego Windows pokazuje pustą wersję, a antywirusy są bardziej podejrzliwe
VersionInfoVersion={#LicoVer}
VersionInfoCompany=Lico
VersionInfoProductName=Lico
VersionInfoDescription=Instalator programu Lico
VersionInfoOriginalFileName=Lico-{#LicoVer}-instalator.exe
DefaultDirName={autopf}\Lico
DefaultGroupName=Lico
DisableProgramGroupPage=yes
; bez uprawnień administratora, tylko dla bieżącego użytkownika
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#LicoOut}
OutputBaseFilename=Lico-{#LicoVer}-instalator
SetupIconFile=lico.ico
UninstallDisplayIcon={app}\Lico.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ChangesAssociations=yes
[Languages]
Name: "pl"; MessagesFile: "compiler:Languages\Polish.isl"
[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"
[InstallDelete]
; stare biblioteki nie mogą zostać po aktualizacji
Type: files; Name: "{app}\*.dll"
Type: filesandordirs; Name: "{app}\qml"
Type: filesandordirs; Name: "{app}\plugins"
[Files]
Source: "{#LicoSrc}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion
[Icons]
Name: "{group}\Lico"; Filename: "{app}\Lico.exe"
Name: "{userdesktop}\Lico"; Filename: "{app}\Lico.exe"; Tasks: desktopicon
[Registry]
; „Otwórz za pomocą” dla plików RAW, bez przejmowania domyślnego programu
Root: HKCU; Subkey: "Software\Classes\Applications\Lico.exe"; ValueType: string; ValueName: "FriendlyAppName"; ValueData: "Lico"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Applications\Lico.exe\shell\open\command"; ValueType: string; ValueData: """{app}\Lico.exe"" ""%1"""
Root: HKCU; Subkey: "Software\Classes\Applications\Lico.exe\SupportedTypes"; ValueType: string; ValueName: ".arw"; ValueData: ""
Root: HKCU; Subkey: "Software\Classes\Applications\Lico.exe\SupportedTypes"; ValueType: string; ValueName: ".dng"; ValueData: ""
[Run]
Filename: "{app}\Lico.exe"; Description: "{cm:LaunchProgram,Lico}"; Flags: nowait postinstall skipifsilent
