#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/core/reasoning.hpp"

#include <cassert>
#include <chrono>
#include <filesystem>
#include <string>

int main() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = (std::filesystem::temp_directory_path() /
        ("nexcomp_reasoning_" + std::to_string(stamp) + ".db")).string();

    {
        nexcomp::KnowledgeBase db(path);
        const std::string filler =
            " This page documents compiler behavior and build configuration in detail. "
            "The information is provided as technical reference material for developers. "
            "Additional context explains supported build environments and deployment.";

        assert(db.save("https://example.test/msvc",
            "MSVC binary compatibility",
            "MSVC compiler versions define binary compatibility between toolsets. "
            "The compiler, linker, runtime libraries and generated binary interfaces "
            "must be considered together." + filler));

        assert(db.save("https://example.test/pe",
            "PE Format",
            "The PE compatibility field describes an executable image property. "
            "It does not explain MSVC compiler version compatibility." + filler));

        const auto english = nexcomp::ReasoningCore{}.think(
            db, "MSVC compiler versions binary compatibility");
        assert(!english.sources.empty());
        assert(english.response.find("MSVC binary compatibility") != std::string::npos);
        assert(english.response.find("PE Format") == std::string::npos);
        assert(english.response.find("Evidence confidence") == std::string::npos);
        assert(english.response.find("Покрытие терминов запроса:") != std::string::npos);

        assert(db.save("https://example.test/russian",
            "Совместимость бинарных файлов MSVC",
            "Совместимость бинарных файлов MSVC зависит от версии toolset, "
            "компилятора, линкера и используемых библиотек." + filler));

        const auto russian = nexcomp::ReasoningCore{}.think(
            db, "совместимость бинарных файлов MSVC");
        assert(!russian.sources.empty());
        assert(russian.response.find("https://example.test/russian") != std::string::npos);

        const auto missing = nexcomp::ReasoningCore{}.think(
            db, "quantum flux capacitor");
        assert(missing.response.find("нет материалов") != std::string::npos ||
               missing.response.find("порог релевантности") != std::string::npos);
    }

    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    std::filesystem::remove(path + "-wal", ignored);
    std::filesystem::remove(path + "-shm", ignored);
    return 0;
}
