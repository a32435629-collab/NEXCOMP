from __future__ import annotations

import argparse
import sys

from . import __version__
from .assistant import answer
from .curriculum import MSVC_CURRICULUM
from .db import connect, get_stats, list_documents, save_document
from .web import fetch_page, search_web


def _study_topic(db, topic: str, pages: int) -> tuple[int, int]:
    results = search_web(topic, pages)
    saved = 0
    for index, result in enumerate(results, 1):
        url = result["url"]
        print(f"  [{index}/{len(results)}] {result['title'] or url}")
        try:
            page = fetch_page(url)
            if save_document(db, page["url"], page["title"], page["body"]):
                saved += 1
                print("    saved")
            else:
                print("    skipped (duplicate or too little text)")
        except Exception as exc:
            print(f"    skipped: {exc}")
    return len(results), saved


def cmd_study(args):
    db = connect()
    print(f"[NEXCOMP] Research topic: {args.topic}")
    try:
        seen, saved = _study_topic(db, args.topic, args.pages)
    except Exception as exc:
        print(f"Research failed: {exc}", file=sys.stderr)
        return 2
    print(f"Done. Search results: {seen}; documents added or updated: {saved}.")
    return 0


def cmd_curriculum(args):
    db = connect()
    topics = MSVC_CURRICULUM[:args.topics]
    total_seen = 0
    total_saved = 0
    print(f"[NEXCOMP] Starting MSVC curriculum: {len(topics)} topics")
    for number, topic in enumerate(topics, 1):
        print(f"\n[{number}/{len(topics)}] {topic}")
        try:
            seen, saved = _study_topic(db, topic, args.pages_per_topic)
            total_seen += seen
            total_saved += saved
        except Exception as exc:
            print(f"  topic failed: {exc}", file=sys.stderr)
    print(
        f"\nCurriculum finished. Topics: {len(topics)}; "
        f"search results: {total_seen}; documents added or updated: {total_saved}."
    )
    return 0


def cmd_ask(args):
    try:
        print(answer(connect(), args.question, args.limit))
    except Exception as exc:
        print(f"Answer generation failed: {exc}", file=sys.stderr)
        return 2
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
    parser = argparse.ArgumentParser(
        prog="nexcomp",
        description="NEXCOMP technical research assistant",
    )
    parser.add_argument("--version", action="version", version=f"NEXCOMP {__version__}")
    sub = parser.add_subparsers(dest="command", required=True)

    study = sub.add_parser("study", help="Search the web and ingest a bounded set of pages")
    study.add_argument("topic")
    study.add_argument("--pages", type=int, default=5)
    study.set_defaults(func=cmd_study)

    curriculum = sub.add_parser(
        "curriculum",
        help="Study a predefined MSVC and PE/COFF research curriculum",
    )
    curriculum.add_argument("--topics", type=int, default=5)
    curriculum.add_argument("--pages-per-topic", type=int, default=2)
    curriculum.set_defaults(func=cmd_curriculum)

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
    if hasattr(args, "pages_per_topic") and not 1 <= args.pages_per_topic <= 5:
        parser.error("--pages-per-topic must be between 1 and 5")
    if hasattr(args, "topics") and not 1 <= args.topics <= len(MSVC_CURRICULUM):
        parser.error(f"--topics must be between 1 and {len(MSVC_CURRICULUM)}")
    if hasattr(args, "limit") and not 1 <= args.limit <= 20:
        parser.error("--limit must be between 1 and 20")
    raise SystemExit(args.func(args))


if __name__ == "__main__":
    main()
