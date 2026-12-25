# NEXCOMP

NEXCOMP is a native C++20 research and analysis assistant focused on MSVC 2015–2026, PE32/PE32+, COFF, OBJ/LIB, DLL/EXE, CRT, ABI and compiler/linker internals. Python is not part of the product runtime.

## Current native foundation

- C++20 executable and CMake build.
- SQLite FTS5 knowledge base with source URLs and timestamps.
- Windows HTTP transport using WinHTTP.
- HTML text extraction and bounded response reads.
- Interactive console for research, questions, source listing and diagnostics.
- Evidence-grounded reasoning core: query tokenization, local retrieval, passage ranking and source-linked responses.
- Initial MSVC toolset compatibility checker (v140/v141/v142/v143/v145).

## Build (Windows / Visual Studio)

Requirements: Visual Studio 2022+ C++ workload, CMake 3.24+, vcpkg and Windows SDK.

    vcpkg install
    cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

## Console

    .\build\Release\nexcomp.exe console

Inside the console:

    help
    study https://learn.microsoft.com/en-us/cpp/build/reference/compiler-options
    ask MSVC compiler options
    sources
    stats
    compat v140 v142 v143
    exit

A line that is not a command is treated as a question. The reasoning core currently answers from the local indexed corpus only. It does not claim to be a trained language model: it retrieves evidence, ranks passages and shows source URLs. When evidence is missing, it says so instead of fabricating facts.

## One-shot commands

    .\build\Release\nexcomp.exe --help
    .\build\Release\nexcomp.exe study https://learn.microsoft.com/en-us/cpp/build/reference/compiler-options
    .\build\Release\nexcomp.exe ask "MSVC compiler options"
    .\build\Release\nexcomp.exe compat v140 v142 v143
    .\build\Release\nexcomp.exe sources
    .\build\Release\nexcomp.exe stats

Database: %USERPROFILE%\.nexcomp\knowledge.db; override with NEXCOMP_DB.

## Planned reasoning upgrades

1. Search-provider integration, robots.txt enforcement and bounded topic research.
2. Claim extraction and contradiction detection across independent sources.
3. Persistent concepts, entities, relationships and provenance graph.
4. Planning loop: formulate subquestions, gather evidence, verify and produce a cited answer.
5. Optional local or remote language model for natural-language synthesis, grounded in retrieved evidence.
6. PE32/PE32+, COFF object/archive and PE import/export/relocation analyzers.

NEXCOMP accumulates and retrieves sources; it does not silently retrain model weights. Web pages are untrusted input and are never executed. Do not bypass authentication, paywalls, CAPTCHAs, robots.txt or access controls.
