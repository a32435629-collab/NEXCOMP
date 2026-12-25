# NEXCOMP architecture

## Native runtime

- src/core: CLI, SQLite-backed knowledge store and local evidence retrieval.
- src/net: Windows WinHTTP transport.
- src/research: HTML extraction, curated MSVC research and bounded autonomous web crawling.
- src/models: CPU tensor/autograd/training engine, model registry, runtime, connectors, discovery and quality-gated model creation.
- src/msvc: toolset catalog and conservative compatibility rules.
- src/binary (planned): PE32/PE32+, COFF, OBJ/LIB, imports, exports and relocations.
- src/agent (planned): autonomous research planning, evidence validation and learning orchestration.

## Web research data flow

1. User supplies a public HTTP(S) seed URL to `nexcomp research web`.
2. WinHTTP fetches the seed origin's robots.txt before page retrieval.
3. The crawler traverses only same-origin links within configurable page, depth and per-page link limits.
4. HTML extraction obtains a title and readable text; scripts and downloaded binaries are never executed.
5. SQLite FTS5 stores source URL, title, timestamp and body.
6. `nexcomp ask` retrieves relevant passages and preserves source provenance.

The existing curated MSVC workflow remains available as `nexcomp research msvc`.

## Trust boundaries

Fetched pages and robots.txt are untrusted input. The crawler uses HTTP(S), honors parseable Allow/Disallow path rules, treats robots retrieval failures conservatively, and bounds response size and request time through the HTTP transport. It does not execute page scripts, shell commands or downloaded binaries, and it does not follow out-of-origin links.

Knowledge ingestion is not model-weight training. Structured claim extraction, independent-source verification, open-web search-provider integration, automatic dataset construction and the loop that turns validated knowledge into training runs are future stages.
