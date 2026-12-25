from __future__ import annotations

import hashlib
import os
import sqlite3
from datetime import datetime, timezone
from pathlib import Path


def database_path() -> Path:
    configured = os.environ.get("NEXCOMP_DB")
    if configured:
        path = Path(configured).expanduser()
    else:
        path = Path.home() / ".nexcomp" / "knowledge.db"
    path.parent.mkdir(parents=True, exist_ok=True)
    return path


def connect() -> sqlite3.Connection:
    db = sqlite3.connect(database_path())
    db.row_factory = sqlite3.Row
    db.execute("""
        CREATE TABLE IF NOT EXISTS documents (
            id INTEGER PRIMARY KEY,
            url TEXT NOT NULL UNIQUE,
            title TEXT NOT NULL,
            body TEXT NOT NULL,
            content_hash TEXT NOT NULL,
            fetched_at TEXT NOT NULL,
            status TEXT NOT NULL DEFAULT 'stored'
        )
    """)
    db.execute("""
        CREATE VIRTUAL TABLE IF NOT EXISTS documents_fts
        USING fts5(title, body, content='documents', content_rowid='id')
    """)
    db.execute("""
        CREATE TRIGGER IF NOT EXISTS documents_ai AFTER INSERT ON documents BEGIN
            INSERT INTO documents_fts(rowid, title, body)
            VALUES (new.id, new.title, new.body);
        END
    """)
    db.execute("""
        CREATE TRIGGER IF NOT EXISTS documents_ad AFTER DELETE ON documents BEGIN
            INSERT INTO documents_fts(documents_fts, rowid, title, body)
            VALUES ('delete', old.id, old.title, old.body);
        END
    """)
    db.execute("""
        CREATE TABLE IF NOT EXISTS research_runs (
            id INTEGER PRIMARY KEY,
            topic TEXT NOT NULL,
            started_at TEXT NOT NULL,
            pages_seen INTEGER NOT NULL DEFAULT 0,
            pages_saved INTEGER NOT NULL DEFAULT 0
        )
    """)
    db.commit()
    return db


def save_document(db: sqlite3.Connection, url: str, title: str, body: str) -> bool:
    clean_body = body.strip()
    if len(clean_body) < 200:
        return False
    digest = hashlib.sha256(clean_body.encode("utf-8", "replace")).hexdigest()
    now = datetime.now(timezone.utc).isoformat()
    cur = db.execute(
        """INSERT INTO documents(url,title,body,content_hash,fetched_at)
           VALUES(?,?,?,?,?)
           ON CONFLICT(url) DO UPDATE SET
             title=excluded.title, body=excluded.body,
             content_hash=excluded.content_hash, fetched_at=excluded.fetched_at
           WHERE documents.content_hash != excluded.content_hash""",
        (url, title[:500] or url, clean_body, digest, now),
    )
    db.commit()
    return cur.rowcount > 0


def search_documents(db: sqlite3.Connection, query: str, limit: int = 6):
    terms = [part for part in query.replace('"', " ").split() if len(part) > 1]
    if not terms:
        return []
    match = " OR ".join('"' + term.replace('"', "") + '"' for term in terms[:12])
    try:
        return db.execute(
            """SELECT d.id,d.url,d.title,d.body,d.fetched_at,
                      snippet(documents_fts,1,'[',']',' … ',28) AS excerpt,
                      bm25(documents_fts) AS score
               FROM documents_fts
               JOIN documents d ON d.id=documents_fts.rowid
               WHERE documents_fts MATCH ?
               ORDER BY score LIMIT ?""",
            (match, limit),
        ).fetchall()
    except sqlite3.OperationalError:
        return []


def list_documents(db: sqlite3.Connection, limit: int = 30):
    return db.execute(
        "SELECT id,url,title,fetched_at FROM documents ORDER BY fetched_at DESC LIMIT ?",
        (limit,),
    ).fetchall()


def get_stats(db: sqlite3.Connection) -> tuple[int, int]:
    count = db.execute("SELECT COUNT(*) FROM documents").fetchone()[0]
    size = db.execute("SELECT COALESCE(SUM(length(body)),0) FROM documents").fetchone()[0]
    return count, size
