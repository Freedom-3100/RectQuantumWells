[Setup]
AppId={{82921E35-AFAC-48F4-A8BB-61CD72CE6E33}
AppName=RectQuantumWells
AppVersion={#AppVersion}
AppPublisher=RectQuantumWells contributors
AppPublisherURL=https://github.com/Freedom-3100/RectQuantumWells
DefaultDirName={autopf}\RectQuantumWells
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\QuantumWellsUI.exe
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
MinVersion=10.0
InfoBeforeFile={#PackageDir}\LICENSE.txt
OutputBaseFilename=RectQuantumWells-Setup-x64
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Files]
Source: "{#PackageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RuntimeInstaller}"; DestName: "vc_redist.x64.exe"; Flags: dontcopy

[Icons]
Name: "{autoprograms}\RectQuantumWells"; Filename: "{app}\QuantumWellsUI.exe"; WorkingDir: "{app}"

[Run]
Filename: "{app}\QuantumWellsUI.exe"; Description: "{cm:LaunchProgram,RectQuantumWells}"; Flags: nowait postinstall skipifsilent unchecked

[CustomMessages]
english.RuntimeInstallError=Microsoft Visual C++ Redistributable could not be installed. Error code: %1.
russian.RuntimeInstallError=Не удалось установить Microsoft Visual C++ Redistributable. Код ошибки: %1.

[Code]
const
  RuntimeRestartRequired = 3010;

var
  RuntimeNeedsRestart: Boolean;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ResultCode: Integer;
begin
  Result := '';
  ExtractTemporaryFile('vc_redist.x64.exe');
  if not Exec(ExpandConstant('{tmp}\vc_redist.x64.exe'), '/install /quiet /norestart', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    Result := FmtMessage(CustomMessage('RuntimeInstallError'), [IntToStr(ResultCode)])
  else if ResultCode = RuntimeRestartRequired then
    RuntimeNeedsRestart := True
  else if ResultCode <> 0 then
    Result := FmtMessage(CustomMessage('RuntimeInstallError'), [IntToStr(ResultCode)]);
end;

function NeedRestart(): Boolean;
begin
  Result := RuntimeNeedsRestart;
end;
