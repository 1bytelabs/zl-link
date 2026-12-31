; Instalador do ZL Link no padrão ZL (Marca_ZL\Padrao_Instalador): VST3 + plugin do OBS.
; Compile com packaging\build.ps1.
#define Nome    "ZL Link"
#define Versao  "0.1.1"
#define Regra   "ZL Link (rede local)"

[Setup]
AppName={#Nome}
AppVersion={#Versao}
AppId={#Nome}
AppPublisher=1Byte Labs
AppPublisherURL=https://1bytelabs.com.br
DefaultDirName={autopf}\{#Nome}
OutputDir=build
OutputBaseFilename=ZLLink-Setup-{#Versao}
SetupIconFile=build\icon.ico
UninstallDisplayIcon={app}\icon.ico
UninstallDisplayName={#Nome}
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
CloseApplications=yes
WizardStyle=modern dark
DisableWelcomePage=yes
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
ShowLanguageDialog=yes
LanguageDetectionMethod=uilanguage

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "pt"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[CustomMessages]
en.StartTitle=Let's install
pt.StartTitle=Vamos instalar
es.StartTitle=Vamos a instalar
en.StartSub=Free. Close Reaper and OBS before installing.
pt.StartSub=Gratuito. Feche o Reaper e o OBS antes de instalar.
es.StartSub=Gratuito. Cierre Reaper y OBS antes de instalar.
en.Vst=VST3 plugin (Reaper and other audio programs)
pt.Vst=Plugin VST3 (Reaper e outros programas de áudio)
es.Vst=Plugin VST3 (Reaper y otros programas de audio)
en.Obs=Plugin for OBS Studio 32 or newer
pt.Obs=Plugin para o OBS Studio 32 ou mais novo
es.Obs=Plugin para OBS Studio 32 o más nuevo
en.ObsDir=OBS folder (installed or portable)
pt.ObsDir=Pasta do OBS (instalado ou portátil)
es.ObsDir=Carpeta de OBS (instalado o portátil)
en.Firewall=Allow ZL Link in Windows Firewall (private networks)
pt.Firewall=Permitir o ZL Link no Firewall do Windows (redes particulares)
es.Firewall=Permitir ZL Link en el Firewall de Windows (redes privadas)
en.BadObs=OBS 32 or newer (64-bit) was not found in this folder. Choose the OBS folder or uncheck the OBS plugin.
pt.BadObs=Não encontrei o OBS 32 ou mais novo (64 bits) nesta pasta. Escolha a pasta do OBS ou desmarque o plugin do OBS.
es.BadObs=No se encontró OBS 32 o más nuevo (64 bits) en esta carpeta. Elija la carpeta de OBS o desmarque el plugin.
en.Nothing=Select at least one plugin.
pt.Nothing=Marque pelo menos um plugin.
es.Nothing=Marque al menos un plugin.
en.Installing=Installing…
pt.Installing=Instalando…
es.Installing=Instalando…
en.DoneTitle={#Nome} installed
pt.DoneTitle={#Nome} instalado
es.DoneTitle={#Nome} instalado
en.Done=Open Reaper or OBS and add ZL Link.
pt.Done=Abra o Reaper ou o OBS e adicione o ZL Link.
es.Done=Abra Reaper u OBS y agregue ZL Link.

[Files]
Source: "build\icon.ico"; DestDir: "{app}"; Flags: ignoreversion; BeforeInstall: MostraArquivo
Source: "..\..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion; BeforeInstall: MostraArquivo
Source: "..\build-vst3\ZLLink_artefacts\Release\VST3\ZL Link.vst3\*"; DestDir: "{commoncf64}\VST3\ZL Link.vst3"; Flags: ignoreversion recursesubdirs; Check: WantVst; BeforeInstall: MostraArquivo
Source: "..\build-obs\Release\zl-link.dll"; DestDir: "{code:ObsPluginDir}"; Flags: ignoreversion; Check: WantObs; BeforeInstall: MostraArquivo
Source: "..\third_party\ndi\runtime\Processing.NDI.Lib.x64.dll"; DestDir: "{code:ObsPluginDir}"; Flags: ignoreversion; Check: WantObs; BeforeInstall: MostraArquivo
Source: "build\side_pt.bmp"; DestName: "side_pt.bmp"; Flags: dontcopy
Source: "build\side_pt.bmp"; DestName: "side_en.bmp"; Flags: dontcopy
Source: "build\side_pt.bmp"; DestName: "side_es.bmp"; Flags: dontcopy

[Run]
; A regra é apagada antes para não se repetir em reinstalações.
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""{#Regra}"""; Flags: runhidden; Check: WantFirewall
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall add rule name=""{#Regra}"" dir=in action=allow profile=private protocol=TCP localport=5960-5990"; Flags: runhidden; Check: WantFirewall
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall add rule name=""{#Regra}"" dir=in action=allow profile=private protocol=UDP localport=5960-5990"; Flags: runhidden; Check: WantFirewall

[UninstallRun]
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""{#Regra}"""; Flags: runhidden; RunOnceId: "firewall"

[Code]
var
  StartPage: TWizardPage;
  CkVst, CkObs, CkFirewall: TNewCheckBox;
  ObsBox: TNewEdit;
  Side: TBitmapImage;
  FileList: TNewMemo;
  PctLabel: TNewStaticText;

function WantVst: Boolean;
begin
  Result := CkVst.Checked;
end;

function WantObs: Boolean;
begin
  Result := CkObs.Checked;
end;

function WantFirewall: Boolean;
begin
  Result := CkFirewall.Checked;
end;

// aceita a raiz do OBS ou a pasta bin\64bit
function ObsRoot(S: String): String;
begin
  Result := RemoveBackslashUnlessRoot(Trim(S));
  if CompareText(Copy(Result, Length(Result) - 9, 10), '\bin\64bit') = 0 then
    Delete(Result, Length(Result) - 9, 10);
end;

function ObsMajor(Root: String): Integer;
var
  MS, LS: Cardinal;
begin
  Result := 0;
  if GetVersionNumbers(Root + '\bin\64bit\obs64.exe', MS, LS) then Result := MS shr 16;
end;

function InstalledObs: String;
var
  S: String;
begin
  if not RegQueryStringValue(HKLM64, 'SOFTWARE\OBS Studio', '', S) then S := ExpandConstant('{commonpf64}\obs-studio');
  Result := ObsRoot(S);
end;

function Portable(Root: String): Boolean;
begin
  Result := (CompareText(Root, InstalledObs) <> 0) or
    FileExists(Root + '\portable_mode') or FileExists(Root + '\portable_mode.txt') or
    FileExists(Root + '\obs_portable_mode') or FileExists(Root + '\obs_portable_mode.txt');
end;

// OBS instalado: ProgramData. OBS portátil: pasta plugins dentro dele.
// OBS 32 espera a DLL em bin\64bit; do 33 em diante ela fica na raiz do plugin.
function ObsPluginDir(Param: String): String;
var
  Root: String;
begin
  Root := ObsRoot(ObsBox.Text);
  if Portable(Root) then Result := Root + '\plugins\zl-link'
  else Result := ExpandConstant('{commonappdata}\obs-studio\plugins\zl-link');
  if ObsMajor(Root) < 33 then Result := Result + '\bin\64bit';
end;

procedure MostraArquivo;
begin
  if FileList.Lines.Count > 500 then FileList.Lines.Delete(0);
  FileList.Lines.Add(ExtractFileName(ExpandConstant(CurrentFileName)));
  FileList.SelStart := Length(FileList.Text);
  SendMessage(FileList.Handle, $00B7, 0, 0);
end;

function NewText(AParent: TWinControl; const Caption: String; X, Y, W, H, Size: Integer; Bold: Boolean): TNewStaticText;
begin
  Result := TNewStaticText.Create(WizardForm);
  Result.Parent := AParent;
  Result.AutoSize := False;
  Result.WordWrap := True;
  Result.SetBounds(X, Y, W, H);
  if Size > 0 then Result.Font.Size := Size;
  if Bold then Result.Font.Style := [fsBold];
  Result.Caption := Caption;
end;

function NewCheck(const Caption: String; Y, W: Integer; Checked: Boolean): TNewCheckBox;
begin
  Result := TNewCheckBox.Create(WizardForm);
  Result.Parent := StartPage.Surface;
  Result.SetBounds(0, Y, W, ScaleY(21));
  Result.Caption := Caption;
  Result.Checked := Checked;
end;

procedure BrowseClick(Sender: TObject);
var
  d: String;
begin
  d := ObsBox.Text;
  if BrowseForFolder('', d, False) then ObsBox.Text := ObsRoot(d);
end;

procedure InitializeWizard;
var
  art, w, h, x: Integer;
  P: TNewNotebookPage;
  Browse: TNewButton;
begin
  art := ScaleX(220);
  WizardForm.ClientWidth := ScaleX(680);
  WizardForm.ClientHeight := ScaleY(430);
  WizardForm.MainPanel.Visible := False;
  WizardForm.Bevel1.Visible := False;
  WizardForm.Bevel.Visible := False;
  WizardForm.OuterNotebook.SetBounds(art, 0, WizardForm.ClientWidth - art, WizardForm.ClientHeight - ScaleY(48));
  x := ScaleX(26);
  w := WizardForm.OuterNotebook.Width - 2 * x;
  h := WizardForm.OuterNotebook.Height - ScaleY(30);
  WizardForm.InnerNotebook.SetBounds(x, ScaleY(24), w, h);

  ExtractTemporaryFile('side_' + ActiveLanguage + '.bmp');
  Side := TBitmapImage.Create(WizardForm);
  Side.Parent := WizardForm;
  Side.SetBounds(0, 0, art, WizardForm.ClientHeight);
  Side.Stretch := True;
  Side.Bitmap.LoadFromFile(ExpandConstant('{tmp}\side_' + ActiveLanguage + '.bmp'));
  Side.BringToFront;

  StartPage := CreateCustomPage(wpWelcome, CustomMessage('StartTitle'), '');
  NewText(StartPage.Surface, CustomMessage('StartTitle'), 0, 0, w, ScaleY(32), 16, True);
  NewText(StartPage.Surface, CustomMessage('StartSub'), 0, ScaleY(36), w, ScaleY(20), 0, False);
  CkVst := NewCheck(CustomMessage('Vst'), ScaleY(76), w, True);
  CkObs := NewCheck(CustomMessage('Obs'), ScaleY(108), w, ObsMajor(InstalledObs) >= 32);
  NewText(StartPage.Surface, CustomMessage('ObsDir'), 0, ScaleY(144), w, ScaleY(18), 0, False);
  ObsBox := TNewEdit.Create(WizardForm);
  ObsBox.Parent := StartPage.Surface;
  ObsBox.SetBounds(0, ScaleY(164), w - ScaleX(104), ScaleY(23));
  ObsBox.Text := ExpandConstant('{param:OBSDIR|' + InstalledObs + '}');
  Browse := TNewButton.Create(WizardForm);
  Browse.Parent := StartPage.Surface;
  Browse.SetBounds(w - ScaleX(96), ScaleY(162), ScaleX(96), ScaleY(27));
  Browse.Caption := SetupMessage(msgButtonWizardBrowse);
  Browse.OnClick := @BrowseClick;
  CkFirewall := NewCheck(CustomMessage('Firewall'), ScaleY(208), w, True);

  P := WizardForm.InstallingPage;
  WizardForm.StatusLabel.Visible := False;
  WizardForm.FilenameLabel.Visible := False;
  NewText(P, CustomMessage('Installing'), 0, 0, w, ScaleY(32), 16, True);
  PctLabel := NewText(P, '0%', 0, ScaleY(36), w, ScaleY(18), 0, False);
  WizardForm.ProgressGauge.SetBounds(0, ScaleY(62), w, ScaleY(10));
  FileList := TNewMemo.Create(WizardForm);
  FileList.Parent := P;
  FileList.SetBounds(0, ScaleY(88), w, WizardForm.InnerNotebook.Height - ScaleY(88));
  FileList.ReadOnly := True;
  FileList.TabStop := False;
  FileList.WordWrap := False;
  FileList.ScrollBars := ssNone;
  FileList.Font.Name := 'Consolas';
  FileList.Font.Size := 8;

  WizardForm.WizardBitmapImage2.Visible := False;
  WizardForm.FinishedHeadingLabel.SetBounds(x, ScaleY(130), w, ScaleY(36));
  WizardForm.FinishedHeadingLabel.Caption := CustomMessage('DoneTitle');
  WizardForm.FinishedLabel.Visible := False;
  WizardForm.RunList.Visible := False;
  NewText(WizardForm.FinishedPage, CustomMessage('Done'), x, ScaleY(172), w, ScaleY(40), 0, False);
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  Side.BringToFront;
  if CurPageID = StartPage.ID then
  begin
    WizardForm.NextButton.Caption := SetupMessage(msgButtonInstall);
    WizardForm.BackButton.Visible := False;
  end;
end;

function Problem: String;
begin
  Result := '';
  if not WantVst and not WantObs then Result := CustomMessage('Nothing')
  else if WantObs and (ObsMajor(ObsRoot(ObsBox.Text)) < 32) then Result := CustomMessage('BadObs');
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if (CurPageID = StartPage.ID) and (Problem <> '') then
  begin
    SuppressibleMsgBox(Problem, mbError, MB_OK, IDOK);
    Result := False;
  end;
end;

// vale também para a instalação silenciosa, que não passa pelo botão
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := Problem;
end;

procedure CurInstallProgressChanged(CurProgress, MaxProgress: Integer);
begin
  if MaxProgress > 0 then PctLabel.Caption := IntToStr((CurProgress div 100) * 100 div ((MaxProgress div 100) + 1)) + '%';
end;
