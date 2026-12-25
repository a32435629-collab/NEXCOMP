#include "nexcomp/core/cli.hpp"
#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/msvc/compatibility.hpp"
#include "nexcomp/net/http_client.hpp"
#include "nexcomp/research/html_extractor.hpp"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace nexcomp {
namespace {
std::string db_path() {
    if (auto* p = std::getenv("NEXCOMP_DB")) return p;
#ifdef _WIN32
    if (auto* p = std::getenv("USERPROFILE"))
        return (std::filesystem::path(p) / ".nexcomp" / "knowledge.db").string();
#endif
    if (auto* p = std::getenv("HOME"))
        return (std::filesystem::path(p) / ".nexcomp" / "knowledge.db").string();
    return "nexcomp-knowledge.db";
}
void help() {
    std::cout
        << "NEXCOMP 0.1.0 - native C++20 research assistant\n\n"
        << "Commands:\n"
        << "  nexcomp study <url>                    Download and index a public page\n"
        << "  nexcomp ask <query>                    Search local knowledge\n"
        << "  nexcomp compat <obj> <lib> <linker> [--ltcg]\n"
        << "                                         Check MSVC toolset compatibility\n"
        << "  nexcomp sources                        List indexed pages\n"
        << "  nexcomp stats                          Show database statistics\n"
        << "  nexcomp --version                      Show version\n";
}
}
int run_cli(int argc, char** argv) {
    if (argc < 2) { help(); return 0; }
    const std::string command = argv[1];
    if (command == "--help" || command == "-h" || command == "help") { help(); return 0; }
    if (command == "--version" || command == "version") {
        std::cout << "NEXCOMP 0.1.0 (C++20)\n";
        return 0;
    }
    if (command == "compat") {
        if (argc < 5) {
            std::cerr << "Usage: nexcomp compat <object-toolset> <library-toolset> <linker-toolset> [--ltcg]\n";
            return 2;
        }
        const bool ltcg = argc > 5 && std::string(argv[5]) == "--ltcg";
        const auto report = msvc::compatibility_report(argv[2], argv[3], argv[4], ltcg);
        std::cout << report << '\n';
        return report.find("Unknown toolset") == std::string::npos &&
               report.find("requirement: FAIL") == std::string::npos ? 0 : 1;
    }
    try {
        KnowledgeBase db(db_path());
        if (command == "study") {
            if (argc < 3) { std::cerr << "Usage: nexcomp study <url>\n"; return 2; }
            const std::string url = argv[2];
            std::cout << "[NEXCOMP] Fetching " << url << '\n';
            const auto response = HttpClient{}.get(url);
            if (response.status < 200 || response.status >= 300)
                throw std::runtime_error("HTTP status " + std::to_string(response.status));
            const auto page = extract_html(response.body);
            if (db.save(url, page.title.empty() ? url : page.title, page.text))
                std::cout << "Indexed: " << page.title << '\n';
            else
                std::cout << "Skipped: duplicate or insufficient text\n";
            return 0;
        }
        if (command == "ask") {
            if (argc < 3) { std::cerr << "Usage: nexcomp ask <query>\n"; return 2; }
            std::string query;
            for (int i = 2; i < argc; ++i) { if (!query.empty()) query += ' '; query += argv[i]; }
            const auto rows = db.search(query);
            if (rows.empty()) std::cout << "No matching sources. Add a page with: nexcomp study <url>\n";
            for (const auto& doc : rows)
                std::cout << "\n[" << doc.id << "] " << doc.title << "\n" << doc.url
                          << "\n" << doc.body.substr(0, 1200) << "\n";
            return 0;
        }
        if (command == "sources") {
            for (const auto& doc : db.list())
                std::cout << "#" << doc.id << " " << doc.title << "\n  " << doc.url << '\n';
            return 0;
        }
        if (command == "stats") {
            const auto [count, bytes] = db.stats();
            std::cout << "Documents: " << count << "\nStored text: " << bytes << " bytes\n";
            return 0;
        }
        help();
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "[NEXCOMP] Error: " << error.what() << '\n';
        return 1;
    }
}
}
