"""Check source completeness and installer metadata with Python 3.9+."""
import hashlib
import plistlib
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

root = Path(__file__).resolve().parents[1]
def read(path):
    return (root / path).read_text(encoding="utf-8-sig")

def check(condition, message):
    if not condition:
        raise SystemExit(message)

check('PSAL-1.0' in read('LICENSE') and 'De-Claude' in read('LICENSE'), 'Check PSAL')
for lang in ['zh-CN','ru']:
    translation = read(f'docs/licensing/LICENSE.{lang}.md')
    check('De-Claude' in translation and translation.count('## ') == 12, 'Check translation')
license_digest = hashlib.sha256((root / 'licenses/Historical-GPL-3.0.txt').read_bytes()).hexdigest()
check(license_digest == "230184f60bae2feaf244f10a8bac053c8ff33a183bcc365b4d8b876d2b7f4809",
      "Historical GPL text differs from the CsModular edition")
core_digest = hashlib.sha256((root / "vendor/pulvis/GrainCore.txt").read_bytes()).hexdigest()
check(core_digest in read("SOURCES.md"), "Refresh the GrainCore digest in SOURCES.md")
guides = ["README.md", "README.zh-CN.md", "README.ru.md"]
for name in guides:
    guide = read(name)
    for token in guides + ["Pulvis-VST3-1.0-windows-x64.exe", "Pulvis-1.0-macos-universal.pkg",
                           "Pulvis-VST3-1.0-windows-x64-psal.zip", "LICENSE", "SOURCES.md", "AUv2",
                           "SHA256SUMS.txt", ".github/workflows/macos.yml"]:
        check(name == token or token in guide, f"{name} missing {token}")
    check("njyutongz@gmail.com" in guide, name + ' contact')
    check("PSAL-1.0" in guide, name + " license")
    check(guide.count("<img ") == 6 and all("assets/" + badge + ".png" in guide for badge in ("windows-x64", "macos-arm64", "macos-x64")) and "pulvis-vst/releases" in guide, name + " images")
for path in list(root.glob("*.md")) + list((root / "docs").glob("*.md")):
    doc = path.read_text(encoding="utf-8-sig")
    for a, b in re.findall(r'\]\(([^)]+)\)|(?:href|src)="([^"]+)"', doc):
        link = (a or b).split("#", 1)[0]
        if not link or link.startswith(("https://", "http://", "mailto:")):
            continue
        dest = (path.parent / link).resolve()
        check(dest.is_relative_to(root) and dest.exists(), f"{path.name} broken link {link}")
        check(dest.name in {p.name for p in dest.parent.iterdir()}, f"Filename case mismatch {link}")

xml = ET.fromstring(read("installer/macos/Distribution.xml"))
check(xml.find("./volume-check/allowed-os-versions/os-version").get("min") == "12.0", "Mac minimum")
build = read(".github/workflows/macos.yml")
check("scripts/" not in build and "actions/upload-artifact@" in build, "Actions packaging must be self-contained")
windows = read(".github/workflows/windows.yml")
check("scripts/" not in windows and "actions/upload-artifact@" in windows,
      "Windows Actions packaging must be self-contained")
for token in ("cmake --build build --config Release", "Pulvis-VST3-1.0-windows-x64.exe",
              "Pulvis-VST3-1.0-windows-x64-psal.zip", "pulvis_instrument_stress.exe --regression",
              "pulvis_instrument_stress.exe --matrix"):
    check(token in windows, f"Windows Actions workflow missing {token}")
tests = read("tests/verify-macos.sh")
targets = read("platform/macos/targets.cmake")
for source in ("src/freeze_view.cpp", "src/instrument.cpp", "src/instrument_engine.cpp", "src/fixed_read.cpp"):
    check(source in targets and source in read("CMakeLists.txt"), f"Missing shared source {source}")
check("tests/mac-editor.mm" in targets and "macos-editor-test.txt" in build and
      '"$editor" "$vst"' in tests and '"$editor" "$type" "$subtype"' in tests, "Mac editor checks missing")
check('"${public_sdk_SOURCE_DIR}/source/vst/hosting/module_mac.mm" PROPERTIES' in targets and
      'COMPILE_FLAGS "-fobjc-arc"' in targets, "Mac SDK host source must be compiled with ARC")
check("native_canvas.mm" in targets and "editor.mm" in targets, "Mac renderer missing")
mac_editor = read("platform/macos/editor.mm")
check('#include "grain_view.inc"' in read("src/instrument.cpp"), "Shared instrument editor missing")
check("NSSlider" not in mac_editor and "createMacView" not in mac_editor, "Separate Mac panel detected")
for callback in ("paint", "refresh", "down", "resetAt", "rightClick", "movePointer",
                 "releasePointer", "wheel", "commitEntry", "dropFile", "escape"):
    check("owner->" + callback + "(" in mac_editor, f"Missing AppKit event {callback}")
for guide in guides:
    check("Option" in read(guide) and "Control" in read(guide), f"Missing Mac gestures in {guide}")
package = xml.find("./pkg-ref")
check(package.text in build and package.get("id") in build, "Mac package identifier")
for locale in ("en", "zh-Hans", "ru"):
    check(read(f"installer/macos/resources/{locale}.lproj/welcome.txt").strip(), "Missing welcome file")
vst = plistlib.loads(read("platform/macos/vst3.plist").encode())
check(vst["CFBundleShortVersionString"] == vst["CFBundleVersion"] == "1.0.0", "Mac version")
check("VERSION 1.0.0 LANGUAGES" in read("CMakeLists.txt"), "CMake version")
setup = read("installer/windows/Pulvis.iss").splitlines()
check("AppVersion=1.0" in setup and "VersionInfoVersion=1.0.0.0" in setup and
      "OutputBaseFilename=Pulvis-VST3-1.0-windows-x64" in setup, "Windows version")
check(package.get("version") == "1.0" and "--version 1.0 " in build and
      "Pulvis-1.0-macos-universal.pkg" in build, "Mac installer version")
for target, name, kind, subtype in [
    ("PulvisFreezeFX", "Pulvis Freeze FX", "aufx", "PlFz"),
    ("PulvisGrainOsc", "Pulvis Grain Osc", "aumu", "PlOs"),
    ("PulvisGrainSample", "Pulvis Grain Sample", "aumu", "PlSm"),
]:
    check(f'{target} "{name}"' in targets and f"{kind} {subtype})" in targets, "Mac target " + target)
    check(f"stage_pair {target} '{name}'" in build and f"{kind} {subtype}" in tests, "Mac check " + target)
    check(f"{name}.vst3" in read("installer/windows/Pulvis.iss"), "Windows payload " + name)
    plist = read("platform/macos/au.plist.in")
    for key, value in {"type": kind, "product": name, "subtype": subtype,
                       "input1": "1" if kind == "aufx" else "0",
                       "input2": "2" if kind == "aufx" else "0"}.items():
        plist = plist.replace("@" + key + "@", value)
    au = plistlib.loads(plist.encode())
    check(au["CFBundleShortVersionString"] == au["CFBundleVersion"] == "1.0.0", "AU version")
    component, = au["AudioComponents"]
    check((component["type"], component["subtype"], component["manufacturer"]) == (kind, subtype, "Plvs"),
          "Mac AU ID " + target)
    check(component["version"] == 0x010000 and component["factoryFunction"] == "AUWrapperFactory",
          "Mac AU factory " + target)
    check([x["Outputs"] for x in au["AudioUnit SupportedNumChannels"]] == [1, 2], "Mac AU outputs")
if "--export" in sys.argv:
    for path in root.rglob("*"):
        rel = path.relative_to(root)
        if rel.parts[0] == ".git":
            continue
        check(rel.parts[0].lower() not in {"scripts", "deps", "build", "dist", "artifacts", "backups", "out", "node_modules"}, f"Local folder in export: {rel}")
        check(path.suffix.lower() not in {".exe", ".dll", ".dylib", ".pkg", ".zip", ".vst3", ".component", ".msi", ".7z", ".dmg", ".obj", ".o", ".a", ".lib", ".pdb", ".wav", ".rpp", ".log", ".pyc", ".ps1", ".bat", ".cmd", ".tar", ".gz", ".xz", ".rar", ".pem", ".key", ".p8", ".p12", ".pfx", ".pulvislicense", ".jwk", ".dpapi", ".pulvisstatus"}, f"Binary in export: {rel}")
        check(not path.is_symlink(), f"Unexpected link {path}")
        if path.is_file() and path.suffix != ".png":
            check(path.stat().st_size < 2**20, f"Unexpected large file {path}")
            check(not re.search(r"(?i)(?:[A-Z]:[\\/](?:Users[\\/]|master[\\/])|/(?:Users)/[^/]+/|BEGIN [A-Z ]*PRIVATE KEY)",
                                path.read_text(encoding="utf-8-sig")), f"Check private path or key in {path.name}")
print("PASS guides, links, license and Windows / macOS package metadata")
