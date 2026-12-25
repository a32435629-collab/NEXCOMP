#include "nexcomp/core/cli.hpp"
#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/core/reasoning.hpp"
#include "nexcomp/msvc/compatibility.hpp"
#include "nexcomp/net/http_client.hpp"
#include "nexcomp/research/html_extractor.hpp"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <sstream>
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
        << "NEXCOMP 0.2.0 - native C++20 research assistant\n\n"
        << "Commands:\n"
        << "  nexcomp console                       Start interactive console\n"
        << "  nexcomp study <url>                   Download and index a public page\n"
        << "  nexcomp ask <query>                   Ask the evidence-grounded reasoning core\n"
        << "  nexcomp compat <obj> <lib> <linker> [--ltcg]\n"
        << "                                         Check MSVC toolset compatibility\n"
        << "  nexcomp sources                       List indexed pages\n"
        << "  nexcomp stats                         Show database statistics\n"
        << "  nexcomp --version                     Show version\n";
}
void study_url(KnowledgeBase& db, const std::string& url) {
    std::cout << "[NEXCOMP] Fetching " << url << '\n';
    const auto response = HttpClient{}.get(url);
    if (response.status < 200 || response.status >= 300)
        throw std::runtime_error("HTTP status " + std::to_string(response.status));
    const auto page = extract_html(response.body);
    if (db.save(url, page.title.empty() ? url : page.title, page.text))
        std::cout << "Indexed: " << page.title << '\n';
    else
        std::cout << "Skipped: duplicate or insufficient text\n";
}
void ask_question(const KnowledgeBase& db, const std::string& question) {
    const auto result = ReasoningCore{}.think(db, question);
    std::cout << result.response << '\n';
    if (!result.sources.empty())
        std::cout << "Evidence confidence (heuristic): " << result.confidence << '\n';
}
void print_stats(const KnowledgeBase& db) {
    const auto [count, bytes] = db.stats();
    std::cout << "Documents: " << count << "\nStored text: " << bytes << " bytes\n";
}
void console_help() {
    std::cout
        << "Console commands:\n"
        << "  help                 Show commands\n"
        << "  ask <question>       Ask the reasoning core\n"
        << "  study <url>          Fetch and index a public page\n"
        << "  sources              List stored sources\n"
        << "  stats                Show knowledge base statistics\n"
        << "  compat <obj> <lib> <linker> [--ltcg]\n"
        << "  clear                Clear the console\n"
        << "  exit                 Close NEXCOMP\n"
        << "You can also type a question directly.\n";
}
int run_console(KnowledgeBase& db) {
    std::cout << "NEXCOMP 0.2.0 | Native C++ console\n"
              << "Reasoning core: evidence-grounded mode | type 'help'\n";
    std::string line;
    while (std::cout << "\nnexcomp> " && std::getline(std::cin, line)) {
        if (line.empty()) continue;
        std::istringstream input(line);
        std::string command;
        input >> command;
        std::string rest;
        std::getline(input >> std::ws, rest);
        try {
            if (command == "exit" || command == "quit") return 0;
            if (command == "help") console_help();
            else if (command == "clear") {
#ifdef _WIN32
                std::system("cls");
#else
                std::system("clear");
#endif
            } else if (command == "study") {
                if (rest.empty()) std::cout << "Usage: study <url>\n";
                else study_url(db, rest);
            } else if (command == "ask") {
                if (rest.empty()) std::cout << "Usage: ask <question>\n";
                else ask_question(db, rest);
            } else if (command == "sources") {
                for (const auto& doc : db.list())
                    std::cout << "#" << doc.id << " " << doc.title << "\n  " << doc.url << '\n';
            } else if (command == "stats") print_stats(db);
            else if (command == "compat") {
                std::istringstream args(rest);
                std::string obj, lib, linker, flag;
                args >> obj >> lib >> linker >> flag;
                if (obj.empty() || lib.empty() || linker.empty()) {
                    std::cout << "Usage: compat <obj> <lib> <linker> [--ltcg]\n";
                } else {
                    const auto report = msvc::compatibility_report(obj, lib, linker, flag == "--ltcg");
                    std::cout << report << '\n';
                }
            } else if (command == "study" || command == "ask") {
                std::cout << "Invalid command arguments. Type help.\n";
            } else {
                // Natural-language input is treated as a question.
                ask_question(db, line);
            }
        } catch (const std::exception& error) {
            std::cerr << "[NEXCOMP] Error: " << error.what() << '\n';
        }
    }
    return 0;
}
}
int run_cli(int argc, char** argv) {
    if (argc < 2) { help(); return 0; }
    const std::string command = argv[1];
    if (command == "--help" || command == "-h" || command == "help") { help(); return 0; }
    if (command == "--version" || command == "version") {
        std::cout << "NEXCOMP 0.2.0 (C++20)\n";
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
        if (command == "console" || command == "shell") return run_console(db);
        if (command == "study") {
            if (argc < 3) { std::cerr << "Usage: nexcomp study <url>\n"; return 2; }
            study_url(db, argv[2]);
            return 0;
        }
        if (command == "ask") {
            if (argc < 3) { std::cerr << "Usage: nexcomp ask <query>\n"; return 2; }
            std::string query;
            for (int i = 2; i < argc; ++i) { if (!query.empty()) query += ' '; query += argv[i]; }
            ask_question(db, query);
            return 0;
        }
        if (command == "sources") {
            for (const auto& doc : db.list())
                std::cout << "#" << doc.id << " " << doc.title << "\n  " << doc.url << '\n';
            return 0;
        }
        if (command == "stats") { print_stats(db); return 0; }
        help();
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "[NEXCOMP] Error: " << error.what() << '\n';
        return 1;
    }
}
}
