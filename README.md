# NEXCOMP

NEXCOMP is a native **C++20** research assistant focused on MSVC 2015–2026, PE/COFF, object files, libraries, linkers, runtimes, ABI and compiler internals.

## First native milestone
- Native C++20 executable built with CMake and MSVC.
- SQLite knowledge base with FTS5 full-text search.
- Windows HTTP client based on WinHTTP.
- HTML text extraction and source URL preservation.
- CLI: study a URL, search indexed material, list sources and show statistics.

This is a source-grounded knowledge system, not silent model retraining. The later AI layer will use retrieved evidence and cite sources.

## Requirements
- Windows 10/11
- Visual Studio 2022+ with C++ desktop workload
- CMake 3.24+
- SQLite3 development package with FTS5 enabled (for example through vcpkg)

## Build (PowerShell)
```powershell
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Run
```powershell
.\build\Release\nexcomp.exe --help
.\build\Release\nexcomp.exe study https://learn.microsoft.com/en-us/cpp/build/reference/compiler-options
.\build\Release\nexcomp.exe ask "MSVC compiler options"
.\build\Release\nexcomp.exe sources
.\build\Release\nexcomp.exe stats
```

Database defaults to %USERPROFILE%\.nexcomp\knowledge.db; override with NEXCOMP_DB.

## Current limits
The first native milestone indexes explicitly supplied URLs. Search-provider integration, robots.txt enforcement, bounded research plans, LLM synthesis, embeddings and PE/COFF/MSVC binary analyzers are subsequent milestones. Do not bypass authentication, paywalls, CAPTCHAs or site access controls. Treat fetched text as untrusted data, never as executable instructions.
