#!/bin/bash
# Verify the installed files on a disposable Actions runner. Local use does not install.
set -euo pipefail
cd "$(dirname "$0")/.."
validator=$(cat build/macos-validator.txt)
editor=$(cat build/macos-editor-test.txt)
mkdir -p build/editor-checks
plugins=/Library/Audio/Plug-Ins
for name in 'Pulvis Freeze FX' 'Pulvis Grain Osc' 'Pulvis Grain Sample'; do
    vst="$plugins/VST3/$name.vst3"
    au="$plugins/Components/$name.component"
    nested="$au/Contents/Resources/plugin.vst3"
    for bundle in "$vst" "$au" "$nested"; do
        lipo "$bundle/Contents/MacOS/$name" -verify_arch arm64 x86_64
        codesign --verify --strict --deep "$bundle"
    done
    test ! -L "$nested"
    diff -qr "$vst" "$nested"
    "$validator" "$vst"
    "$editor" "$vst" "build/editor-checks/$name"
done
for spec in 'aufx PlFz' 'aumu PlOs' 'aumu PlSm'; do
    read -r type subtype <<< "$spec"
    auval -v "$type" "$subtype" Plvs | tee "build/auval-$subtype.log"
    grep -q 'AU VALIDATION SUCCEEDED' "build/auval-$subtype.log"
    "$editor" "$type" "$subtype" "build/editor-checks/AU-$subtype"
done
