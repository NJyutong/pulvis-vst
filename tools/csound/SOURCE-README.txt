Pulvis • Windows x64 Csound source delivery (internal candidate)

This archive covers only the reduced Csound runtime and deprecated opcode.
It does not cover the prebuilt upstream installers, Pulvis or macOS binaries.
The sources and individual licenses remain independent of Pulvis licensing.

csound.tar is an unmodified git archive of Csound 7.0.0 from
https://github.com/csound/csound/commit/c58f4de6b8056b9356f31615b395b3bfd9bd0775
The Windows build omits unused browser test links during extraction.
dirent/include/dirent.h and dirent/LICENSE are from
https://github.com/tronkko/dirent/commit/31db6474b5231c180bd4618c8c90e43af50c86d0
See CSOUND-NOTICES.txt for credits and COPYING for LGPL terms.

Build in a fresh short path without spaces using Windows x64, PowerShell 7,
tar.exe, VS 2022 Build Tools (MSVC 14.44, CMake 3.31, Windows SDK).
Save the external parser generator tools in this directory as flex.zip:
https://github.com/lexxmark/winflexbison/releases/download/v2.5.25/win_flex_bison-2.5.25.zip
The rebuild script checks the archive hashes. Run ./rebuild.ps1 from
PowerShell. To make changes, edit the extracted source after the initial
build and repeat the cmake --build command. No signing key is needed.
CMake generates the parser using Bison 3.8.2 with its skeleton exception.
No external codec libraries or vcpkg checkout are required. The in-tree
mpadec source is under InOut/libmpadec. yyjson is under third_party/yyjson.

Copy build/Release/csound64.dll as csound7_64.dll and
build/Release/deprecated.dll as opcodes/deprecated.dll under the plugin's
Contents/Resources/csound while the host is closed. Use a copy of the
bundle and rescan it. Follow the same procedure for each plugin.
windows-evidence.json records candidate hashes, not a byte-for-byte build
guarantee. Generated paths and timestamps can vary. The delivery manifest
guards official packaging only. The plugin does not enforce those hashes.
