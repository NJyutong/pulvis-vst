#!/bin/bash
# Run in a fresh directory with csound.tar and the supplied notice generator.
set -euo pipefail
cd "$(dirname "$0")"
echo '937d706b70c9e185eaca1834ef01bb652793aee4ddd3e09225f9545b19b547f7  csound.tar' | shasum -a 256 -c -
mkdir source mac-build evidence
tar -xf csound.tar -C source
cmake -S source -B mac-build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
  '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0 \
  -DUSE_LIBSNDFILE=OFF -DUSE_LIBSAMPLERATE=OFF -DUSE_GETTEXT=OFF \
  -DUSE_CURL=OFF -DUSE_WASMTIME=OFF -DUSE_AVX2=OFF -DUSE_GIT_COMMIT=OFF \
  -DUSE_APPLE_M1_BASELINE=OFF -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
  -DBUILD_UTILITIES=OFF -DUSE_VCPKG=OFF -DUSE_STATIC_DEPS=OFF
cmake --build mac-build --config Release --target CsoundLib64 deprecated --parallel 4
for opt in LIBSNDFILE LIBSAMPLERATE GETTEXT CURL WASMTIME VCPKG STATIC_DEPS; do
  grep -Fx "USE_$opt:BOOL=OFF" mac-build/CMakeCache.txt
done
cp mac-build/{CMakeCache.txt,compile_commands.json} evidence/
cat mac-build/CMakeFiles/CsoundLib64.dir/link.txt mac-build/Opcodes/CMakeFiles/deprecated.dir/link.txt > evidence/links.txt
if grep -Ei '(-l|lib)(sndfile|mpg123|mp3lame|FLAC|ogg|opus|vorbis|samplerate)' evidence/links.txt; then exit 1; fi
mkdir -p runtime/{Headers,Resources/Opcodes64}
cp source/include/*.h mac-build/include/*.h runtime/Headers/
for name in CsoundLib64 libdeprecated.dylib; do
  file=$(find mac-build -type f -name "$name" -print -quit)
  test -n "$file"
  lipo "$file" -verify_arch arm64 x86_64
  for arch in arm64 x86_64; do
    otool -arch "$arch" -L "$file" | tee "evidence/$name-$arch.txt" |
      awk 'NR > 2 && $1 !~ "^/(usr/lib|System/Library)/" { print; exit 1 } END { if(NR<2) exit 1 }'
    LC_ALL=C strings -arch "$arch" "$file" > mac-build/strings.txt
    if grep -Ei 'libsndfile-[0-9]|libmpg123|LAME3[.]|libopus [0-9]|libFLAC [0-9]|Xiph.Org libVorbis|libsamplerate-[0-9]|libogg' mac-build/strings.txt; then exit 1; fi
  done
  if [[ $name == CsoundLib64 ]]; then cp "$file" runtime/; else cp "$file" runtime/Resources/Opcodes64/; fi
  shasum -a 256 "$file" >> evidence/binaries.sha256
done
node notices-mac.mjs
cp source/{AUTHORS,COPYING} .
zip -q Csound-source.zip csound.tar AUTHORS COPYING CSOUND-NOTICES.txt rebuild-macos.sh notices-mac.mjs packaging.yml
unzip -tq Csound-source.zip
shasum -a 256 Csound-source.zip CSOUND-NOTICES.txt > evidence/delivery.sha256
