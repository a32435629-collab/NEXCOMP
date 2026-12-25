#pragma once
#include <string>
#include <string_view>
namespace nexcomp::msvc {
struct Toolset { int visual_studio_year; int toolset_minor; int compiler_minor; std::string_view name; };
[[nodiscard]] const Toolset* find_toolset(std::string_view name) noexcept;
[[nodiscard]] bool linker_is_sufficient(const Toolset& linker, const Toolset& newest_input) noexcept;
[[nodiscard]] bool ltcg_compatible(const Toolset& compiler, const Toolset& linker) noexcept;
[[nodiscard]] std::string compatibility_report(std::string_view object_toolset, std::string_view library_toolset, std::string_view linker_toolset, bool uses_ltcg = false);
}