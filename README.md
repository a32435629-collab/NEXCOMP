# NEXCOMP

NEXCOMP is a native C++20 research and analysis assistant focused on MSVC 2015–2026, PE32/PE32+, COFF, OBJ/LIB, DLL/EXE, CRT, ABI and compiler/linker internals. Python is not part of the product runtime.

## Current native foundation

- C++20 executable and CMake build.
- SQLite FTS5 knowledge base with source URLs and timestamps.
- Windows HTTP transport using WinHTTP.
- HTML text extraction and bounded response reads.
- CLI for URL ingestion, local retrieval, source listing and statistics.
- Initial MSVC toolset compatibility checker (v140/v141/v142/v143/v145).

## Build (Windows / Visual Studio)

Requirements: Visual Studio 2022+ C++ workload, CMake 3.24+, vcpkg and Windows SDK.

    vcpkg install
    cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

## Commands

    .\build\Release\nexcomp.exe --help
    .\build\Release\nexcomp.exe study https://learn.microsoft.com/en-us/cpp/build/reference/compiler-options
    .\build\Release\nexcomp.exe ask "MSVC compiler options"
    .\build\Release\nexcomp.exe compat v140 v142 v143
    .\build\Release\nexcomp.exe compat v140 v143 v143 --ltcg
    .\build\Release\nexcomp.exe sources
    .\build\Release\nexcomp.exe stats

Database: %USERPROFILE%\.nexcomp\knowledge.db; override with NEXCOMP_DB.

## Planned work

1. Native C++ core and local source knowledge (current).
2. Search-provider integration, robots.txt enforcement and bounded topic research.
3. Verified MSVC 2015–2026 knowledge corpus with citations.
4. PE32/PE32+, COFF object/archive and PE import/export/relocation analyzers.
5. Optional LLM synthesis grounded in retrieved evidence.
6. Incremental research, deduplication, scheduling and knowledge maintenance.

NEXCOMP accumulates and retrieves sources; it does not silently retrain model weights. Web pages are untrusted input and are never executed. Do not bypass authentication, paywalls, CAPTCHAs, robots.txt or access controls.
