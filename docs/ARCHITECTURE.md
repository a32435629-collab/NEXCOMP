# NEXCOMP architecture

## Native runtime

- src/core: CLI and SQLite-backed knowledge store.
- src/net: Windows WinHTTP transport.
- src/research: HTML extraction and source ingestion.
- src/msvc: toolset catalog and conservative compatibility rules.
- src/binary (planned): PE32/PE32+, COFF, OBJ/LIB, imports, exports and relocations.
- src/agent (planned): research planning and evidence-grounded answer synthesis.
- src/llm (planned): optional model-provider adapters.

## Current data flow

1. User supplies a public HTTP(S) URL to nexcomp study.
2. WinHTTP downloads a bounded response with finite timeouts.
3. HTML extraction obtains a title and readable text.
4. SQLite FTS5 stores the URL, title, timestamp and body.
5. nexcomp ask retrieves matching documents and displays their provenance.
6. nexcomp compat evaluates explicit MSVC toolset rules.

## Trust boundaries

Fetched pages are untrusted data. Never execute fetched content, scripts, shell commands or downloaded binaries. Add robots.txt checks before automated crawling. Keep source provenance attached to every stored document and generated claim. Knowledge ingestion is not model-weight training. The current web research stage indexes documents only; structured claim extraction, independent-source verification, search-provider integration, and automatic dataset construction remain future stages.
