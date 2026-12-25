#pragma once
#include <cstddef>
#include <string>
#include <utility>
#include <vector>
struct sqlite3;
namespace nexcomp {
struct Document { int id{}; std::string url, title, body, fetched_at; };
class KnowledgeBase {
public:
 explicit KnowledgeBase(const std::string& path);
 ~KnowledgeBase();
 KnowledgeBase(const KnowledgeBase&) = delete;
 KnowledgeBase& operator=(const KnowledgeBase&) = delete;
 bool save(const std::string& url, const std::string& title, const std::string& body);
 std::vector<Document> search(const std::string& query, std::size_t limit=8) const;
 std::vector<Document> list(std::size_t limit=30) const;
 std::pair<std::size_t,std::size_t> stats() const;
private: sqlite3* db_{};
};
}
