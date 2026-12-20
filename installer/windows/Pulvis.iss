; Payload contains the three checked VST3 bundles, LICENSE and README.txt.
#ifndef Payload
  #error "Missing verified payload"
#endif
#ifdef TestRoot
  #define Plugins "{app}\VST3"
#else
  #define Plugins "{commoncf64}\VST3"
#endif

[Setup]
AppName=Pulvis VST3
AppVersion=1.0
AppPublisher=Zhang Shengwei
AppCopyright=Copyright (C) 2026 Zhang Shengwei
VersionInfoVersion=1.0.0.0
VersionInfoDescription=Pulvis VST3 1.0 Setup
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
#ifdef TestRoot
AppId=PulvisIsolatedTest
DefaultDirName={#TestRoot}
PrivilegesRequired=lowest
CreateUninstallRegKey=no
OutputBaseFilename=Pulvis-test
#else
AppId={{36F44FB8-A75E-435F-925A-C12EAB1DDFF0}
DefaultDirName={autopf}\Pulvis VST3
PrivilegesRequired=admin
OutputBaseFilename=Pulvis-VST3-1.0-windows-x64
#endif
UsePreviousAppDir=no
UsePreviousLanguage=no
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=no
ShowLanguageDialog=yes
LicenseFile={#Payload}\LICENSE
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
RestartApplications=no
OutputDir={#OutDir}

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "zh"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"

[Messages]
en.WelcomeLabel2=Close your DAW before installing Pulvis Freeze FX, Grain Osc and Grain Sample.%n%nSetup updates the VST3 copies in Common Files. Move duplicate copies out of other scan folders first. Keep the older Grain Instrument for projects that use it.
zh.WelcomeLabel2=请先关闭宿主。安装程序将安装或更新公共 VST3 目录下的 Pulvis Freeze FX、Grain Osc 和 Grain Sample。%n%n请先移走其他扫描目录中的重复副本。旧工程如果依赖 Grain Instrument，请保留旧插件。
ru.WelcomeLabel2=Закройте DAW. Будут установлены или обновлены Pulvis Freeze FX, Grain Osc и Grain Sample в общей папке VST3.%n%nУберите дубликаты из других папок сканирования. Сохраните старый Grain Instrument для проектов, где он нужен.
en.FinishedLabelNoIcons=Open your DAW, rescan VST3 plugins and search for Pulvis. Insert Freeze FX on an audio track and the two Grain instruments on MIDI instrument tracks.
zh.FinishedLabelNoIcons=打开宿主，重新扫描 VST3，搜索 Pulvis。音频轨使用 Freeze FX，接收 MIDI 的乐器轨使用两款 Grain 乐器。
ru.FinishedLabelNoIcons=Откройте DAW, обновите список VST3 и найдите Pulvis. Используйте Freeze FX на аудиодорожке, а инструменты Grain на инструментальных дорожках с MIDI.

[Files]
Source: "{#Payload}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\README.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\Pulvis Freeze FX.vst3\*"; DestDir: "{#Plugins}\Pulvis Freeze FX.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Payload}\Pulvis Grain Osc.vst3\*"; DestDir: "{#Plugins}\Pulvis Grain Osc.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Payload}\Pulvis Grain Sample.vst3\*"; DestDir: "{#Plugins}\Pulvis Grain Sample.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
