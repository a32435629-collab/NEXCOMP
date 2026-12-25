#include "nexcomp/research/repository_analysis.hpp"
#include "nexcomp/research/code_analysis.hpp"
#include "nexcomp/research/architecture_analysis.hpp"
#include "nexcomp/research/cross_language_intelligence.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <regex>
#include <set>
#include <string_view>
#include <utility>

namespace nexcomp::research {
namespace {

std::string json_string(std::string_view object, std::string_view key) {
    const std::string marker = "\"" + std::string(key) + "\"";
    auto p = object.find(marker);
    if (p == std::string_view::npos) return {};
    p = object.find(':', p + marker.size());
    if (p == std::string_view::npos) return {};
    ++p;
    while (p < object.size() && std::isspace(static_cast<unsigned char>(object[p]))) ++p;
    if (p == object.size() || object[p++] != '"') return {};
    std::string out;
    bool escaped = false;
    for (; p < object.size(); ++p) {
        const char c = object[p];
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

std::size_t json_size(std::string_view object, std::string_view key) {
    const std::string marker = "\"" + std::string(key) + "\"";
    auto p = object.find(marker);
    if (p == std::string_view::npos) return 0;
    p = object.find(':', p + marker.size());
    if (p == std::string_view::npos) return 0;
    ++p;
    while (p < object.size() && std::isspace(static_cast<unsigned char>(object[p]))) ++p;
    std::size_t value = 0;
    while (p < object.size() && std::isdigit(static_cast<unsigned char>(object[p]))) {
        const auto digit = static_cast<std::size_t>(object[p++] - '0');
        if (value > (static_cast<std::size_t>(-1) - digit) / 10) return 0;
        value = value * 10 + digit;
    }
    return value;
}

bool json_bool(std::string_view json, std::string_view key) {
    const std::string marker = "\"" + std::string(key) + "\"";
    auto p = json.find(marker);
    if (p == std::string_view::npos) return false;
    p = json.find(':', p + marker.size());
    if (p == std::string_view::npos) return false;
    p = json.find_first_not_of(" \t\r\n", p + 1);
    return p != std::string_view::npos && json.substr(p, 4) == "true";
}

std::vector<std::string_view> json_objects(std::string_view json) {
    std::vector<std::string_view> result;
    bool quoted = false, escaped = false;
    std::size_t depth = 0, start = 0;
    for (std::size_t i = 0; i < json.size(); ++i) {
        const char c = json[i];
        if (quoted) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') quoted = false;
            continue;
        }
        if (c == '"') quoted = true;
        else if (c == '{') {
            if (depth++ == 1) start = i;
        } else if (c == '}' && depth) {
            --depth;
            if (depth == 1) result.push_back(json.substr(start, i - start + 1));
        }
    }
    return result;
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

std::string extension(const std::string& path) {
    const auto slash = path.find_last_of('/');
    const auto dot = path.find_last_of('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return {};
    return lower(path.substr(dot));
}

std::string language_for(const std::string& ext) {
    static const std::map<std::string, std::string> languages = {
        {".c","C"},{".h","C/C++"},{".cc","C++"},{".cpp","C++"},{".cxx","C++"},
        {".hpp","C++"},{".hh","C++"},{".hxx","C++"},{".cs","C#"},{".java","Java"},
        {".kt","Kotlin"},{".py","Python"},{".pyi","Python"},{".rs","Rust"},{".go","Go"},
        {".js","JavaScript"},{".jsx","JavaScript"},{".mjs","JavaScript"},{".ts","TypeScript"},
        {".tsx","TypeScript"},{".php","PHP"},{".rb","Ruby"},{".swift","Swift"},
        {".m","Objective-C"},{".mm","Objective-C++"},{".lua","Lua"},{".lzl","LZL"},
        {".zig","Zig"},{".asm","Assembly"},{".s","Assembly"},{".sh","Shell"},
        {".ps1","PowerShell"},{".html","HTML"},{".css","CSS"}
    };
    const auto it = languages.find(ext);
    return it == languages.end() ? std::string{} : it->second;
}

RepositoryFileKind classify(const std::string& path) {
    const auto slash = path.find_last_of('/');
    const auto name = lower(path.substr(slash == std::string::npos ? 0 : slash + 1));
    const auto ext = extension(path);
    if (name == "cmakelists.txt" || name == "makefile" || name == "meson.build" ||
        name == "cargo.toml" || name == "package.json" || name == "pyproject.toml" ||
        name == "go.mod" || name.ends_with(".sln") || name.ends_with(".vcxproj") ||
        name == "build.gradle" || name == "pom.xml" || name == "vcpkg.json")
        return RepositoryFileKind::Manifest;
    if (ext == ".md" || ext == ".rst" || ext == ".txt" || ext == ".adoc")
        return RepositoryFileKind::Documentation;
    if (name.find("spec") != std::string::npos || name.find("rfc") != std::string::npos ||
        name.find("grammar") != std::string::npos || ext == ".ebnf" || ext == ".bnf" ||
        ext == ".proto")
        return RepositoryFileKind::Specification;
    if (ext == ".h" || ext == ".hh" || ext == ".hpp" || ext == ".hxx" || ext == ".inc")
        return RepositoryFileKind::Header;
    if (!language_for(ext).empty()) return RepositoryFileKind::Source;
    return RepositoryFileKind::Other;
}

bool safe_repo(const std::string& repo) {
    const auto slash = repo.find('/');
    if (slash == std::string::npos || slash == 0 || slash + 1 == repo.size() ||
        repo.find('/', slash + 1) != std::string::npos) return false;
    const auto valid = [](std::string_view part) {
        return std::all_of(part.begin(), part.end(), [](unsigned char c) {
            return std::isalnum(c) || c == '-' || c == '_' || c == '.';
        }) && part != "." && part != "..";
    };
    return valid(std::string_view(repo).substr(0, slash)) &&
           valid(std::string_view(repo).substr(slash + 1));
}

std::string encode_component(std::string_view value) {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            out.push_back(static_cast<char>(c));
        else {
            out.push_back('%'); out.push_back(hex[c >> 4]); out.push_back(hex[c & 15]);
        }
    }
    return out;
}

std::string encode_path(std::string_view value) {
    std::string out;
    std::size_t begin = 0;
    while (begin <= value.size()) {
        const auto end = value.find('/', begin);
        if (!out.empty()) out.push_back('/');
        out += encode_component(value.substr(begin,
            end == std::string_view::npos ? end : end - begin));
        if (end == std::string_view::npos) break;
        begin = end + 1;
    }
    return out;
}

bool safe_path(const std::string& path) {
    if (path.empty() || path.front() == '/' || path.find('\\') != std::string::npos ||
        path.find(':') != std::string::npos) return false;
    std::size_t begin = 0;
    while (begin <= path.size()) {
        const auto end = path.find('/', begin);
        const auto part = path.substr(begin, end == std::string::npos ? end : end - begin);
        if (part.empty() || part == "." || part == "..") return false;
        if (end == std::string::npos) break;
        begin = end + 1;
    }
    return true;
}

std::string parent_path(const std::string& path) {
    const auto slash = path.find_last_of('/');
    return slash == std::string::npos ? std::string{} : path.substr(0, slash);
}

bool entry_point(const std::string& path) {
    const auto slash = path.find_last_of('/');
    const auto name = lower(path.substr(slash == std::string::npos ? 0 : slash + 1));
    return name == "main.cpp" || name == "main.c" || name == "main.cxx" ||
        name == "main.rs" || name == "main.py" || name == "main.go" ||
        name == "main.ts" || name == "main.js" || name == "program.cs" ||
        name == "app.cpp" || name == "app.py" || name == "lib.rs";
}

std::string resolve_include(const std::string& from, const std::string& requested,
                            const std::set<std::string>& known) {
    if (requested.empty() || requested.find('\\') != std::string::npos ||
        requested.front() == '/') return {};
    std::vector<std::string> parts;
    const auto base = parent_path(from);
    std::string combined = base.empty() ? requested : base + "/" + requested;
    std::size_t begin = 0;
    while (begin <= combined.size()) {
        const auto end = combined.find('/', begin);
        const auto part = combined.substr(begin,
            end == std::string::npos ? end : end - begin);
        if (part == "..") {
            if (parts.empty()) return {};
            parts.pop_back();
        } else if (!part.empty() && part != ".") {
            parts.push_back(part);
        }
        if (end == std::string::npos) break;
        begin = end + 1;
    }
    std::string candidate;
    for (const auto& part : parts) {
        if (!candidate.empty()) candidate.push_back('/');
        candidate += part;
    }
    return known.contains(candidate) ? candidate : std::string{};
}

} // namespace

RepositoryAnalyzer::RepositoryAnalyzer(Fetch fetch)
    : fetch_(fetch ? std::move(fetch) : Fetch{[](const std::string& url) {
        return HttpClient{}.get(url);
    }}) {}

RepositoryAnalysisReport RepositoryAnalyzer::analyze(
    const std::string& github_repository, const RepositoryAnalysisOptions& options) const {
    RepositoryAnalysisReport report;
    report.repository = github_repository;
    if (!safe_repo(github_repository)) {
        report.diagnostics.emplace_back("Expected a GitHub repository in owner/name form.");
        return report;
    }

    const auto max_entries = std::clamp<std::size_t>(options.max_tree_entries, 1, 100000);
    const auto max_files = std::clamp<std::size_t>(options.max_source_files, 1, 256);
    const auto max_file_bytes = std::clamp<std::size_t>(options.max_file_bytes, 1, 1024 * 1024);
    const auto max_total_bytes = std::clamp<std::size_t>(
        options.max_total_source_bytes, max_file_bytes, 8 * 1024 * 1024);

    const auto repo_url = "https://api.github.com/repos/" + github_repository;
    const auto metadata = fetch_(repo_url);
    if (metadata.status < 200 || metadata.status >= 300) {
        report.diagnostics.emplace_back("GitHub repository metadata request failed: HTTP " +
                                         std::to_string(metadata.status));
        return report;
    }
    report.default_branch = json_string(metadata.body, "default_branch");
    if (report.default_branch.empty() || report.default_branch.find("..") != std::string::npos ||
        report.default_branch.find('\\') != std::string::npos) {
        report.diagnostics.emplace_back("Repository returned an invalid default branch.");
        return report;
    }

    const auto tree_url = repo_url + "/git/trees/" + encode_component(report.default_branch) +
                          "?recursive=1";
    const auto tree_response = fetch_(tree_url);
    if (tree_response.status < 200 || tree_response.status >= 300) {
        report.diagnostics.emplace_back("Git tree request failed: HTTP " +
                                         std::to_string(tree_response.status));
        return report;
    }
    report.tree_truncated = json_bool(tree_response.body, "truncated");
    std::set<std::string> known_files;
    std::set<std::string> directories;
    std::map<std::string, std::size_t> language_counts;
    const auto entries = json_objects(tree_response.body);
    for (const auto object : entries) {
        if (report.tree_entries >= max_entries) {
            report.tree_truncated = true;
            break;
        }
        const auto path = json_string(object, "path");
        const auto type = json_string(object, "type");
        if (!safe_path(path)) continue;
        ++report.tree_entries;
        if (type == "tree") {
            directories.insert(path);
            continue;
        }
        if (type != "blob") continue;

        RepositoryFile file;
        file.path = path;
        file.size = json_size(object, "size");
        file.kind = classify(path);
        file.language = language_for(extension(path));
        if (!file.language.empty()) ++language_counts[file.language];
        if (file.kind == RepositoryFileKind::Source) ++report.source_files;
        else if (file.kind == RepositoryFileKind::Header) ++report.header_files;
        else if (file.kind == RepositoryFileKind::Documentation) ++report.documentation_files;
        else if (file.kind == RepositoryFileKind::Specification) ++report.specification_files;
        else if (file.kind == RepositoryFileKind::Manifest) {
            ++report.manifest_files;
            report.manifests.push_back(path);
        }
        if (entry_point(path)) report.entry_points.push_back(path);
        if (file.kind == RepositoryFileKind::Source || file.kind == RepositoryFileKind::Header)
            known_files.insert(path);
        report.files.push_back(std::move(file));

        auto dir = parent_path(path);
        while (!dir.empty()) {
            directories.insert(dir);
            dir = parent_path(dir);
        }
    }

    report.directories.assign(directories.begin(), directories.end());
    for (const auto& item : language_counts) report.languages.push_back(item);
    std::sort(report.files.begin(), report.files.end(),
        [](const auto& a, const auto& b) { return a.path < b.path; });

    static const std::regex include_pattern(R"re(^\s*#\s*include\s*"([^"]+)")re");
    for (const auto& file : report.files) {
        if (file.kind != RepositoryFileKind::Source && file.kind != RepositoryFileKind::Header)
            continue;
        if (report.analyzed_source_files >= max_files) break;
        if (file.size == 0 || file.size > max_file_bytes ||
            file.size > max_total_bytes - report.downloaded_source_bytes) continue;
        const auto raw_url = "https://raw.githubusercontent.com/" + github_repository + "/" +
            encode_component(report.default_branch) + "/" + encode_path(file.path);
        const auto source = fetch_(raw_url);
        if (source.status < 200 || source.status >= 300) {
            report.diagnostics.push_back("Could not fetch source file: " + file.path);
            continue;
        }
        if (source.body.size() > max_file_bytes ||
            source.body.size() > max_total_bytes - report.downloaded_source_bytes) continue;
        report.downloaded_source_bytes += source.body.size();
        ++report.analyzed_source_files;

        const auto parsed = SourceCodeAnalyzer{}.analyze(file.path, file.language, source.body);
        report.code_analysis.functions += parsed.functions;
        report.code_analysis.classes += parsed.classes;
        report.code_analysis.structs += parsed.structs;
        report.code_analysis.enums += parsed.enums;
        report.code_analysis.namespaces += parsed.namespaces;
        report.code_analysis.declarations += parsed.declarations;
        report.code_analysis.definitions += parsed.definitions;
        report.code_analysis.unresolved_calls += parsed.unresolved_calls;
        report.code_analysis.symbols.insert(report.code_analysis.symbols.end(), parsed.symbols.begin(), parsed.symbols.end());
        report.code_analysis.calls.insert(report.code_analysis.calls.end(), parsed.calls.begin(), parsed.calls.end());
        report.code_analysis.type_references.insert(report.code_analysis.type_references.end(), parsed.type_references.begin(), parsed.type_references.end());
        report.code_analysis.diagnostics.insert(report.code_analysis.diagnostics.end(), parsed.diagnostics.begin(), parsed.diagnostics.end());

        std::size_t line_start = 0;
        while (line_start < source.body.size()) {
            const auto line_end = source.body.find('\n', line_start);
            const auto line = source.body.substr(line_start,
                line_end == std::string::npos ? std::string::npos : line_end - line_start);
            std::smatch match;
            if (std::regex_search(line, match, include_pattern)) {
                const auto requested = match[1].str();
                report.include_references.push_back(
                    {file.path, requested, resolve_include(file.path, requested, known_files)});
            }
            if (line_end == std::string::npos) break;
            line_start = line_end + 1;
        }
    }

    std::vector<ArchitectureFile> architecture_files;
    architecture_files.reserve(report.files.size());
    for (const auto& file : report.files) {
        std::string kind = "other";
        switch (file.kind) {
            case RepositoryFileKind::Source: kind = "source"; break;
            case RepositoryFileKind::Header: kind = "header"; break;
            case RepositoryFileKind::Documentation: kind = "documentation"; break;
            case RepositoryFileKind::Specification: kind = "specification"; break;
            case RepositoryFileKind::Manifest: kind = "manifest"; break;
            case RepositoryFileKind::Other: break;
        }
        architecture_files.push_back({file.path, std::move(kind),
            std::find(report.entry_points.begin(), report.entry_points.end(), file.path) != report.entry_points.end()});
    }
    std::vector<ArchitectureInclude> architecture_includes;
    architecture_includes.reserve(report.include_references.size());
    for (const auto& include : report.include_references)
        architecture_includes.push_back({include.from, include.resolved});
    report.architecture = ArchitectureAnalyzer{}.analyze(
        architecture_files, architecture_includes, report.code_analysis);
    report.semantic_architecture = SemanticArchitectureAnalyzer{}.analyze(
        report.architecture, report.code_analysis);
    report.code_intelligence = DeepCodeIntelligence{}.analyze(report.code_analysis);
    report.cross_language_intelligence = CrossLanguageIntelligence{}.analyze(report.code_analysis);

    if (report.tree_truncated)
        report.diagnostics.emplace_back("GitHub tree was truncated or exceeded the configured entry limit.");
    if (report.analyzed_source_files == 0)
        report.diagnostics.emplace_back("No source files were downloaded within the configured safety limits.");
    return report;
}

} // namespace nexcomp::research
