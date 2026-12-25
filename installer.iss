[Setup]
AppName=Umbra Verb
AppVersion=1.0.0
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
Uninstallable=yes
UninstallFilesDir={commonappdata}\UmbraVerb
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=installer
OutputBaseFilename=UmbraVerb-Setup

[Files]
Source: "build\UmbraVerb_artefacts\Release\VST3\Umbra Verb.vst3\*"; DestDir: "{commoncf64}\VST3\Umbra Verb.vst3"; Flags: recursesubdirs ignoreversion
