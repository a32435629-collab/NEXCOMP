#include "nexcomp/research/source_discovery.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <regex>
#include <stdexcept>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace nexcomp::research {
namespace {

struct CatalogEntry {
    std::string_view topic;
    std::string_view title;
    std::string_view url;
    std::string_view description;
    SourceKind kind;
};

constexpr CatalogEntry catalog[] = {
    {"msvc", "MSVC compiler and toolset documentation", "https://learn.microsoft.com/en-us/cpp/",
     "Microsoft C and C++ compiler, linker, libraries and build tools documentation", SourceKind::OfficialDocumentation},
    {"msvc", "MSVC C++ team engineering blog", "https://devblogs.microsoft.com/cppblog/",
     "Microsoft C++ compiler and toolchain engineering announcements", SourceKind::OfficialDocumentation},
    {"msvc", "Microsoft STL source repository", "https://github.com/microsoft/STL",
     "Microsoft C++ Standard Library implementation and tests", SourceKind::GitHubRepository},
    {"c++", "C++ language documentation", "https://en.cppreference.com/w/",
     "C++ language, standard library and compiler support reference", SourceKind::Specification},
    {"c++", "ISO C++ standardization", "https://isocpp.org/",
     "ISO C++ standardization news, papers and working group information", SourceKind::Specification},
    {"c++", "Microsoft C++ documentation", "https://learn.microsoft.com/en-us/cpp/",
     "Microsoft C++ compiler and standard library documentation", SourceKind::OfficialDocumentation},
    {"compiler", "LLVM documentation", "https://llvm.org/docs/",
     "LLVM compiler infrastructure, optimizer, code generator and toolchain documentation", SourceKind::OfficialDocumentation},
    {"compiler", "GCC documentation", "https://gcc.gnu.org/onlinedocs/",
     "GNU compiler collection manuals and implementation documentation", SourceKind::OfficialDocumentation},
    {"compiler", "Clang documentation", "https://clang.llvm.org/docs/",
     "Clang frontend, tooling, language extensions and compiler internals", SourceKind::OfficialDocumentation},
    {"python", "Python language documentation", "https://docs.python.org/3/",
     "Python language reference, standard library and runtime documentation", SourceKind::OfficialDocumentation},
    {"python", "Python Enhancement Proposals", "https://peps.python.org/",
     "Python language design specifications and accepted proposals", SourceKind::Specification},
    {"python", "CPython implementation", "https://github.com/python/cpython",
     "Reference Python interpreter implementation and tests", SourceKind::GitHubRepository},
    {"rust", "The Rust language documentation", "https://doc.rust-lang.org/",
     "Rust language, standard library, compiler and cargo documentation", SourceKind::OfficialDocumentation},
    {"rust", "Rust language RFCs", "https://github.com/rust-lang/rfcs",
     "Rust language design proposals and accepted specifications", SourceKind::Specification},
    {"rust", "Rust compiler source", "https://github.com/rust-lang/rust",
     "Rust compiler, standard library and compiler tests", SourceKind::GitHubRepository},
    {"pe32", "PE format specification", "https://learn.microsoft.com/en-us/windows/win32/debug/pe-format",
     "Microsoft Portable Executable and Common Object File Format specification", SourceKind::Specification},
    {"pe32", "LLVM COFF documentation", "https://llvm.org/docs/COFF.html",
     "COFF object files, PE images and Windows linker implementation notes", SourceKind::OfficialDocumentation},
    {"elf", "System V ABI", "https://refspecs.linuxfoundation.org/elf/",
     "Executable and Linkable Format specification and ABI references", SourceKind::Specification},
    {"elf", "Linux ELF documentation", "https://man7.org/linux/man-pages/man5/elf.5.html",
     "ELF binary format documentation for Linux systems", SourceKind::OfficialDocumentation},
    {"operating-system", "Windows developer documentation", "https://learn.microsoft.com/en-us/windows/",
     "Windows API, kernel, drivers and system programming documentation", SourceKind::OfficialDocumentation},
    {"operating-system", "Linux kernel documentation", "https://docs.kernel.org/",
     "Linux kernel architecture, APIs, drivers and subsystem documentation", SourceKind::OfficialDocumentation},
    {"webassembly", "WebAssembly core specification", "https://webassembly.github.io/spec/",
     "WebAssembly binary format, validation and execution semantics", SourceKind::Specification}
};

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
}

std::string domain_of(const std::string& url) {
    const auto scheme = url.find("://");
    if (scheme == std::string::npos) return {};
    const auto start = scheme + 3;
    const auto end = url.find_first_of("/:?#", start);
    return lower(url.substr(start, end == std::string::npos ? end : end - start));
}

bool safe_url(const std::string& url) {
    const auto value = lower(url);
    if (!(value.rfind("https://", 0) == 0 || value.rfind("http://", 0) == 0))
        return false;
    const auto scheme = url.find("://");
    const auto end = url.find_first_of("/?#", scheme + 3);
    const auto authority = url.substr(scheme + 3,
        end == std::string::npos ? std::string::npos : end - scheme - 3);
    return !authority.empty() && authority.find('@') == std::string::npos;
}

std::vector<std::string> tokens(const std::string& value) {
    std::vector<std::string> out;
    std::string token;
    for (unsigned char c : lower(value)) {
        if (std::isalnum(c) || c >= 0x80) token.push_back(static_cast<char>(c));
        else if (!token.empty()) { if (token.size() > 1) out.push_back(token); token.clear(); }
    }
    if (token.size() > 1) out.push_back(token);
    return out;
}

double relevance(const std::string& topic, const std::string& title,
                 const std::string& description, const std::string& url) {
    const auto wanted = tokens(topic);
    if (wanted.empty()) return 0.0;
    const auto haystack = tokens(title + " " + description + " " + url);
    std::size_t hits = 0;
    for (const auto& word : wanted)
        if (std::find(haystack.begin(), haystack.end(), word) != haystack.end()) ++hits;
    return static_cast<double>(hits) / static_cast<double>(wanted.size());
}

double trust_for(const std::string& domain, SourceKind kind) {
    if (kind == SourceKind::GitHubRepository) return 0.65;
    if (domain == "learn.microsoft.com" || domain == "docs.python.org" ||
        domain == "doc.rust-lang.org" || domain == "docs.kernel.org" ||
        domain == "gcc.gnu.org" || domain == "llvm.org" ||
        domain == "peps.python.org" || domain == "isocpp.org" ||
        domain == "refspecs.linuxfoundation.org")
        return 0.95;
    if (domain.ends_with(".gov") || domain.ends_with(".edu")) return 0.90;
    return kind == SourceKind::Specification ? 0.85 : 0.75;
}

std::string encode_query(const std::string& value) {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            out.push_back(static_cast<char>(c));
        else { out.push_back('%'); out.push_back(hex[c >> 4]); out.push_back(hex[c & 15]); }
    }
    return out;
}

std::string json_string_field(std::string_view object, std::string_view key) {
    const std::string marker = "\"" + std::string(key) + "\"";
    auto pos = object.find(marker);
    if (pos == std::string_view::npos) return {};
    pos = object.find(':', pos + marker.size());
    if (pos == std::string_view::npos) return {};
    ++pos;
    while (pos < object.size() && std::isspace(static_cast<unsigned char>(object[pos]))) ++pos;
    if (pos >= object.size() || object[pos] != '"') return {};
    ++pos;
    std::string out;
    bool escaped = false;
    for (; pos < object.size(); ++pos) {
        const char c = object[pos];
        if (escaped) {
            switch (c) {
                case '"': case '\\': case '/': out.push_back(c); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                default: out.push_back(c); break;
            }
            escaped = false;
        } else if (c == '\\') escaped = true;
        else if (c == '"') break;
        else out.push_back(c);
    }
    return out;
}

std::size_t json_number_field(std::string_view object, std::string_view key) {
    const std::string marker = "\"" + std::string(key) + "\"";
    auto pos = object.find(marker);
    if (pos == std::string_view::npos) return 0;
    pos = object.find(':', pos + marker.size());
    if (pos == std::string_view::npos) return 0;
    ++pos;
    while (pos < object.size() && std::isspace(static_cast<unsigned char>(object[pos]))) ++pos;
    std::size_t value = 0;
    while (pos < object.size() && std::isdigit(static_cast<unsigned char>(object[pos]))) {
        const auto digit = static_cast<std::size_t>(object[pos++] - '0');
        if (value > (static_cast<std::size_t>(-1) - digit) / 10) return 0;
        value = value * 10 + digit;
    }
    return value;
}

std::vector<std::string_view> json_objects(std::string_view json) {
    std::vector<std::string_view> objects;
    bool in_string = false, escaped = false;
    std::size_t depth = 0, start = 0;
    for (std::size_t i = 0; i < json.size(); ++i) {
        const char c = json[i];
        if (in_string) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') in_string = false;
            continue;
        }
        if (c == '"') in_string = true;
        else if (c == '{') { if (depth++ == 1) start = i; }
        else if (c == '}' && depth > 0) {
            --depth;
            if (depth == 1) objects.push_back(json.substr(start, i - start + 1));
        }
    }
    return objects;
}

std::string canonical(const std::string& url) {
    auto value = lower(url);
    while (value.size() > 1 && value.back() == '/') value.pop_back();
    return value;
}

} // namespace

SourceDiscoveryEngine::SourceDiscoveryEngine(Fetch fetch)
    : fetch_(fetch ? std::move(fetch) : Fetch{[](const std::string& url) {
          return HttpClient{}.get(url);
      }}) {}

SourceDiscoveryReport SourceDiscoveryEngine::discover(
    const std::string& topic, const SourceDiscoveryOptions& options) const {
    const auto query = trim(topic);
    if (query.empty()) throw std::invalid_argument("Source discovery topic cannot be empty");
    if (options.max_results == 0) throw std::invalid_argument("Maximum source result count must be positive");

    SourceDiscoveryReport report;
    report.topic = query;
    report.catalog_searched = true;
    std::unordered_set<std::string> seen;

    const auto query_lower = lower(query);
    for (const auto& entry : catalog) {
        if (lower(std::string(entry.topic)) != query_lower) continue;
        SourceCandidate candidate;
        candidate.title = std::string(entry.title);
        candidate.url = std::string(entry.url);
        candidate.description = std::string(entry.description);
        candidate.domain = domain_of(candidate.url);
        candidate.kind = entry.kind;
        candidate.relevance = std::max(0.5, relevance(query, candidate.title, candidate.description, candidate.url));
        candidate.trust = trust_for(candidate.domain, candidate.kind);
        if (safe_url(candidate.url) && candidate.relevance >= options.minimum_relevance &&
            seen.insert(canonical(candidate.url)).second)
            report.candidates.push_back(std::move(candidate));
    }

    if (options.include_github && options.github_results > 0) {
        report.github_searched = true;
        try {
            const auto count = std::min<std::size_t>(options.github_results, 20);
            const auto url = "https://api.github.com/search/repositories?q=" +
                encode_query(query) + "&sort=stars&order=desc&per_page=" + std::to_string(count);
            const auto response = fetch_(url);
            if (response.status < 200 || response.status >= 300)
                throw std::runtime_error("GitHub Search HTTP status " + std::to_string(response.status));
            if (response.body.size() > 2'000'000)
                throw std::runtime_error("GitHub Search response exceeds 2 MB");
            report.github_succeeded = true;
            for (const auto object : json_objects(response.body)) {
                const auto title = json_string_field(object, "full_name");
                const auto repo_url = json_string_field(object, "html_url");
                if (title.empty() || !safe_url(repo_url)) continue;
                SourceCandidate candidate;
                candidate.title = title;
                candidate.url = repo_url;
                candidate.description = json_string_field(object, "description");
                candidate.domain = domain_of(repo_url);
                candidate.kind = SourceKind::GitHubRepository;
                candidate.popularity = json_number_field(object, "stargazers_count");
                candidate.relevance = relevance(query, candidate.title, candidate.description, candidate.url);
                if (candidate.relevance < options.minimum_relevance) continue;
                candidate.trust = trust_for(candidate.domain, candidate.kind);
                if (seen.insert(canonical(candidate.url)).second)
                    report.candidates.push_back(std::move(candidate));
            }
        } catch (const std::exception& error) {
            report.diagnostic = error.what();
        }
    }

    std::stable_sort(report.candidates.begin(), report.candidates.end(),
        [](const SourceCandidate& a, const SourceCandidate& b) {
            const double left = a.relevance * 0.65 + a.trust * 0.35 +
                std::min(0.05, static_cast<double>(a.popularity) / 200000.0);
            const double right = b.relevance * 0.65 + b.trust * 0.35 +
                std::min(0.05, static_cast<double>(b.popularity) / 200000.0);
            if (std::abs(left - right) > 1e-9) return left > right;
            return a.url < b.url;
        });
    if (report.candidates.size() > options.max_results)
        report.candidates.resize(options.max_results);
    if (report.candidates.empty() && report.diagnostic.empty())
        report.diagnostic = "No matching catalog or GitHub sources were found";
    return report;
}

} // namespace nexcomp::research
