# NEXCOMP architecture

## Native runtime

- `src/core`: CLI and SQLite-backed knowledge store.
- `src/net`: HTTP transport (WinHTTP on Windows).
- `src/research`: HTML text extraction and source ingestion.
- `include/nexcomp`: public internal interfaces.

## Initial data flow

1. The user supplies a public HTTP(S) URL to `nexcomp study`.
2. WinHTTP downloads a bounded response with finite timeouts.
3. The HTML extractor obtains the page title and readable text.
4. SQLite stores the source URL, title, timestamp and extracted body.
5. `nexcomp ask` searches indexed material through SQLite FTS5.
6. `sources` and `stats` expose the local knowledge base.

## Planned components

- `search/`: search providers, query expansion and bounded research plans.
- `ingest/`: HTML, Microsoft Learn, PDF and repository ingestion.
- `knowledge/`: deduplication, metadata, ranking and embeddings.
- `msvc/`: toolset catalog, ABI/CRT compatibility matrix, compiler/linker behavior.
- `binary/`: PE32/PE32+, COFF, archives, imports, exports and relocations.
- `agent/`: research planning, retrieval-augmented generation and citations.
- `scheduler/`: opt-in scheduled research with budgets and domain limits.

## Important distinction

NEXCOMP initially accumulates and indexes source documents. It does not silently retrain model weights. A future AI layer will synthesize answers from retrieved evidence and preserve source citations.

## Trust boundaries

Web pages are untrusted input. Never execute fetched content, shell commands, scripts or downloaded binaries. Do not bypass authentication, paywalls, CAPTCHAs, robots.txt or access controls. Keep source provenance attached to every stored document and generated claim.
