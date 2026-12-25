#include "nexcomp/research/autonomous_language_learning.hpp"
#include "nexcomp/research/language_knowledge.hpp"

#include <sqlite3.h>

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>
#include <filesystem>

namespace nexcomp::research {
namespace {

std::string lower(std::string value) {
    for (char& c : value)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return value;
}

std::string normalize(std::string_view value) {
    std::string result;
    bool space = false;
    for (unsigned char c : value) {
        if (std::isalnum(c) || c >= 0x80) {
            if (space && !result.empty()) result.push_back(' ');
            result.push_back(static_cast<char>(std::tolower(c)));
            space = false;
        } else {
            space = true;
        }
    }
    return result;
}

std::string host_of(const std::string& url) {
    const auto scheme = url.find("://");
    if (scheme == std::string::npos) return {};
    const auto begin = scheme + 3;
    const auto end = url.find_first_of("/:?#", begin);
    return lower(url.substr(begin, end == std::string::npos ? end : end - begin));
}

bool source_matches_profile(const std::string& url, const LanguageProfile& profile) {
    const auto host = host_of(url);
    if (host.empty() || host == "localhost" || host.find("127.0.0.1") != std::string::npos)
        return false;
    for (const auto& seed : profile.official_sources) {
        const auto trusted = host_of(seed);
        if (!trusted.empty() && (host == trusted ||
            (host.size() > trusted.size() &&
             host.compare(host.size() - trusted.size(), trusted.size(), trusted) == 0 &&
             host[host.size() - trusted.size() - 1] == '.')))
            return true;
    }
    return false;
}

std::vector<std::string> split_sentences(const std::string& body) {
    std::vector<std::string> result;
    std::string current;
    for (char c : body) {
        if (c == '\n' || c == '\r') c = ' ';
        current.push_back(c);
        if (c == '.' || c == '!' || c == '?') {
            const auto first = current.find_first_not_of(" \t");
            const auto last = current.find_last_not_of(" \t");
            if (first != std::string::npos && last - first >= 24)
                result.push_back(current.substr(first, last - first + 1));
            current.clear();
        }
    }
    const auto first = current.find_first_not_of(" \t");
    const auto last = current.find_last_not_of(" \t");
    if (first != std::string::npos && last - first >= 24)
        result.push_back(current.substr(first, last - first + 1));
    return result;
}

LanguageFactCategory classify(const std::string& sentence, bool& recognized) {
    const auto s = lower(sentence);
    static const std::vector<std::pair<LanguageFactCategory, std::vector<std::string>>> terms{
        {LanguageFactCategory::Syntax, {"syntax", "grammar", "statement", "expression", "operator", "keyword", "declaration", "semicolon"}},
        {LanguageFactCategory::Types, {"type system", "static type", "dynamic type", "type inference", "generic", "trait", "interface", "integer type", "reference type"}},
        {LanguageFactCategory::Memory, {"memory", "ownership", "borrow", "garbage collection", "allocator", "stack", "heap", "lifetime", "pointer"}},
        {LanguageFactCategory::Execution, {"runtime", "execution", "virtual machine", "bytecode", "compiled", "interpreted", "jit", "thread", "concurrency"}}
    };
    for (const auto& [category, words] : terms) {
        for (const auto& word : words) {
            if (s.find(word) != std::string::npos) {
                recognized = true;
                return category;
            }
        }
    }
    recognized = false;
    return LanguageFactCategory::Syntax;
}

struct Candidate {
    LanguageFactCategory category;
    std::string text;
    std::string key;
    LanguageFactEvidence evidence;
};

void sql_check(int rc, sqlite3* db, const char* operation) {
    if (rc != SQLITE_OK && rc != SQLITE_DONE && rc != SQLITE_ROW)
        throw std::runtime_error(std::string(operation) + ": " + sqlite3_errmsg(db));
}

class VersionStore {
public:
    explicit VersionStore(const std::string& path) {
        const auto parent = std::filesystem::path(path).parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent);
        if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK)
            throw std::runtime_error(db_ ? sqlite3_errmsg(db_) : "Cannot open language version database");
        const char* schema =
            "PRAGMA foreign_keys=ON;"
            "CREATE TABLE IF NOT EXISTS language_facts("
            "id INTEGER PRIMARY KEY, language_id TEXT NOT NULL, category TEXT NOT NULL,"
            "normalized TEXT NOT NULL, current_version INTEGER NOT NULL, UNIQUE(language_id,category,normalized));"
            "CREATE TABLE IF NOT EXISTS language_fact_versions("
            "fact_id INTEGER NOT NULL, version INTEGER NOT NULL, text TEXT NOT NULL, confidence REAL NOT NULL,"
            "corroborated INTEGER NOT NULL, created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
            "PRIMARY KEY(fact_id,version), FOREIGN KEY(fact_id) REFERENCES language_facts(id));"
            "CREATE TABLE IF NOT EXISTS language_fact_evidence("
            "fact_id INTEGER NOT NULL, version INTEGER NOT NULL, url TEXT NOT NULL, title TEXT NOT NULL,"
            "fetched_at TEXT NOT NULL, PRIMARY KEY(fact_id,version,url),"
            "FOREIGN KEY(fact_id,version) REFERENCES language_fact_versions(fact_id,version));";
        char* error = nullptr;
        const int rc = sqlite3_exec(db_, schema, nullptr, nullptr, &error);
        if (rc != SQLITE_OK) {
            const std::string message = error ? error : "Schema creation failed";
            sqlite3_free(error);
            throw std::runtime_error(message);
        }
    }
    ~VersionStore() { if (db_) sqlite3_close(db_); }
    VersionStore(const VersionStore&) = delete;
    VersionStore& operator=(const VersionStore&) = delete;

    std::size_t save(const LanguageFact& fact) {
        sql_check(sqlite3_exec(db_, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr), db_, "begin version");
        try {
            sqlite3_stmt* stmt = nullptr;
            sql_check(sqlite3_prepare_v2(db_,
                "SELECT id,current_version FROM language_facts WHERE language_id=? AND category=? AND normalized=?",
                -1, &stmt, nullptr), db_, "prepare fact lookup");
            const auto category = language_fact_category_name(fact.category);
            sqlite3_bind_text(stmt, 1, fact.language_id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 2, category, -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 3, fact.normalized.c_str(), -1, SQLITE_TRANSIENT);
            int rc = sqlite3_step(stmt);
            sqlite3_int64 id = 0;
            std::size_t version = 1;
            if (rc == SQLITE_ROW) {
                id = sqlite3_column_int64(stmt, 0);
                version = static_cast<std::size_t>(sqlite3_column_int64(stmt, 1)) + 1;
            } else if (rc != SQLITE_DONE) {
                sqlite3_finalize(stmt);
                sql_check(rc, db_, "lookup fact");
            }
            sqlite3_finalize(stmt);

            if (id == 0) {
                sql_check(sqlite3_prepare_v2(db_,
                    "INSERT INTO language_facts(language_id,category,normalized,current_version) VALUES(?,?,?,1)",
                    -1, &stmt, nullptr), db_, "prepare new fact");
                sqlite3_bind_text(stmt, 1, fact.language_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 2, category, -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 3, fact.normalized.c_str(), -1, SQLITE_TRANSIENT);
                sql_check(sqlite3_step(stmt), db_, "insert fact");
                sqlite3_finalize(stmt);
                id = sqlite3_last_insert_rowid(db_);
                version = 1;
            } else {
                sql_check(sqlite3_prepare_v2(db_,
                    "UPDATE language_facts SET current_version=? WHERE id=?", -1, &stmt, nullptr),
                    db_, "prepare fact version update");
                sqlite3_bind_int64(stmt, 1, static_cast<sqlite3_int64>(version));
                sqlite3_bind_int64(stmt, 2, id);
                sql_check(sqlite3_step(stmt), db_, "update fact version");
                sqlite3_finalize(stmt);
            }

            sql_check(sqlite3_prepare_v2(db_,
                "INSERT INTO language_fact_versions(fact_id,version,text,confidence,corroborated) VALUES(?,?,?,?,?)",
                -1, &stmt, nullptr), db_, "prepare fact revision");
            sqlite3_bind_int64(stmt, 1, id);
            sqlite3_bind_int64(stmt, 2, static_cast<sqlite3_int64>(version));
            sqlite3_bind_text(stmt, 3, fact.text.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_double(stmt, 4, fact.confidence);
            sqlite3_bind_int(stmt, 5, fact.corroborated ? 1 : 0);
            sql_check(sqlite3_step(stmt), db_, "insert fact revision");
            sqlite3_finalize(stmt);

            for (const auto& evidence : fact.evidence) {
                sql_check(sqlite3_prepare_v2(db_,
                    "INSERT OR IGNORE INTO language_fact_evidence(fact_id,version,url,title,fetched_at) VALUES(?,?,?,?,?)",
                    -1, &stmt, nullptr), db_, "prepare evidence");
                sqlite3_bind_int64(stmt, 1, id);
                sqlite3_bind_int64(stmt, 2, static_cast<sqlite3_int64>(version));
                sqlite3_bind_text(stmt, 3, evidence.url.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 4, evidence.title.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 5, evidence.fetched_at.c_str(), -1, SQLITE_TRANSIENT);
                sql_check(sqlite3_step(stmt), db_, "insert evidence");
                sqlite3_finalize(stmt);
            }
            sql_check(sqlite3_exec(db_, "COMMIT", nullptr, nullptr, nullptr), db_, "commit version");
            return version;
        } catch (...) {
            sqlite3_exec(db_, "ROLLBACK", nullptr, nullptr, nullptr);
            throw;
        }
    }
private:
    sqlite3* db_{};
};

} // namespace

const char* language_fact_category_name(LanguageFactCategory category) noexcept {
    switch (category) {
    case LanguageFactCategory::Syntax: return "syntax";
    case LanguageFactCategory::Types: return "types";
    case LanguageFactCategory::Memory: return "memory";
    case LanguageFactCategory::Execution: return "execution";
    }
    return "unknown";
}

AutonomousLanguageLearningReport AutonomousLanguageLearningEngine::learn(
    const KnowledgeBase& knowledge, const std::string& language_id,
    const std::string& version_database_path) const {
    AutonomousLanguageLearningReport report;
    report.language_id = lower(language_id);
    LanguageProfile profile;
    if (!LanguageKnowledgeEngine{}.resolve(report.language_id, profile)) {
        report.diagnostics.push_back("Language identifier is not in the curated language catalog.");
        return report;
    }

    std::map<std::pair<LanguageFactCategory, std::string>, std::vector<Candidate>> grouped;
    const auto documents = knowledge.list(10000);
    for (const auto& document : documents) {
        if (!source_matches_profile(document.url, profile)) continue;
        ++report.documents_examined;
        for (const auto& sentence : split_sentences(document.body)) {
            bool recognized = false;
            const auto category = classify(sentence, recognized);
            if (!recognized) { ++report.rejected_facts; continue; }
            const auto key = normalize(sentence);
            if (key.size() < 25 || key.size() > 700) { ++report.rejected_facts; continue; }
            grouped[{category, key}].push_back({category, sentence, key,
                {document.id, document.url, document.title, document.fetched_at}});
        }
    }

    VersionStore versions(version_database_path);
    for (auto& [key, candidates] : grouped) {
        LanguageFact fact;
        fact.language_id = report.language_id;
        fact.category = key.first;
        fact.normalized = key.second;
        fact.text = candidates.front().text;
        std::set<std::string> hosts;
        for (const auto& candidate : candidates) {
            if (hosts.insert(host_of(candidate.evidence.url)).second)
                fact.evidence.push_back(candidate.evidence);
        }
        fact.corroborated = hosts.size() >= 2;
        fact.confidence = fact.corroborated
            ? std::min(0.99, 0.72 + 0.07 * static_cast<double>(hosts.size() - 2))
            : 0.35;
        if (fact.corroborated) ++report.corroborated_facts;
        else ++report.unverified_facts;
        fact.version = versions.save(fact);
        ++report.new_versions;
        report.facts.push_back(std::move(fact));
    }

    if (report.documents_examined == 0)
        report.diagnostics.push_back("No indexed documentation documents were available.");
    if (report.candidate_facts == 0) report.candidate_facts = report.facts.size();
    report.diagnostics.push_back(
        "Extraction uses lexical category rules and sentence matching; corroboration requires identical normalized text on at least two distinct hosts.");
    report.diagnostics.push_back(
        "Facts are versioned with source URL, title and fetch timestamp. Unverified facts are retained but must not be treated as established knowledge.");
    return report;
}

} // namespace nexcomp::research
