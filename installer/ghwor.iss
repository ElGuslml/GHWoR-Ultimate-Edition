; GHWoRRecomp's installer (Inno Setup 6.6 or later). recomp-tools' tools\release\Package-Release.ps1 builds it from the
; release folder it has just made, when Inno Setup is installed:
;   ISCC /DAppVersion=0.2.0 /DSourceDir=<release folder> /DOutputDir=<folder> installer\ghwor.iss
;
; - It installs only this project's files (the release folder: the executables, the DLLs, the documents, the
;   licenses, assets\README.md). The game's files come from the player's ISO: the launcher asks for it on its first
;   run.
; - For the current user, without administrator rights, in %LOCALAPPDATA%\Programs\GHWoRRecomp: the game writes its
;   saves next to itself (userdata\) and the launcher updates the files in place, which Program Files would not allow.
; - Installing a newer version over an installation (or over a portable folder) keeps the saves, the settings and the
;   game files.
; - Uninstalling asks before deleting the saves, achievements and settings, and before deleting the game files.
; POTCAWERecomp's installer, made general (recomp-tools' template).

#ifndef AppVersion
  #error Define AppVersion, SourceDir and OutputDir (see the top of this file)
#endif

#define AppName "GHWoR: Ultimate Edition"
#define ShortcutName "GHWoR - Ultimate Edition"
; The shortcuts' name before GHWoR: Ultimate Edition (2.0.0), taken away by an update.
#define OldShortcutName "Guitar Hero - Warriors of Rock"
#define LauncherExe "GH Warriors of Rock Launcher.exe"
; The project's public repository, once there is one ("https://github.com/<user>/GHWoRRecomp"): the links of the
; uninstall entry.
#define RepoUrl "https://github.com/ElGuslml/GHWoR-Ultimate-Edition"

; The file's version takes numbers alone: 0.1.1 for "0.1.1-beta.1".
#define FileVersion Copy(AppVersion, 1, Pos("-", AppVersion + "-") - 1)

[Setup]
; Never change the AppId: Windows knows the installation by it, and a newer installer finds the older one with it.
AppId={{DD99678D-F0E3-4D7B-9E99-3E22A271A300}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Gustavo Garcia
#if RepoUrl != ""
AppPublisherURL={#RepoUrl}
AppSupportURL={#RepoUrl}/issues
AppUpdatesURL={#RepoUrl}/releases
#endif
VersionInfoVersion={#FileVersion}.0
VersionInfoDescription={#AppName} setup
PrivilegesRequired=lowest
DefaultDirName={autopf}\GHWoRRecomp
DisableProgramGroupPage=yes
; The welcome page says what the installer does not bring (Inno Setup 6 hides it by default).
DisableWelcomePage=no
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\{#LauncherExe}
#if FileExists(AddBackslash(SourcePath) + "..\res\icon.ico")
SetupIconFile=..\res\icon.ico
#endif
WizardStyle=modern dark
WizardImageFile=wizard-202x386.png,wizard-336x643.png,wizard-430x824.png
WizardSmallImageFile=small-58.png,small-97.png,small-124.png
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; The launcher or the game running from the folder: closed with the Restart Manager before their files are replaced.
CloseApplications=yes
RestartApplications=no
Compression=lzma2/max
SolidCompression=yes
OutputDir={#OutputDir}
OutputBaseFilename=GHWoR-Ultimate-Edition-v{#AppVersion}-setup
ShowLanguageDialog=auto

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "german"; MessagesFile: "compiler:Languages\German.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "italian"; MessagesFile: "compiler:Languages\Italian.isl"

[Messages]
; The welcome page says what the installer does not bring: the game.
english.WelcomeLabel2=This will install [name/ver] on your computer.%n%nYou need your own copy of the game: the first time the launcher opens, it asks for the ISO of your Xbox 360 disc and extracts the game's files from it.
spanish.WelcomeLabel2=Este programa instalará [name/ver] en su sistema.%n%nNecesita su propia copia del juego: la primera vez que se abra, el launcher le pedirá la ISO de su disco de Xbox 360 y extraerá de ella los archivos del juego.
german.WelcomeLabel2=Dieser Assistent wird jetzt [name/ver] auf Ihrem Computer installieren.%n%nSie benötigen Ihre eigene Kopie des Spiels: Beim ersten Start fragt der Launcher nach der ISO Ihrer Xbox-360-Disc und extrahiert daraus die Spieldateien.
french.WelcomeLabel2=Cet assistant va vous guider dans l'installation de [name/ver] sur votre ordinateur.%n%nVous avez besoin de votre propre copie du jeu : à sa première ouverture, le launcher vous demandera l'ISO de votre disque Xbox 360 et en extraira les fichiers du jeu.
italian.WelcomeLabel2=[name/ver] sarà installato sul computer.%n%nServe la tua copia del gioco: la prima volta che si apre, il launcher ti chiederà la ISO del tuo disco Xbox 360 e ne estrarrà i file del gioco.

[CustomMessages]
english.DeleteUserData=Also delete your saves, achievements and settings?%n%nThey are in the game's folder (userdata and the .toml files). Choose No to keep them for a later installation.
spanish.DeleteUserData=¿Desea borrar también sus partidas guardadas, logros y ajustes?%n%nEstán en la carpeta del juego (userdata y los archivos .toml). Elija No para conservarlos para una instalación futura.
german.DeleteUserData=Sollen auch Ihre Spielstände, Erfolge und Einstellungen gelöscht werden?%n%nSie liegen im Ordner des Spiels (userdata und die .toml-Dateien). Wählen Sie Nein, um sie für eine spätere Installation zu behalten.
french.DeleteUserData=Supprimer aussi vos sauvegardes, succès et réglages ?%n%nIls se trouvent dans le dossier du jeu (userdata et les fichiers .toml). Choisissez Non pour les garder pour une installation ultérieure.
italian.DeleteUserData=Eliminare anche salvataggi, obiettivi e impostazioni?%n%nSi trovano nella cartella del gioco (userdata e i file .toml). Scegli No per conservarli per un'installazione futura.
english.DeleteGameFiles=Also delete the game files extracted from your disc (the assets folder, 5.9 GB)?%n%nTo play again, you would need your ISO.
spanish.DeleteGameFiles=¿Desea borrar también los archivos del juego extraídos de su disco (la carpeta assets, 5,9 GB)?%n%nPara volver a jugar necesitaría de nuevo su ISO.
german.DeleteGameFiles=Sollen auch die von Ihrer Disc extrahierten Spieldateien gelöscht werden (der Ordner assets, 5,9 GB)?%n%nUm wieder zu spielen, bräuchten Sie erneut Ihre ISO.
french.DeleteGameFiles=Supprimer aussi les fichiers du jeu extraits de votre disque (le dossier assets, 5,9 Go) ?%n%nPour rejouer, il vous faudrait à nouveau votre ISO.
italian.DeleteGameFiles=Eliminare anche i file del gioco estratti dal disco (la cartella assets, 5,9 GB)?%n%nPer giocare di nuovo servirà ancora la tua ISO.

english.InstallGameInput=Install Microsoft GameInput (Xbox One guitars, such as the PDP Riffmaster, need it)
spanish.InstallGameInput=Instalar Microsoft GameInput (lo necesitan las guitarras de Xbox One, como la PDP Riffmaster)
german.InstallGameInput=Microsoft GameInput installieren (Xbox-One-Gitarren wie die PDP Riffmaster brauchen es)
french.InstallGameInput=Installer Microsoft GameInput (nécessaire aux guitares Xbox One, comme la PDP Riffmaster)
italian.InstallGameInput=Installa Microsoft GameInput (serve alle chitarre Xbox One, come la PDP Riffmaster)

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[InstallDelete]
; The shortcuts of a version before GHWoR: Ultimate Edition, under their old name.
Type: files; Name: "{autoprograms}\{#OldShortcutName}.lnk"
Type: files; Name: "{autodesktop}\{#OldShortcutName}.lnk"

[Icons]
Name: "{autoprograms}\{#ShortcutName}"; Filename: "{app}\{#LauncherExe}"
Name: "{autodesktop}\{#ShortcutName}"; Filename: "{app}\{#LauncherExe}"; Tasks: desktopicon

[Run]
; Microsoft GameInput (Xbox One guitars and drum kits, such as the PDP Riffmaster, are read through its API 3): offered
; when the release has its installer and this PC lacks it. Its package installs for the whole PC, so Windows asks for an
; administrator's consent; the launcher's Controls page offers it again later.
Filename: "msiexec.exe"; Parameters: "/i ""{app}\GameInputRedist.msi"" /passive /norestart"; Description: "{cm:InstallGameInput}"; Flags: postinstall skipifsilent waituntilterminated shellexec; Check: NeedsGameInput
Filename: "{app}\{#LauncherExe}"; Description: "{cm:LaunchProgram,{#ShortcutName}}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; What the program writes itself besides the saves and the game files: an update's leftovers and the files a newer
; version added (the uninstaller only knows those it installed), the logs, the launcher's caches.
Type: filesandordirs; Name: "{app}\update"
Type: files; Name: "{app}\update-leftovers.txt"
Type: files; Name: "{app}\*.old-update"
Type: files; Name: "{app}\*.exe"
Type: files; Name: "{app}\*.dll"
Type: filesandordirs; Name: "{app}\licenses"
Type: filesandordirs; Name: "{app}\logs"

[Code]
var
  DeleteUserData: Boolean;
  DeleteGameFiles: Boolean;

// Microsoft GameInput's API 3 is its redistributable, GameInputRedist.dll 3 or newer, in Program Files\Microsoft
// GameInput or in System32 (Windows' own GameInput.dll is API 0). Asked for only when the release has its installer.
function NeedsGameInput: Boolean;
var
  Version: String;
begin
  Result := False;
  if not FileExists(ExpandConstant('{app}\GameInputRedist.msi')) then
    Exit;
  if GetVersionNumbersString(ExpandConstant('{commonpf64}\Microsoft GameInput\x64\GameInputRedist.dll'), Version) or
     GetVersionNumbersString(ExpandConstant('{sys}\GameInputRedist.dll'), Version) then
    Result := StrToIntDef(Copy(Version, 1, Pos('.', Version) - 1), 0) < 3
  else
    Result := True;
end;

// Before the files go, the questions; after, what was chosen. Nothing of the player's is deleted by a silent
// uninstall or by default (No is the default answer).
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  App: String;
begin
  App := ExpandConstant('{app}');
  if CurUninstallStep = usUninstall then
  begin
    DeleteUserData := False;
    DeleteGameFiles := False;
    if not UninstallSilent then
    begin
      if DirExists(App + '\userdata') or FileExists(App + '\ghwor_options.toml') or FileExists(App + '\ghwor.toml') then
        DeleteUserData := MsgBox(CustomMessage('DeleteUserData'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES;
      if FileExists(App + '\assets\default.xex') then
        DeleteGameFiles := MsgBox(CustomMessage('DeleteGameFiles'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES;
    end;
  end
  else if CurUninstallStep = usPostUninstall then
  begin
    if DeleteUserData then
    begin
      DelTree(App + '\userdata', True, True, True);
      DeleteFile(App + '\ghwor.toml');
      DeleteFile(App + '\ghwor_options.toml');
    end;
    if DeleteGameFiles then
      DelTree(App + '\assets', True, True, True);
    // The folder itself, once nothing is left in it.
    RemoveDir(App + '\assets');
    RemoveDir(App);
  end;
end;
