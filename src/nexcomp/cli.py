from __future__ import annotations

import argparse
import sys

from . import __version__
from .assistant import answer
from .db import connect, get_stats, list_documents, save_document
from .web import fetch_page, search_web


def cmd_study(args):
    db = connect()
    print(f"[NEXCOMP] Searching the web: {args.topic}")
    try:
        results = search_web(args.topic, args.pages)
    except Exception as exc:
        print(f"Search failed: {exc}", file=sys.stderr)
        return 2

    saved = 0
    for index, result in enumerate(results, 1):
        url = result["url"]
        print(f"[{index}/{len(results)}] {result['title'] or url}")
        try:
            page = fetch_page(url)
            if save_document(db, page["url"], page["title"], page["body"]):
                saved += 1
                print("  saved")
            else:
                print("  skipped (duplicate or too little text)")
        except Exception as exc:
            print(f"  skipped: {exc}")
    print(f"Done. {saved} page(s) added or updated.")
    return 0


def cmd_ask(args):
    print(answer(connect(), args.question, args.limit))
    return 0


def cmd_sources(_args):
    rows = list_documents(connect())
    if not rows:
        print("Knowledge base is empty.")
        return 0
    for row in rows:
        print(f"#{row['id']}  {row['title']}\n    {row['url']}\n    {row['fetched_at']}")
    return 0


def cmd_stats(_args):
    count, size = get_stats(connect())
    print(f"NEXCOMP {__version__}")
    print(f"Documents: {count}")
    print(f"Stored text: {size:,} bytes")
    return 0


def build_parser():
    parser = argparse.ArgumentParser(prog="nexcomp", description="NEXCOMP technical web research assistant")
    parser.add_argument("--version", action="version", version=f"NEXCOMP {__version__}")
    sub = parser.add_subparsers(dest="command", required=True)

    study = sub.add_parser("study", help="Search the web and ingest a bounded set of pages")
    study.add_argument("topic")
    study.add_argument("--pages", type=int, default=5)
    study.set_defaults(func=cmd_study)

    ask = sub.add_parser("ask", help="Ask a question using the local research database")
    ask.add_argument("question")
    ask.add_argument("--limit", type=int, default=6)
    ask.set_defaults(func=cmd_ask)

    sources = sub.add_parser("sources", help="List stored source documents")
    sources.set_defaults(func=cmd_sources)

    stats = sub.add_parser("stats", help="Show knowledge-base statistics")
    stats.set_defaults(func=cmd_stats)
    return parser


def main():
    parser = build_parser()
    args = parser.parse_args()
    if hasattr(args, "pages") and not 1 <= args.pages <= 20:
        parser.error("--pages must be between 1 and 20")
    if hasattr(args, "limit") and not 1 <= args.limit <= 20:
        parser.error("--limit must be between 1 and 20")
    raise SystemExit(args.func(args))


if __name__ == "__main__":
    main()
