#include "nexcomp/research/language_knowledge.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace nexcomp::research {
namespace {

std::string normalize(std::string value) {
    std::string out;
    out.reserve(value.size());
    for (unsigned char c : value)
        if (std::isalnum(c) || c == '+' || c == '#')\n            out.push_back(static_cast<char>(std::tolower(c)));
    return out;
}

LanguageConstruct item(std::string category, std::string description) {
    return {std::move(category), std::move(description)};
}

const std::vector<LanguageProfile>& catalog() {
    static const std::vector<LanguageProfile> data{
        {"cpp", "C++", {"c++", "cpp", "cplusplus"},
         "multi-paradigm: procedural, object-oriented, generic and functional",
         "static, strong, nominal with templates and compile-time constraints",
         "manual and RAII-based deterministic resource management; value, reference and smart-pointer ownership",
         "ahead-of-time native compilation; implementations commonly use LLVM or platform toolchains",
         {".cpp", ".cc", ".cxx", ".hpp", ".h", ".hh"},
         {item("types", "built-in, class, enum, union, template and concept types"),
          item("functions", "free functions, member functions, overloads, lambdas and function templates"),
          item("control flow", "if, switch, for, range-for, while, do-while, break and continue"),
          item("modules", "header inclusion and C++20 named modules"),
          item("errors", "exceptions, error codes and expected-like result types"),
          item("memory", "automatic storage, dynamic allocation, RAII and smart pointers")},
         {"https://en.cppreference.com/w/cpp", "https://learn.microsoft.com/en-us/cpp/"}},

        {"c", "C", {"c", "ansi c", "iso c"},
         "procedural, structured and low-level",
         "static, weak-to-moderate compile-time checking, nominal aggregate types",
         "manual allocation and explicit resource management",
         "ahead-of-time native compilation to object code",
         {".c", ".h"},
         {item("types", "integer, floating, pointer, array, struct, union and enum types"),
          item("functions", "functions, function pointers and variadic functions"),
          item("control flow", "if, switch, for, while, do-while, goto and labels"),
          item("modules", "translation units and header inclusion"),
          item("errors", "return codes, errno and implementation-defined error facilities")},
         {"https://en.cppreference.com/w/c", "https://www.open-std.org/jtc1/sc22/wg14/"}},

        {"csharp", "C#", {"c#", "csharp", "cs"},
         "multi-paradigm managed object-oriented language",
         "static, strong, nominal, generic and nullable-aware",
         "garbage-collected managed memory with deterministic disposal patterns",
         "compiled to .NET intermediate language and executed by the CLR",
         {".cs"},
         {item("types", "classes, structs, records, interfaces, enums, generics and delegates"),
          item("functions", "methods, local functions, lambdas and extension methods"),
          item("control flow", "if, switch, for, foreach, while, do, break and continue"),
          item("modules", "namespaces, assemblies and projects"),
          item("errors", "exceptions, nullable types and result-pattern APIs"),
          item("async", "async/await and task-based asynchronous execution")},
         {"https://learn.microsoft.com/en-us/dotnet/csharp/"}},

        {"java", "Java", {"java"},
         "class-based object-oriented with functional features",
         "static, strong, nominal and generic with type erasure",
         "garbage-collected JVM-managed memory",
         "compiled to JVM bytecode and executed by a JVM",
         {".java"},
         {item("types", "classes, interfaces, records, enums, generics and primitive types"),
          item("functions", "methods, constructors, lambdas and method references"),
          item("control flow", "if, switch, for, enhanced-for, while and do-while"),
          item("modules", "packages, modules and JAR artifacts"),
          item("errors", "checked and unchecked exceptions"),
          item("concurrency", "threads, executors, synchronization and virtual threads")},
         {"https://dev.java/learn/", "https://docs.oracle.com/en/java/"}},

        {"python", "Python", {"python", "py"},
         "multi-paradigm, object-oriented, procedural and functional",
         "dynamic, strong, gradual annotations",
         "automatic memory management with reference counting and cyclic garbage collection in CPython",
         "typically interpreted by a Python implementation using bytecode",
         {".py", ".pyi"},
         {item("types", "built-in objects, classes, protocols, generics and type annotations"),
          item("functions", "def, async def, closures, decorators and generators"),
          item("control flow", "if, match, for, while, break, continue and context managers"),
          item("modules", "modules, packages and import system"),
          item("errors", "exceptions and context-manager cleanup"),
          item("async", "async/await, coroutines and asynchronous iterators")},
         {"https://docs.python.org/3/"}},

        {"rust", "Rust", {"rust", "rs"},
         "multi-paradigm systems programming with functional influences",
         "static, strong, nominal, algebraic data types and traits",
         "ownership, borrowing and lifetimes; memory safety without a tracing GC",
         "ahead-of-time native compilation through rustc/LLVM",
         {".rs"},
         {item("types", "structs, enums, tuples, traits, generics and type aliases"),
          item("functions", "functions, methods, closures and trait methods"),
          item("control flow", "if, match, loop, while, for, break and continue"),
          item("modules", "modules, crates and Cargo packages"),
          item("errors", "Result, Option, ?, panic and explicit error types"),
          item("memory", "ownership, borrowing, references and lifetimes")},
         {"https://doc.rust-lang.org/book/", "https://doc.rust-lang.org/reference/"}},

        {"go", "Go", {"go", "golang"},
         "procedural and concurrent with interface-oriented composition",
         "static, strong, structural interfaces",
         "garbage-collected runtime with explicit pointers and value semantics",
         "compiled to native machine code",
         {".go"},
         {item("types", "structs, interfaces, arrays, slices, maps and type parameters"),
          item("functions", "functions, methods, closures and multiple return values"),
          item("control flow", "if, switch, for, range, break and continue"),
          item("modules", "packages and Go modules"),
          item("errors", "explicit error values and panic/recover"),
          item("concurrency", "goroutines, channels, select and synchronization primitives")},
         {"https://go.dev/doc/", "https://go.dev/ref/spec"}},

        {"javascript", "JavaScript", {"javascript", "js", "ecmascript"},
         "multi-paradigm prototype-based scripting language",
         "dynamic, weakly coercive, prototype-based",
         "automatic garbage collection",
         "executed by JavaScript engines, commonly JIT-compiled",
         {".js", ".mjs", ".cjs"},
         {item("types", "primitive values, objects, functions, symbols and BigInt"),
          item("functions", "declarations, expressions, arrows, generators and async functions"),
          item("control flow", "if, switch, for, for-in, for-of, while and do-while"),
          item("modules", "ECMAScript modules and CommonJS in compatible runtimes"),
          item("errors", "throw, try/catch/finally and Promise rejection"),
          item("async", "Promises, async/await and event-loop tasks")},
         {"https://developer.mozilla.org/en-US/docs/Web/JavaScript", "https://tc39.es/ecma262/"}},

        {"typescript", "TypeScript", {"typescript", "ts"},
         "multi-paradigm JavaScript superset",
         "static structural type system erased during compilation",
         "inherits JavaScript runtime memory management",
         "transpiled to JavaScript and executed by a JavaScript runtime",
         {".ts", ".tsx"},
         {item("types", "interfaces, type aliases, unions, intersections, generics and enums"),
          item("functions", "typed functions, overload signatures, generics and callbacks"),
          item("control flow", "JavaScript control flow with static narrowing"),
          item("modules", "ECMAScript modules and declaration files"),
          item("errors", "JavaScript exceptions plus compile-time diagnostics"),
          item("typesystem", "structural assignability, inference and control-flow analysis")},
         {"https://www.typescriptlang.org/docs/"}},

        {"kotlin", "Kotlin", {"kotlin", "kt"},
         "multi-paradigm object-oriented and functional",
         "static, strong, nullable-aware with inference and generics",
         "JVM garbage collection or platform-specific memory management",
         "JVM bytecode, JavaScript, Native or WebAssembly depending on target",
         {".kt", ".kts"},
         {item("types", "classes, data classes, objects, interfaces, sealed and generic types"),
          item("functions", "functions, extension functions, lambdas and higher-order functions"),
          item("control flow", "if, when, for, while, break and continue"),
          item("modules", "packages, Gradle modules and multiplatform source sets"),
          item("errors", "exceptions, nullable types and Result"),
          item("async", "coroutines and structured concurrency via libraries")},
         {"https://kotlinlang.org/docs/home.html"}},

        {"swift", "Swift", {"swift"},
         "multi-paradigm protocol-oriented, object-oriented and functional",
         "static, strong, nominal with protocol-oriented generics",
         "ARC reference management plus value semantics",
         "compiled to native code or supported platform intermediate targets",
         {".swift"},
         {item("types", "structs, classes, enums, protocols, tuples and generics"),
          item("functions", "functions, methods, closures and subscripts"),
          item("control flow", "if, guard, switch, for-in, while and repeat-while"),
          item("modules", "modules, packages and Swift Package Manager"),
          item("errors", "throws, do/catch, Result and optionals"),
          item("concurrency", "async/await, actors and structured concurrency")},
         {"https://docs.swift.org/swift-book/documentation/the-swift-programming-language/"}},

        {"zig", "Zig", {"zig"},
         "imperative systems programming",
         "static, strong, explicit comptime evaluation",
         "manual allocation with allocator passing and explicit lifetime control",
         "ahead-of-time native compilation",
         {".zig"},
         {item("types", "structs, enums, unions, optionals, error unions and comptime types"),
          item("functions", "functions, generic-like comptime parameters and function pointers"),
          item("control flow", "if, switch, for, while, break and continue"),
          item("modules", "source-file imports and build.zig projects"),
          item("errors", "error sets, error unions and try/catch"),
          item("memory", "explicit allocators and deterministic deallocation")},
         {"https://ziglang.org/documentation/"}}
    };
    return data;
}

} // namespace

std::vector<LanguageProfile> LanguageKnowledgeEngine::languages() const {
    return catalog();
}

bool LanguageKnowledgeEngine::resolve(const std::string& name, LanguageProfile& profile) const {
    const auto key = normalize(name);
    if (key.empty()) return false;
    for (const auto& candidate : catalog()) {
        if (normalize(candidate.id) == key || normalize(candidate.name) == key) {
            profile = candidate;
            return true;
        }
        for (const auto& alias : candidate.aliases) {
            if (normalize(alias) == key) {
                profile = candidate;
                return true;
            }
        }
    }
    return false;
}

LanguageStudyReport LanguageKnowledgeEngine::study(
    KnowledgeBase& knowledge, const std::string& language, WebResearchEngine::Fetch fetch) const {
    LanguageStudyReport report;
    if (!resolve(language, report.profile)) {
        report.diagnostics.emplace_back("Language is not in the curated catalog.");
        return report;
    }
    report.recognized = true;
    WebResearchOptions options;
    options.max_pages = 8;
    options.max_depth = 1;
    options.max_links_per_page = 16;
    report.research = WebResearchEngine(knowledge, std::move(fetch)).run(
        report.profile.official_sources, options);
    if (report.research.indexed == 0 && report.research.skipped == 0)
        report.diagnostics.emplace_back(
            "No new documentation pages were indexed; check network access or inspect existing indexed sources.");
    report.diagnostics.emplace_back(
        "The language profile is a curated baseline. Retrieved documentation remains source-backed material and is not treated as verified truth automatically.");
    return report;
}

} // namespace nexcomp::research
