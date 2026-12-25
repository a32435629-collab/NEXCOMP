#pragma once

#include <cstddef>
#include <string>
#include <optional>
#include <utility>
#include <vector>

struct sqlite3;

namespace nexcomp {

struct MemoryEntry {
    long long id{};
    std::string kind;
    std::string key;
    std::string content;
    double confidence{1.0};
    std::string source;
    std::string updated_at;
    std::size_t version{};
};

struct MemoryLink {
    std::string from_key;
    std::string relation;
    std::string to_key;
};

class PersistentMemory {
public:
    explicit PersistentMemory(const std::string& path);
    ~PersistentMemory();

    PersistentMemory(const PersistentMemory&) = delete;
    PersistentMemory& operator=(const PersistentMemory&) = delete;

    // Returns true when a new memory or revision was persisted.
    bool remember(const std::string& kind, const std::string& key,
                  const std::string& content, double confidence = 1.0,
                  const std::string& source = {});
    [[nodiscard]] std::vector<MemoryEntry> recall(
        const std::string& query, std::size_t limit = 10) const;
    [[nodiscard]] std::vector<MemoryEntry> list(std::size_t limit = 50) const;
    [[nodiscard]] std::optional<MemoryEntry> find_by_key(const std::string& key) const;
    [[nodiscard]] bool relate(const std::string& from_key,
                              const std::string& relation,
                              const std::string& to_key);
    [[nodiscard]] std::vector<MemoryLink> related(const std::string& key) const;
    [[nodiscard]] std::vector<MemoryLink> all_links(std::size_t limit = 2000) const;
    [[nodiscard]] std::pair<std::size_t, std::size_t> stats() const;

private:
    sqlite3* db_{};
};

} // namespace nexcomp
