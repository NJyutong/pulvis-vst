# Reduced Windows runtime

Windows PSAL candidate bundles require a matched runtime and source delivery. Use a separate build directory for each runtime. The historical Windows and macOS binaries cannot use this source package.

Extract the matching Csound-source.zip into an empty short path without spaces. Follow SOURCE-README.txt there. Run rebuild.ps1 with the verified external parser tools. From the extracted directory, run the repository's `node path/to/tools/csound/prepare.mjs` to stage the resulting SDK. Keep the original ZIP available separately for comparison. No network access is needed during compilation after provisioning the tools.

From the Pulvis root, configure a clean build with the absolute SDK path.

```powershell
cmake -S . -B build-reduced -G "Visual Studio 17 2022" -A x64 -DPULVIS_REBUILT_CSOUND=ON "-DCSOUND_ROOT=<absolute path to sdk>"
cmake --build build-reduced --config Release --target PulvisFreezeFX PulvisGrainOsc PulvisGrainSample validator --parallel 1
```

The resource targets check both DLLs, the notice and the source ZIP against delivery.json. That manifest checks consistency only. Before distribution compare the actual source tree and build inputs, inspect DLL imports, run the validator and host tests, and verify all four files in each installed bundle. Runtime replacement is unrestricted by these checks. Close the host, copy the bundle, and replace the files under Contents/Resources/csound using SOURCE-README.txt.

The macOS audit workflow invokes the rebuild script on a disposable Mac. Use a clean extraction of the source archive with CMake, Xcode, Flex and Bison. The Windows notices and evidence do not certify a Mac build. Validate both slices, link map, component notices, matching source delivery, install names, signing, replacement and installed VST3/AU pairs before enabling distribution.
