# MSVC toolset compatibility knowledge

Initial rule set based on the project's MSVC 2015–2026 research brief.

| Visual Studio | Toolset | Compiler family |
|---|---|---|
| 2015 | v140 | 14.0 |
| 2017 | v141 | 14.1 |
| 2019 | v142 | 14.2 |
| 2022 | v143 | 14.3 |
| 2026 | v145 | 14.50+ |

## Rules encoded

1. Ordinary v14.x ABI inputs are modeled as backward-compatible across this toolset family.
2. The linker must be at least as new as the newest compiler that produced the input object files.
3. /GL objects and /LTCG require matching toolset versions; they are not treated as ordinary cross-version COFF objects.
4. A C-only extern "C" DLL interface can reduce C++ ABI coupling, but does not waive architecture, CRT, or linker requirements.

This is a conservative rule checker, not a substitute for inspecting actual object metadata, compiler flags, CRT selection, architecture, and vendor requirements. Validate rules against current Microsoft documentation before treating them as authoritative.
