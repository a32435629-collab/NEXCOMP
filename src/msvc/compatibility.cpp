#include "nexcomp/msvc/compatibility.hpp"
#include <array>
#include <sstream>
namespace nexcomp::msvc {
namespace {
constexpr std::array<Toolset, 5> toolsets{{
    {2015, 0, 0, "v140"}, {2017, 1, 1, "v141"}, {2019, 2, 2, "v142"},
    {2022, 3, 3, "v143"}, {2026, 5, 50, "v145"}
}};
}
const Toolset* find_toolset(std::string_view name) noexcept {
    for (const auto& item : toolsets) if (item.name == name) return &item;
    return nullptr;
}
bool linker_is_sufficient(const Toolset& linker, const Toolset& newest_input) noexcept {
    return linker.compiler_minor >= newest_input.compiler_minor;
}
bool ltcg_compatible(const Toolset& compiler, const Toolset& linker) noexcept {
    return compiler.toolset_minor == linker.toolset_minor;
}
std::string compatibility_report(std::string_view object_name, std::string_view library_name,
                                 std::string_view linker_name, bool uses_ltcg) {
    const auto* object = find_toolset(object_name);
    const auto* library = find_toolset(library_name);
    const auto* linker = find_toolset(linker_name);
    if (!object || !library || !linker) return "Unknown toolset. Supported values: v140, v141, v142, v143, v145.";
    const Toolset& newest = object->compiler_minor >= library->compiler_minor ? *object : *library;
    const bool linker_ok = linker_is_sufficient(*linker, newest);
    const bool ltcg_ok = !uses_ltcg || (ltcg_compatible(*object, *linker) && ltcg_compatible(*library, *linker));
    std::ostringstream out;
    out << "Object: " << object->name << " (VS " << object->visual_studio_year << ")\n"
        << "Library: " << library->name << " (VS " << library->visual_studio_year << ")\n"
        << "Linker: " << linker->name << " (VS " << linker->visual_studio_year << ")\n"
        << "Runtime ABI family: v14.x\n"
        << "Linker requirement: " << (linker_ok ? "PASS" : "FAIL")
        << " - linker must be at least as new as the newest input compiler.\n"
        << "LTCG requirement: " << (ltcg_ok ? "PASS" : "FAIL")
        << (uses_ltcg ? " - /GL and /LTCG require matching toolset versions.\n" : " - no /GL or /LTCG input specified.\n");
    out << "Result: " << ((linker_ok && ltcg_ok) ? "compatible under selected v14.x assumptions." : "incompatible with selected linker/LTCG constraints.");
    return out.str();
}
}