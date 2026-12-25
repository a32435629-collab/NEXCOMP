#include "nexcomp/research/language_knowledge.hpp"
#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/net/http_client.hpp"

#include <cassert>
#include <filesystem>
#include <string>

int main() {
    using namespace nexcomp::research;

    LanguageKnowledgeEngine engine;
    const auto all = engine.languages();
    assert(all.size() >= 10);

    LanguageProfile profile;
    assert(engine.resolve("C++", profile));
    assert(profile.id == "cpp");
    assert(engine.resolve("C", profile));
    assert(profile.id == "c");
    assert(engine.resolve("C#", profile));
    assert(profile.id == "csharp");
    assert(!profile.official_sources.empty());
    assert(profile.constructs.size() >= 5);

    assert(engine.resolve("golang", profile));
    assert(profile.id == "go");
    assert(engine.resolve("ts", profile));
    assert(profile.id == "typescript");
    assert(engine.resolve("py", profile));
    assert(profile.id == "python");
    assert(!engine.resolve("made-up-language", profile));

    const auto db_path = std::filesystem::temp_directory_path() /
        "nexcomp-language-knowledge-test.db";
    std::error_code ec;
    std::filesystem::remove(db_path, ec);
    std::filesystem::remove(db_path.string() + "-wal", ec);
    std::filesystem::remove(db_path.string() + "-shm", ec);
    {
        nexcomp::KnowledgeBase db(db_path.string());
        const auto studied = engine.study(db, "rust",
            [](const std::string& url) {
                nexcomp::HttpResponse response;
                response.status = 200;
                response.body = "<html><head><title>Rust docs</title></head><body><p>" +
                    std::string(260, 'R') + "</p></body></html>";
                (void)url;
                return response;
            });
        assert(studied.recognized);
        assert(studied.profile.id == "rust");
        assert(studied.research.indexed >= 1);
        assert(studied.research.failed == 0);

        const auto unknown = engine.study(db, "not-a-language",
            [](const std::string&) { return nexcomp::HttpResponse{}; });
        assert(!unknown.recognized);
        assert(!unknown.diagnostics.empty());
    }
    std::filesystem::remove(db_path, ec);
    std::filesystem::remove(db_path.string() + "-wal", ec);
    std::filesystem::remove(db_path.string() + "-shm", ec);
    return 0;
}
