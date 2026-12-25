#pragma once
#include <string>
namespace nexcomp {
struct ExtractedPage { std::string title, text; };
ExtractedPage extract_html(const std::string& html);
}
