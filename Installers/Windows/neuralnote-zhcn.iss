#ifndef PayloadDir
#error Set PayloadDir to the directory prepared by Tools/package_zhcn_windows.ps1.
#endif

[Setup]
AppId={{A8C5B092-49D3-4799-8A72-8F8EF7A19F5A}
AppName=NeuralNote zh-CN
AppVersion=2.2.1
AppPublisher=NeuralNote zh-CN (unofficial)
AppPublisherURL=https://github.com/DamRsn/NeuralNote
DefaultDirName={localappdata}\Programs\NeuralNote zh-CN
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
MinVersion=10.0
UninstallDisplayIcon={app}\NeuralNote zh-CN.exe
OutputBaseFilename=NeuralNote-2.2.1-zh-CN-Windows-x64-Setup
Compression=lzma2/normal
SolidCompression=yes
WizardStyle=modern

#ifdef ChineseMessages
[Languages]
Name: "chinesesimp"; MessagesFile: "{#ChineseMessages}"
Name: "english"; MessagesFile: "compiler:Default.isl"
#endif

[Files]
Source: "{#PayloadDir}\NeuralNote zh-CN.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#PayloadDir}\README-zh-CN.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#PayloadDir}\Licenses\*"; DestDir: "{app}\Licenses"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{userprograms}\NeuralNote zh-CN"; Filename: "{app}\NeuralNote zh-CN.exe"; WorkingDir: "{app}"
