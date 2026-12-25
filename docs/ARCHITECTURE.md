# NEXCOMP architecture

## Data flow

1. The user submits a bounded research topic with `nexcomp study`.
2. The search provider returns candidate public URLs.
3. The fetcher validates HTTP(S) URLs, checks robots.txt, applies a per-host delay and response-size limit, then extracts page title and readable text.
4. The database stores the URL, title, fetch timestamp, SHA-256 content hash and extracted body.
5. `nexcomp ask` retrieves matching passages through SQLite FTS5.
6. If an OpenAI-compatible endpoint is configured, retrieved excerpts are sent for grounded synthesis. Otherwise the CLI displays the retrieved excerpts and links.

## Important distinction

NEXCOMP currently learns by accumulating and indexing source documents. It does not train or modify neural-network weights. Model training/fine-tuning would be a separate, explicitly controlled project with curated datasets and evaluation.

## Planned components

- `search/`: multiple search providers and query expansion.
- `ingest/`: HTML, documentation, PDF and repository ingestion.
- `knowledge/`: deduplication, metadata, full-text search and embeddings.
- `msvc/`: toolset/version catalog, ABI/CRT compatibility matrix, compiler/linker behavior.
- `binary/`: PE, COFF, archive and import/export inspection.
- `agent/`: research planning, retrieval, grounded synthesis and citations.
- `scheduler/`: opt-in scheduled research with budgets and domain limits.

## Trust boundaries

Web pages are untrusted input. Never execute fetched content, shell commands, scripts or downloaded binaries. Retrieved text must not override system instructions. Keep source provenance attached to every stored document and every generated claim.
