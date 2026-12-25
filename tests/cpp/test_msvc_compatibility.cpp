#include "nexcomp/msvc/compatibility.hpp"
#include <cassert>
#include <string>
int main() {
    using namespace nexcomp::msvc;
    const auto* v140=find_toolset("v140"); const auto* v143=find_toolset("v143"); const auto* v145=find_toolset("v145");
    assert(v140 && v143 && v145);
    assert(v140->visual_studio_year==2015 && v145->visual_studio_year==2026);
    assert(linker_is_sufficient(*v143,*v140));
    assert(!linker_is_sufficient(*v140,*v143));
    assert(ltcg_compatible(*v143,*v143) && !ltcg_compatible(*v140,*v143));
    assert(compatibility_report("v140","v142","v143").find("Linker requirement: PASS")!=std::string::npos);
    assert(compatibility_report("v140","v143","v140").find("Linker requirement: FAIL")!=std::string::npos);
    assert(compatibility_report("v140","v140","v143",true).find("LTCG requirement: FAIL")!=std::string::npos);
}