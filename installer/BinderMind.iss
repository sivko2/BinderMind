; BinderMind - Knowledge Management System with AI: Windows 11 installer (Inno Setup 6).
; Built by the CMake target "installer", which passes:
;   /DSourceDir=<folder with BinderMind.exe and the Qt runtime>
;   /DVersionFile=<generated BinderMind_version.iss with BinderMindVersion and BinderMindBuild>

#ifdef VersionFile
  #include VersionFile
#endif

#ifndef BinderMindVersion
  #define BinderMindVersion "0.5"
#endif

#ifndef BinderMindBuild
  #define BinderMindBuild "0"
#endif

#ifndef SourceDir
  #define SourceDir "..\build\deploy"
#endif

#define BinderMindName "BinderMind"
#define BinderMindFullName "BinderMind - Knowledge Management System with AI"
#define BinderMindPublisher "Pronic Apps, Roman Verhovšek s.p."
#define BinderMindExe "BinderMind.exe"
#define BinderMindAppId "CF8C9638-C3C1-4DEE-B218-535B91E1FB61"

[Setup]
AppId={{{#BinderMindAppId}}
AppName={#BinderMindFullName}
AppVersion={#BinderMindVersion}-b{#BinderMindBuild}
AppVerName={#BinderMindFullName} v{#BinderMindVersion}-b{#BinderMindBuild}
AppPublisher={#BinderMindPublisher}
AppCopyright=Copyright © {#GetDateTimeString('yyyy', '', '')} {#BinderMindPublisher}
VersionInfoVersion={#BinderMindVersion}.{#BinderMindBuild}.0
VersionInfoProductName={#BinderMindFullName}
VersionInfoCompany={#BinderMindPublisher}
VersionInfoDescription={#BinderMindFullName} Setup
DefaultDirName={autopf}\{#BinderMindName}
DisableDirPage=yes
DefaultGroupName={#BinderMindName}
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.22000
OutputBaseFilename=BinderMindSetup-v{#BinderMindVersion}-b{#BinderMindBuild}
SetupIconFile=..\resources\icons\BinderMind.ico
UninstallDisplayIcon={app}\{#BinderMindExe}
UninstallDisplayName={#BinderMindFullName}
WizardStyle=modern
WizardSmallImageFile=wizard-small-100.bmp,wizard-small-125.bmp,wizard-small-150.bmp,wizard-small-175.bmp,wizard-small-200.bmp
Compression=lzma2/max
SolidCompression=yes
CloseApplications=no
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
; Short texts: the window is lower than usual
english.SelectTasksLabel2=Select the additional tasks, then click Next.
english.FinishedHeadingLabel=[name] is installed
english.FinishedLabel=Start it from the Start menu.
english.FinishedLabelNoIcons=Start it from the Start menu.

[Tasks]
; No group title: it would push the check box out of the low window
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#BinderMindName}"; Filename: "{app}\{#BinderMindExe}"; Comment: "{#BinderMindFullName}"
Name: "{autodesktop}\{#BinderMindName}"; Filename: "{app}\{#BinderMindExe}"; Comment: "{#BinderMindFullName}"; Tasks: desktopicon

[Run]
; "Run BinderMind" on the last page: unchecked by default, started with the installer's administrator rights
Filename: "{app}\{#BinderMindExe}"; Description: "Run BinderMind"; Flags: postinstall nowait skipifsilent unchecked

[UninstallDelete]
Type: dirifempty; Name: "{app}"

[Code]
const
  // Insert-after value that places a window above all non-topmost windows
  HWND_TOPMOST = -1;
  // SetWindowPos flags: keep the size and position
  SWP_NOSIZE = $0001;
  SWP_NOMOVE = $0002;
  // Registry key holding BinderMind's settings
  SETTINGS_KEY = 'Software\BinderMind\BinderMind';
  // Parent key of the settings
  COMPANY_KEY = 'Software\BinderMind';
  // Entry of the setting "Start at login", and what the Task Manager notes about it
  RUN_KEY = 'Software\Microsoft\Windows\CurrentVersion\Run';
  APPROVED_KEY = 'Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run';
  // Space around the icon in the upper right corner, in points
  ICON_SPACING = 10;
  // Height of the wizard in percent of the usual height
  HEIGHT_PERCENT = 60;

function SetWindowPos(hWnd: HWND; hWndInsertAfter: HWND; X, Y, cx, cy: Integer; uFlags: UINT): BOOL;
  external 'SetWindowPos@user32.dll stdcall';

// Keeps a setup window above all other windows.
procedure MakeTopmost(Handle: HWND);
begin
  SetWindowPos(Handle, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOSIZE or SWP_NOMOVE);
end;

// Closes a running BinderMind: first politely (it finishes its database), then by force.
procedure StopBinderMind(ExePath: String);
var
  ResultCode: Integer;
begin
  if FileExists(ExePath) then
  begin
    Exec(ExePath, '--quit', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
    Sleep(2500);
  end;
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /T /IM {#BinderMindExe}', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  Sleep(500);
end;

// Returns the uninstall command of an installed BinderMind, or an empty string.
function InstalledUninstaller(): String;
var
  Key: String;
begin
  Result := '';
  Key := 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{' + '{#BinderMindAppId}' + '}_is1';
  if not RegQueryStringValue(HKLM, Key, 'UninstallString', Result) then
  begin
    RegQueryStringValue(HKCU, Key, 'UninstallString', Result);
  end;
end;

// True when the command line contains the given switch.
function HasSwitch(Name: String): Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
  begin
    if CompareText(ParamStr(I), Name) = 0 then
    begin
      Result := True;
    end;
  end;
end;

// Places the icon in the upper right corner with the same space above, below and beside it.
procedure PlaceIcon();
var
  Side: Integer;
begin
  Side := WizardForm.MainPanel.Height - 2 * ScaleY(ICON_SPACING);
  WizardForm.WizardSmallBitmapImage.Stretch := True;
  WizardForm.WizardSmallBitmapImage.SetBounds(
    WizardForm.MainPanel.Width - Side - ScaleX(ICON_SPACING), ScaleY(ICON_SPACING), Side, Side);
end;

// Lowers the wizard to a part of its usual height; the pages and buttons follow through their anchors.
procedure ReduceHeight();
var
  Removed: Integer;
begin
  Removed := WizardForm.Height * (100 - HEIGHT_PERCENT) div 100;
  WizardForm.Height := WizardForm.Height - Removed;
  WizardForm.Top := WizardForm.Top + Removed div 2;
end;

procedure InitializeWizard();
begin
  ReduceHeight();
  PlaceIcon();
  MakeTopmost(WizardForm.Handle);
end;

// Moves the "Run BinderMind" check box right below the text of the last page.
procedure PlaceRunList();
begin
  // One line only (without "Click Finish to exit Setup"), so the check box fits below it
  WizardForm.FinishedLabel.Caption := 'Start it from the Start menu, or run it now:';
  WizardForm.AdjustLabelHeight(WizardForm.FinishedHeadingLabel);
  WizardForm.FinishedLabel.Top := WizardForm.FinishedHeadingLabel.Top + WizardForm.FinishedHeadingLabel.Height + ScaleY(8);
  WizardForm.AdjustLabelHeight(WizardForm.FinishedLabel);
  WizardForm.RunList.Top := WizardForm.FinishedLabel.Top + WizardForm.FinishedLabel.Height + ScaleY(8);
  WizardForm.RunList.Height := WizardForm.FinishedPage.ClientHeight - WizardForm.RunList.Top - ScaleY(4);
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  MakeTopmost(WizardForm.Handle);

  if CurPageID = wpFinished then
  begin
    PlaceRunList();
  end;
end;

// Before files are copied: stop BinderMind and silently remove any installed version
// (its settings, knowledge and language models are kept).
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Uninstaller: String;
  ResultCode: Integer;
  Tries: Integer;
begin
  Result := '';
  StopBinderMind(ExpandConstant('{app}\{#BinderMindExe}'));
  Uninstaller := RemoveQuotes(InstalledUninstaller());
  if (Uninstaller <> '') and FileExists(Uninstaller) then
  begin
    WizardForm.PreparingLabel.Caption := 'Removing the installed version of BinderMind...';
    if not Exec(Uninstaller, '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /KEEPSETTINGS', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    begin
      Result := 'The installed version of BinderMind could not be removed: ' + SysErrorMessage(ResultCode);
    end;

    // The uninstaller deletes itself a moment after it has ended; new files must not mix with that
    Tries := 0;
    while FileExists(Uninstaller) and (Tries < 60) do
    begin
      Sleep(250);
      Tries := Tries + 1;
    end;
  end;
end;

procedure InitializeUninstallProgressForm();
begin
  MakeTopmost(UninstallProgressForm.Handle);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
  begin
    StopBinderMind(ExpandConstant('{app}\{#BinderMindExe}'));
  end;

  // A real uninstall also forgets the settings; an upgrade (/KEEPSETTINGS) keeps them
  if (CurUninstallStep = usPostUninstall) and not HasSwitch('/KEEPSETTINGS') then
  begin
    RegDeleteKeyIncludingSubkeys(HKCU, SETTINGS_KEY);
    RegDeleteKeyIfEmpty(HKCU, COMPANY_KEY);
    RegDeleteValue(HKCU, RUN_KEY, '{#BinderMindName}');
    // Downloaded language models
    DelTree(ExpandConstant('{localappdata}\BinderMind\models'), True, True, True);
    // The notes and the texts of scanned pages exist only here, so nobody should lose them by accident. A silent uninstall keeps them
    if FileExists(ExpandConstant('{localappdata}\BinderMind\knowledge.db')) or DirExists(ExpandConstant('{localappdata}\BinderMind\scans')) then
    begin
      if SuppressibleMsgBox('Do you also want to delete your knowledge (your notes, the texts of scanned pages and what BinderMind learned from your documents)?'
        + #13#10#13#10 + 'Your documents themselves are not touched.', mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDNO) = IDYES then
      begin
        DeleteFile(ExpandConstant('{localappdata}\BinderMind\knowledge.db'));
        DeleteFile(ExpandConstant('{localappdata}\BinderMind\knowledge.db-wal'));
        DeleteFile(ExpandConstant('{localappdata}\BinderMind\knowledge.db-shm'));
        DelTree(ExpandConstant('{localappdata}\BinderMind\scans'), True, True, True);
      end;
    end;
    RemoveDir(ExpandConstant('{localappdata}\BinderMind'));
    RegDeleteValue(HKCU, APPROVED_KEY, '{#BinderMindName}');
  end;
end;
