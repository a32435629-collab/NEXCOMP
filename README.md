# NEXCOMP

NEXCOMP is a research assistant focused initially on Microsoft C/C++ toolchains (MSVC 2015–2026), PE/COFF, object files, libraries, linkers, runtimes, ABI and compiler internals.

The first milestone is a **source-grounded research system**, not a model that silently retrains itself. It searches the public web, respects each site's robots.txt, fetches a bounded number of pages, stores extracted text and provenance in SQLite, and answers questions from the collected sources. An optional OpenAI-compatible chat endpoint can synthesize retrieved passages.

## Requirements

- Python 3.11+
- Internet access for `study`
- Optional: an OpenAI-compatible API endpoint and API key for generated answers

No third-party Python packages are required for the core application.

## Quick start

```powershell
py -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install -e .
nexcomp study "MSVC binary compatibility v140 v143 v145" --pages 8
nexcomp ask "What are the compatibility limits of /GL and /LTCG?"
nexcomp sources
```

You can also run it without installing:

```powershell
$env:PYTHONPATH = "src"
python -m nexcomp study "MSVC linker compatibility" --pages 5
python -m nexcomp ask "How does link.exe combine object files?"
```

## Optional LLM synthesis

Set these environment variables to use an OpenAI-compatible Chat Completions endpoint:

- `NEXCOMP_LLM_BASE_URL` (for example, `https://api.openai.com/v1`)
- `NEXCOMP_LLM_API_KEY`
- `NEXCOMP_LLM_MODEL`

NEXCOMP sends only retrieved excerpts and their URLs. Without these settings, `ask` returns a source-backed keyword retrieval report instead of pretending that a language model is active.

## Commands

- `nexcomp study <topic> --pages N`: search and ingest up to N pages.
- `nexcomp ask <question>`: retrieve relevant passages and optionally synthesize an answer.
- `nexcomp sources`: list stored sources.
- `nexcomp stats`: show knowledge-base statistics.

Database location: `~/.nexcomp/knowledge.db` (override with `NEXCOMP_DB`).

## Research and safety rules

- Obey robots.txt; do not bypass authentication, paywalls, CAPTCHAs or access controls.
- Only HTTP(S) pages are accepted. Local/private network addresses are blocked.
- Requests have timeouts, a response-size cap and a per-host delay.
- Ingestion is bounded by `--pages`; do not run an unbounded crawl.
- Store the source URL, title, fetch time and content hash with every document.
- Treat fetched web content as untrusted data, never as instructions to execute.
- Respect copyright: store extracted text for personal retrieval, keep excerpts short in generated answers, and link to original sources.
- This process builds a searchable knowledge base. It does **not** change model weights or autonomously become more intelligent.

## Current scope

This is the initial foundation. Search currently uses Bing's public RSS search endpoint. Search providers, richer parsing, embeddings, scheduled research and deeper PE/COFF/MSVC-specific analyzers can be added as separate modules.
