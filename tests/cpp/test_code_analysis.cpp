#include "nexcomp/research/code_analysis.hpp"

#include <cassert>
#include <string>

int main() {
    using namespace nexcomp::research;
    const std::string cpp = R"cpp(
namespace demo {
struct Item { int value; };
class Engine {
public:
    int run(int x);
};
int Engine::run(int x) { return helper(x); }
int helper(int value) { return value + 1; }
}
)cpp";
    const auto report = SourceCodeAnalyzer{}.analyze("engine.cpp", "C++", cpp);
    assert(report.structs == 1);
    assert(report.classes == 1);
    assert(report.namespaces == 1);
    assert(report.functions >= 2);
    assert(report.definitions >= 2);
    assert(report.calls.size() >= 1);
    assert(!report.symbols.empty());

    const auto py = SourceCodeAnalyzer{}.analyze("app.py", "Python",
        "class Worker:\n    def execute(self, value):\n        return helper(value)\n");
    assert(py.classes == 1);
    assert(py.functions == 1);
    assert(py.calls.size() == 1);
    return 0;
}
