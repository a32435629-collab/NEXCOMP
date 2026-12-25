#include "nexcomp/research/code_analysis.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace nexcomp::research {
namespace {
struct Token { std::string text; std::size_t line{}; };

bool ident_start(unsigned char c) { return std::isalpha(c) || c == '_' || c >= 0x80; }
bool ident_char(unsigned char c) { return std::isalnum(c) || c == '_' || c >= 0x80; }

std::vector<Token> lex(const std::string& s) {
    std::vector<Token> out;
    std::size_t i = 0, line = 1;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '\n') { ++line; ++i; continue; }
        if (std::isspace(c)) { ++i; continue; }
        if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '/') {
            i += 2; while (i < s.size() && s[i] != '\n') ++i; continue;
        }
        if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '*') {
            i += 2;
            while (i + 1 < s.size() && !(s[i] == '*' && s[i + 1] == '/')) {
                if (s[i] == '\n') ++line;
                ++i;
            }
            i = std::min(s.size(), i + 2); continue;
        }
        if (s[i] == '"' || s[i] == '\'') {
            const char quote = s[i++];
            while (i < s.size()) {
                if (s[i] == '\n') ++line;
                if (s[i] == '\\' && i + 1 < s.size()) { i += 2; continue; }
                if (s[i++] == quote) break;
            }
            out.push_back({"<literal>", line}); continue;
        }
        if (ident_start(c)) {
            const auto start = i++;
            while (i < s.size() && ident_char(static_cast<unsigned char>(s[i]))) ++i;
            out.push_back({s.substr(start, i - start), line}); continue;
        }
        out.push_back({std::string(1, s[i]), line});
        ++i;
    }
    return out;
}

bool control_word(const std::string& s) {
    static const std::unordered_set<std::string> words = {
        "if","for","while","switch","catch","sizeof","alignof","decltype",
        "return","throw","new","delete","static_assert","requires"
    };
    return words.contains(s);
}

std::string joined(const std::vector<Token>& t, std::size_t a, std::size_t b) {
    std::string out;
    for (std::size_t i = a; i < b && i < t.size(); ++i) {
        if (!out.empty()) out += ' ';
        out += t[i].text;
    }
    return out;
}
} // namespace

CodeAnalysisReport SourceCodeAnalyzer::analyze(
    const std::string& path, const std::string& language, const std::string& source) const {
    CodeAnalysisReport report;
    if (source.empty()) return report;
    const auto t = lex(source);
    std::set<std::string> known_types;
    std::unordered_set<std::size_t> declaration_parens;

    const bool python = language == "Python";
    const bool rust = language == "Rust";
    const bool go = language == "Go";
    const bool c_family = language == "C" || language == "C/C++" ||
        language == "C++" || language == "C#" || language == "Java" ||
        language == "JavaScript" || language == "TypeScript" ||
        language == "Objective-C" || language == "Objective-C++" ||
        language == "LZL" || language == "Kotlin" || language == "Swift" ||
        language == "PHP" || language == "Zig";

    auto add_symbol = [&](std::string name, std::string kind, std::size_t at,
                          std::size_t end, bool definition) {
        if (name.empty()) return;
        CodeSymbol symbol;
        symbol.name = std::move(name); symbol.file = path; symbol.language = language;
        symbol.kind = std::move(kind); symbol.line = t[at].line;
        symbol.signature = joined(t, at > 8 ? at - 8 : 0, std::min(t.size(), end + 1));
        symbol.definition = definition;
        report.symbols.push_back(std::move(symbol));
        if (report.symbols.back().kind == "function") {
            ++report.functions;
            if (definition) ++report.definitions; else ++report.declarations;
        } else if (report.symbols.back().kind == "class" ||
                   report.symbols.back().kind == "interface") ++report.classes;
        else if (report.symbols.back().kind == "struct") ++report.structs;
        else if (report.symbols.back().kind == "enum") ++report.enums;
        else if (report.symbols.back().kind == "namespace" ||
                 report.symbols.back().kind == "module") ++report.namespaces;
    };

    for (std::size_t i = 0; i + 1 < t.size(); ++i) {
        const auto& word = t[i].text;
        std::string kind;
        if (word == "class" || word == "interface" || word == "struct" ||
            word == "enum" || word == "namespace" || word == "trait" ||
            word == "mod" || word == "module") {
            if (ident_start(static_cast<unsigned char>(t[i + 1].text.empty() ? 0 : t[i + 1].text[0]))) {
                if (word == "class" || word == "interface") kind = word;
                else if (word == "struct") kind = "struct";
                else if (word == "enum") kind = "enum";
                else kind = "namespace";
                known_types.insert(t[i + 1].text);
                add_symbol(t[i + 1].text, kind, i, i + 1, true);
            }
        } else if (word == "typedef" || word == "using" || word == "type") {
            std::size_t j = i + 1;
            while (j < t.size() && t[j].text != ";" && t[j].text != "=" && j < i + 16) ++j;
            if (j > i + 1 && j < t.size()) {
                const auto name = t[j - 1].text;
                if (!name.empty() && ident_start(static_cast<unsigned char>(name[0]))) {
                    known_types.insert(name);
                    add_symbol(name, "type_alias", i, j, false);
                }
            }
        }
        if (python && word == "def" &&
            ident_start(static_cast<unsigned char>(t[i + 1].text.empty() ? 0 : t[i + 1].text[0]))) {
            add_symbol(t[i + 1].text, "function", i, i + 1, true);
            // A Python def signature is a declaration, not a call expression.
            // Exclude its parameter list from the generic call-reference pass.
            if (i + 2 < t.size() && t[i + 2].text == "(")
                declaration_parens.insert(i + 2);
        }
        if (rust && word == "fn" &&
            ident_start(static_cast<unsigned char>(t[i + 1].text.empty() ? 0 : t[i + 1].text[0]))) {
            add_symbol(t[i + 1].text, "function", i, i + 1, true);
        }
        if (go && word == "func" &&
            ident_start(static_cast<unsigned char>(t[i + 1].text.empty() ? 0 : t[i + 1].text[0]))) {
            add_symbol(t[i + 1].text, "function", i, i + 1, true);
        }
    }

    if (c_family || rust || go) {
        for (std::size_t i = 1; i + 1 < t.size(); ++i) {
            if (t[i].text != "(" || !ident_start(static_cast<unsigned char>(t[i - 1].text.empty() ? 0 : t[i - 1].text[0])))
                continue;
            const auto& name = t[i - 1].text;
            if (control_word(name) || t[i - 1].text == "return") continue;
            std::size_t depth = 1, close = i + 1;
            for (; close < t.size() && depth; ++close) {
                if (t[close].text == "(") ++depth;
                else if (t[close].text == ")") --depth;
            }
            if (depth != 0) continue;
            const auto after = close;
            bool declaration = false, definition = false;
            std::size_t k = after;
            while (k < t.size() && (t[k].text == "const" || t[k].text == "noexcept" ||
                   t[k].text == "override" || t[k].text == "final" || t[k].text == "->" ||
                   t[k].text == "&" || t[k].text == "*" || t[k].text == "&&")) ++k;
            if (k < t.size() && (t[k].text == "{" || t[k].text == ";")) {
                declaration = true; definition = t[k].text == "{";
            }
            if (declaration && i >= 2 && t[i - 2].text != "." &&
                t[i - 2].text != "->" && t[i - 2].text != "return" && t[i - 2].text != "=" && t[i - 2].text != "throw" && t[i - 2].text != "new") {
                add_symbol(name, "function", i - 1, std::min(k, t.size() - 1), definition);
                declaration_parens.insert(i);
            }
        }
    }

    std::unordered_set<std::string> declared;
    for (const auto& s : report.symbols) declared.insert(s.name);
    for (std::size_t i = 1; i + 1 < t.size(); ++i) {
        if (t[i].text == "(" && ident_start(static_cast<unsigned char>(t[i - 1].text.empty() ? 0 : t[i - 1].text[0])) &&
            !control_word(t[i - 1].text) && !declaration_parens.contains(i)) {
            const auto& prev = t[i - 1].text;
            if (prev == "if" || prev == "for" || prev == "while" || prev == "switch") continue;
            report.calls.push_back({path, {}, prev, t[i - 1].line});
            if (!declared.contains(prev)) ++report.unresolved_calls;
        }
        if (known_types.contains(t[i].text) && i > 0)
            report.type_references.push_back({path, t[i].text, t[i].line});
    }
    if (!c_family && !python && !rust && !go)
        report.diagnostics.emplace_back("Language parser is not available; lexical symbol extraction only.");
    return report;
}

} // namespace nexcomp::research
