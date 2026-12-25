#include "nexcomp/core/persistent_memory.hpp"

#include <sqlite3.h>

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace nexcomp {
namespace {

void check(int rc, sqlite3* db, const char* operation) {
    if (rc != SQLITE_OK && rc != SQLITE_DONE && rc != SQLITE_ROW)
        throw std::runtime_error(std::string(operation) + ": " + sqlite3_errmsg(db));
}

std::string column_text(sqlite3_stmt* stmt, int index) {
    const auto* value = sqlite3_column_text(stmt, index);
    return value ? reinterpret_cast<const char*>(value) : "";
}

std::string utc_now() {
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &time);
#else
    gmtime_r(&time, &tm);
#endif
    std::ostringstream out;
    out << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
    return out.str();
}

void bind_text(sqlite3_stmt* stmt, int index, const std::string& value) {
    sqlite3_bind_text(stmt, index, value.c_str(), static_cast<int>(value.size()), SQLITE_TRANSIENT);
}

MemoryEntry read_entry(sqlite3_stmt* stmt) {
    return {
        sqlite3_column_int64(stmt, 0),
        column_text(stmt, 1),
        column_text(stmt, 2),
        column_text(stmt, 3),
        sqlite3_column_double(stmt, 4),
        column_text(stmt, 5),
        column_text(stmt, 6),
        static_cast<std::size_t>(sqlite3_column_int64(stmt, 7))
    };
}

constexpr const char* select_columns =
    "m.id,m.kind,m.key,m.content,m.confidence,m.source,m.updated_at,m.version";

} // namespace

PersistentMemory::PersistentMemory(const std::string& path) {
    const auto parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent);

    if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
        const std::string message = db_ ? sqlite3_errmsg(db_) : "Cannot open persistent memory";
        if (db_) sqlite3_close(db_);
        db_ = nullptr;
        throw std::runtime_error(message);
    }
    sqlite3_busy_timeout(db_, 5000);

    const char* schema =
        "PRAGMA foreign_keys=ON;"
        "PRAGMA journal_mode=WAL;"
        "CREATE TABLE IF NOT EXISTS memories("
        "id INTEGER PRIMARY KEY,kind TEXT NOT NULL,key TEXT NOT NULL,content TEXT NOT NULL,"
        "confidence REAL NOT NULL CHECK(confidence>=0.0 AND confidence<=1.0),"
        "source TEXT NOT NULL DEFAULT '',version INTEGER NOT NULL,created_at TEXT NOT NULL,"
        "updated_at TEXT NOT NULL,UNIQUE(kind,key));"
        "CREATE TABLE IF NOT EXISTS memory_versions("
        "memory_id INTEGER NOT NULL,version INTEGER NOT NULL,content TEXT NOT NULL,"
        "confidence REAL NOT NULL,source TEXT NOT NULL,created_at TEXT NOT NULL,"
        "PRIMARY KEY(memory_id,version),"
        "FOREIGN KEY(memory_id) REFERENCES memories(id) ON DELETE CASCADE);"
        "CREATE VIRTUAL TABLE IF NOT EXISTS memory_fts USING fts5(kind,key,content);"
        "CREATE TRIGGER IF NOT EXISTS memories_ai AFTER INSERT ON memories BEGIN "
        "INSERT INTO memory_fts(rowid,kind,key,content) VALUES(new.id,new.kind,new.key,new.content); END;"
        "CREATE TRIGGER IF NOT EXISTS memories_au AFTER UPDATE ON memories BEGIN "
        "DELETE FROM memory_fts WHERE rowid=old.id;"
        "INSERT INTO memory_fts(rowid,kind,key,content) VALUES(new.id,new.kind,new.key,new.content); END;"
        "CREATE TABLE IF NOT EXISTS memory_links("
        "from_id INTEGER NOT NULL,to_id INTEGER NOT NULL,relation TEXT NOT NULL,created_at TEXT NOT NULL,"
        "PRIMARY KEY(from_id,to_id,relation),"
        "FOREIGN KEY(from_id) REFERENCES memories(id) ON DELETE CASCADE,"
        "FOREIGN KEY(to_id) REFERENCES memories(id) ON DELETE CASCADE);";
    char* error = nullptr;
    const int rc = sqlite3_exec(db_, schema, nullptr, nullptr, &error);
    if (rc != SQLITE_OK) {
        const std::string message = error ? error : "Persistent memory schema creation failed";
        sqlite3_free(error);
        sqlite3_close(db_);
        db_ = nullptr;
        throw std::runtime_error(message);
    }
}

PersistentMemory::~PersistentMemory() {
    if (db_) sqlite3_close(db_);
}

bool PersistentMemory::remember(const std::string& kind, const std::string& key,
                                const std::string& content, double confidence,
                                const std::string& source) {
    if (kind.empty() || key.empty() || content.empty())
        throw std::invalid_argument("Memory kind, key and content must not be empty");
    if (kind.size() > 80 || key.size() > 512 || content.size() > 1024 * 1024 ||
        source.size() > 4096)
        throw std::invalid_argument("Memory field exceeds its size limit");
    if (!std::isfinite(confidence) || confidence < 0.0 || confidence > 1.0)
        throw std::invalid_argument("Memory confidence must be between 0 and 1");

    check(sqlite3_exec(db_, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr), db_, "begin memory transaction");
    try {
        sqlite3_stmt* stmt = nullptr;
        check(sqlite3_prepare_v2(db_,
            "SELECT id,content,confidence,source,version FROM memories WHERE kind=? AND key=?",
            -1, &stmt, nullptr), db_, "prepare memory lookup");
        bind_text(stmt, 1, kind);
        bind_text(stmt, 2, key);
        const int rc = sqlite3_step(stmt);
        long long id = 0;
        std::size_t version = 1;
        std::string previous;
        double previous_confidence = 0.0;
        std::string previous_source;
        if (rc == SQLITE_ROW) {
            id = sqlite3_column_int64(stmt, 0);
            previous = column_text(stmt, 1);
            previous_confidence = sqlite3_column_double(stmt, 2);
            previous_source = column_text(stmt, 3);
            version = static_cast<std::size_t>(sqlite3_column_int64(stmt, 4)) + 1;
        } else if (rc != SQLITE_DONE) {
            sqlite3_finalize(stmt);
            check(rc, db_, "lookup memory");
        }
        sqlite3_finalize(stmt);

        if (id != 0 && previous == content && previous_confidence == confidence && previous_source == source) {
            check(sqlite3_exec(db_, "COMMIT", nullptr, nullptr, nullptr), db_, "commit unchanged memory");
            return false;
        }

        const auto timestamp = utc_now();
        if (id == 0) {
            check(sqlite3_prepare_v2(db_,
                "INSERT INTO memories(kind,key,content,confidence,source,version,created_at,updated_at)"
                " VALUES(?,?,?,?,?,1,?,?)", -1, &stmt, nullptr), db_, "prepare memory insert");
            bind_text(stmt, 1, kind);
            bind_text(stmt, 2, key);
            bind_text(stmt, 3, content);
            sqlite3_bind_double(stmt, 4, confidence);
            bind_text(stmt, 5, source);
            bind_text(stmt, 6, timestamp);
            bind_text(stmt, 7, timestamp);
            check(sqlite3_step(stmt), db_, "insert memory");
            sqlite3_finalize(stmt);
            id = sqlite3_last_insert_rowid(db_);
        } else {
            check(sqlite3_prepare_v2(db_,
                "UPDATE memories SET content=?,confidence=?,source=?,version=?,updated_at=? WHERE id=?",
                -1, &stmt, nullptr), db_, "prepare memory update");
            bind_text(stmt, 1, content);
            sqlite3_bind_double(stmt, 2, confidence);
            bind_text(stmt, 3, source);
            sqlite3_bind_int64(stmt, 4, static_cast<sqlite3_int64>(version));
            bind_text(stmt, 5, timestamp);
            sqlite3_bind_int64(stmt, 6, id);
            check(sqlite3_step(stmt), db_, "update memory");
            sqlite3_finalize(stmt);
        }

        check(sqlite3_prepare_v2(db_,
            "INSERT INTO memory_versions(memory_id,version,content,confidence,source,created_at)"
            " VALUES(?,?,?,?,?,?)", -1, &stmt, nullptr), db_, "prepare memory revision");
        sqlite3_bind_int64(stmt, 1, id);
        sqlite3_bind_int64(stmt, 2, static_cast<sqlite3_int64>(version));
        bind_text(stmt, 3, content);
        sqlite3_bind_double(stmt, 4, confidence);
        bind_text(stmt, 5, source);
        bind_text(stmt, 6, timestamp);
        check(sqlite3_step(stmt), db_, "insert memory revision");
        sqlite3_finalize(stmt);

        check(sqlite3_exec(db_, "COMMIT", nullptr, nullptr, nullptr), db_, "commit memory");
        return true;
    } catch (...) {
        sqlite3_exec(db_, "ROLLBACK", nullptr, nullptr, nullptr);
        throw;
    }
}

std::vector<MemoryEntry> PersistentMemory::recall(const std::string& query, std::size_t limit) const {
    std::vector<MemoryEntry> result;
    if (query.empty() || limit == 0) return result;
    limit = std::min<std::size_t>(limit, 500);
    sqlite3_stmt* stmt = nullptr;
    const std::string sql = std::string("SELECT ") + select_columns +
        " FROM memory_fts JOIN memories m ON m.id=memory_fts.rowid"
        " WHERE memory_fts MATCH ? ORDER BY bm25(memory_fts) LIMIT ?";
    // Build a safe AND query from literal terms. Quoting each term prevents
    // FTS5 operators and punctuation (for example C++20) from being parsed
    // as query syntax while preserving the existing all-terms search behavior.
    std::string literal_query;
    std::istringstream terms(query);
    std::string term;
    while (terms >> term) {
        const bool has_token_character = std::any_of(term.begin(), term.end(),
            [](unsigned char ch) { return std::isalnum(ch) != 0 || ch >= 0x80; });
        if (!has_token_character) continue;
        if (!literal_query.empty()) literal_query += " AND ";
        literal_query.push_back('"');
        for (const char ch : term) {
            if (ch == '"') literal_query.push_back('"');
            literal_query.push_back(ch);
        }
        literal_query.push_back('"');
    }
    if (literal_query.empty()) return result;
    check(sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr), db_, "prepare memory recall");
    bind_text(stmt, 1, literal_query);
    sqlite3_bind_int(stmt, 2, static_cast<int>(limit));
    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) result.push_back(read_entry(stmt));
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) check(rc, db_, "recall memory");
    return result;
}

std::vector<MemoryEntry> PersistentMemory::list(std::size_t limit) const {
    std::vector<MemoryEntry> result;
    limit = std::min<std::size_t>(limit, 1000);
    sqlite3_stmt* stmt = nullptr;
    const std::string sql = std::string("SELECT ") + select_columns +
        " FROM memories m ORDER BY m.updated_at DESC,m.id DESC LIMIT ?";
    check(sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr), db_, "prepare memory list");
    sqlite3_bind_int(stmt, 1, static_cast<int>(limit));
    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) result.push_back(read_entry(stmt));
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) check(rc, db_, "list memory");
    return result;
}

std::optional<MemoryEntry> PersistentMemory::find_by_key(const std::string& key) const {
    if (key.empty()) return std::nullopt;
    sqlite3_stmt* stmt = nullptr;
    const std::string sql = std::string("SELECT ") + select_columns +
        " FROM memories m WHERE m.key=? ORDER BY m.id LIMIT 2";
    check(sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr), db_, "prepare memory key lookup");
    bind_text(stmt, 1, key);
    const int rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) { sqlite3_finalize(stmt); return std::nullopt; }
    if (rc != SQLITE_ROW) { sqlite3_finalize(stmt); check(rc, db_, "find memory by key"); }
    auto entry = read_entry(stmt);
    const int next = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (next == SQLITE_ROW) return std::nullopt; // Keys are not globally unique across kinds.
    if (next != SQLITE_DONE) check(next, db_, "finish memory key lookup");
    return entry;
}

bool PersistentMemory::relate(const std::string& from_key, const std::string& relation,
                              const std::string& to_key) {
    if (from_key.empty() || relation.empty() || to_key.empty())
        throw std::invalid_argument("Memory relation fields must not be empty");
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db_,
        "INSERT OR IGNORE INTO memory_links(from_id,to_id,relation,created_at)"
        " SELECT (SELECT id FROM memories WHERE key=?), (SELECT id FROM memories WHERE key=?), ?, ?"
        " WHERE (SELECT COUNT(*) FROM memories WHERE key=?)=1"
        " AND (SELECT COUNT(*) FROM memories WHERE key=?)=1",
        -1, &stmt, nullptr), db_, "prepare memory relation");
    bind_text(stmt, 1, from_key);
    bind_text(stmt, 2, to_key);
    bind_text(stmt, 3, relation);
    bind_text(stmt, 4, utc_now());
    bind_text(stmt, 5, from_key);
    bind_text(stmt, 6, to_key);
    check(sqlite3_step(stmt), db_, "insert memory relation");
    const bool inserted = sqlite3_changes(db_) > 0;
    sqlite3_finalize(stmt);
    return inserted;
}

std::vector<MemoryLink> PersistentMemory::related(const std::string& key) const {
    std::vector<MemoryLink> result;
    sqlite3_stmt* stmt = nullptr;
    const char* sql =
        "SELECT a.key,l.relation,b.key FROM memory_links l"
        " JOIN memories a ON a.id=l.from_id JOIN memories b ON b.id=l.to_id"
        " WHERE a.key=? OR b.key=? ORDER BY l.created_at";
    check(sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr), db_, "prepare related memories");
    bind_text(stmt, 1, key);
    bind_text(stmt, 2, key);
    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
        result.push_back({column_text(stmt, 0), column_text(stmt, 1), column_text(stmt, 2)});
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) check(rc, db_, "read related memories");
    return result;
}

std::vector<MemoryLink> PersistentMemory::all_links(std::size_t limit) const {
    std::vector<MemoryLink> result;
    limit = std::min<std::size_t>(limit, 20000);
    if (limit == 0) return result;
    sqlite3_stmt* stmt = nullptr;
    const char* sql =
        "SELECT a.key,l.relation,b.key FROM memory_links l"
        " JOIN memories a ON a.id=l.from_id JOIN memories b ON b.id=l.to_id"
        " ORDER BY l.created_at,l.from_id,l.to_id LIMIT ?";
    check(sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr), db_, "prepare all memory links");
    sqlite3_bind_int(stmt, 1, static_cast<int>(limit));
    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
        result.push_back({column_text(stmt, 0), column_text(stmt, 1), column_text(stmt, 2)});
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) check(rc, db_, "read all memory links");
    return result;
}

std::pair<std::size_t, std::size_t> PersistentMemory::stats() const {
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db_,
        "SELECT COUNT(*),COALESCE(SUM(length(content)),0) FROM memories",
        -1, &stmt, nullptr), db_, "prepare memory stats");
    std::pair<std::size_t, std::size_t> result{};
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        result.first = static_cast<std::size_t>(sqlite3_column_int64(stmt, 0));
        result.second = static_cast<std::size_t>(sqlite3_column_int64(stmt, 1));
    }
    sqlite3_finalize(stmt);
    return result;
}

} // namespace nexcomp
