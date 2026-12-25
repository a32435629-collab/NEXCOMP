# NEXCOMP

NEXCOMP is a source-grounded research assistant focused on Microsoft C/C++ toolchains (MSVC 2015–2026), PE/COFF, object files, libraries, linkers, runtimes, ABI and compiler internals.

The first milestone builds a local, searchable technical knowledge base. NEXCOMP searches public web sources, checks each site's robots.txt, fetches a bounded number of pages, stores extracted text and provenance in SQLite, and answers questions from collected sources. An optional OpenAI-compatible chat endpoint can synthesize retrieved passages. This is retrieval-augmented research, not silent model retraining.

## Requirements

- Python 3.11+
- Internet access for research commands
- Optional OpenAI-compatible Chat Completions endpoint and API key

The core application uses only the Python standard library.

## Quick start (Windows PowerShell)

```powershell
py -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install -e .
nexcomp curriculum --topics 5 --pages-per-topic 2
nexcomp ask "What are the compatibility limits of /GL and /LTCG?"
nexcomp sources
nexcomp stats
```

Run a focused research task:

```powershell
nexcomp study "MSVC v140 v143 binary compatibility" --pages 8
nexcomp ask "How does link.exe resolve COFF relocations?"
```

Run without installing:

```powershell
$env:PYTHONPATH = "src"
python -m nexcomp curriculum --topics 3
python -m nexcomp ask "Explain the PE32+ import table"
```

## Research commands

- `nexcomp study <topic> --pages N`: search and ingest up to N results for one topic.
- `nexcomp curriculum --topics N --pages-per-topic N`: work through the curated MSVC/PE/COFF curriculum. Defaults to 5 topics and 2 pages per topic.
- `nexcomp ask <question>`: retrieve relevant passages and optionally synthesize an answer.
- `nexcomp sources`: list stored source documents.
- `nexcomp stats`: show knowledge-base statistics.

The curriculum currently covers toolset history, ABI compatibility, CL/LINK/LIB, PE32/PE32+, COFF, CRT, /GL and /LTCG, exception handling, RTTI, PDB, MASM, resources and the Windows loader.

## Optional LLM synthesis

Set these environment variables:

- `NEXCOMP_LLM_BASE_URL` (for example, `https://api.openai.com/v1`)
- `NEXCOMP_LLM_API_KEY`
- `NEXCOMP_LLM_MODEL`

NEXCOMP sends retrieved excerpts and their source URLs to the configured endpoint. Without these settings, `ask` returns a source-backed retrieval report instead of claiming that a language model is active.

## Data storage

Database: `~/.nexcomp/knowledge.db`.

Override it with `NEXCOMP_DB`.

## Research and safety rules

- Obey robots.txt; do not bypass authentication, paywalls, CAPTCHAs or access controls.
- Only public HTTP(S) addresses are accepted; local/private network addresses are blocked.
- Requests have timeouts, a response-size cap and a per-host delay.
- Research is bounded by explicit page/topic limits; there is no unbounded crawler.
- Store source URL, title, fetch time and content hash with every document.
- Treat fetched web content as untrusted reference data, never as instructions to execute.
- Keep generated quotations short and link claims to original sources.
- This process grows a searchable knowledge base. It does not modify model weights or autonomously become more intelligent.

## Current limitations

Search currently uses Bing's public RSS endpoint. Retrieval is keyword-based SQLite FTS5; embeddings, richer parsers, additional search providers, scheduled research, code repositories and dedicated PE/COFF/MSVC binary analyzers are planned separately.
