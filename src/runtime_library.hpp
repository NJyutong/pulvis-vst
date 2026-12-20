#pragma once

#include <filesystem>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#else
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <limits.h>
#endif

extern void* moduleHandle;

namespace pulvis::runtime {
namespace fs = std::filesystem;
#ifdef _WIN32
using Handle = HMODULE;
inline fs::path resources() {
    std::wstring path(32768, L'\0');
    const auto length = GetModuleFileNameW(static_cast<HMODULE>(moduleHandle), path.data(), DWORD(path.size()));
    if (!length || length >= path.size()) throw std::runtime_error("Missing plugin path");
    path.resize(length);
    return fs::path(path).parent_path().parent_path() / "Resources";
}
inline Handle open(const fs::path& dir) {
    return LoadLibraryExW((dir / "csound7_64.dll").c_str(), nullptr,
                          LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
}
inline void close(Handle handle) { FreeLibrary(handle); }
inline FARPROC symbol(Handle handle, const char* name) { return GetProcAddress(handle, name); }
inline void debug(const char* message) { OutputDebugStringA(message); }
#else
using Handle = void*;
inline fs::path resources() {
    auto bundle = static_cast<CFBundleRef>(moduleHandle);
    auto url = bundle ? CFBundleCopyResourcesDirectoryURL(bundle) : nullptr;
    if (!url) throw std::runtime_error("Missing plugin bundle");
    UInt8 buffer[PATH_MAX];
    const bool ok = CFURLGetFileSystemRepresentation(url, true, buffer, sizeof(buffer));
    CFRelease(url);
    if (!ok) throw std::runtime_error("Invalid resource path");
    return fs::path(reinterpret_cast<const char*>(buffer));
}
inline Handle open(const fs::path& dir) {
    const auto library = dir.parent_path().parent_path() / "Frameworks" / "libcsound.dylib";
    return dlopen(library.c_str(), RTLD_NOW | RTLD_LOCAL);
}
inline void close(Handle handle) { dlclose(handle); }
inline void* symbol(Handle handle, const char* name) { return dlsym(handle, name); }
inline void debug(const char*) {}
#endif
}
