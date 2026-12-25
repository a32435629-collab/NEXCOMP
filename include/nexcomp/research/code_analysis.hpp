#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp::research {

enum class CodeSymbolKind { Function, Class, Struct, Enum, Interface, Namespace, TypeAlias };

struct CodeSymbol {
    std::string name;
    std::string file;
    std::string language;
    std::string kind;
    std::string signature;
    std::size_t line{};
    bool definition{false};
};

struct CodeCall {
    std::string file;
    std::string caller;
    std::string callee;
    std::size_t line{};
};

struct CodeTypeReference {
    std::string file;
    std::string type_name;
    std::size_t line{};
};

struct CodeAnalysisReport {
    std::vector<CodeSymbol> symbols;
    std::vector<CodeCall> calls;
    std::vector<CodeTypeReference> type_references;
    std::size_t functions{};
    std::size_t classes{};
    std::size_t structs{};
    std::size_t enums{};
    std::size_t namespaces{};
    std::size_t declarations{};
    std::size_t definitions{};
    std::size_t unresolved_calls{};
    std::vector<std::string> diagnostics;
};

class SourceCodeAnalyzer {
public:
    [[nodiscard]] CodeAnalysisReport analyze(
        const std::string& path,
        const std::string& language,
        const std::string& source) const;
};

} // namespace nexcomp::research
