#include "nexcomp/research/html_extractor.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>
#include <utility>

namespace nexcomp {
namespace {

std::string lower_ascii(std::string_view value) {
    std::string result(value);
    std::transform(result.begin(), result.end(), result.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

void append_utf8(std::string& out, unsigned long cp) {
    if (cp <= 0x7f) out.push_back(static_cast<char>(cp));
    else if (cp <= 0x7ff) {
        out.push_back(static_cast<char>(0xc0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    } else if (cp <= 0xffff && (cp < 0xd800 || cp > 0xdfff)) {
        out.push_back(static_cast<char>(0xe0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    } else if (cp <= 0x10ffff) {
        out.push_back(static_cast<char>(0xf0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    }
}

std::string decode_entities(std::string_view input) {
    std::string out;
    out.reserve(input.size());
    for (std::size_t i = 0; i < input.size();) {
        if (input[i] != '&') {
            out.push_back(input[i++]);
            continue;
        }
        const auto end = input.find(';', i + 1);
        if (end == std::string_view::npos || end - i > 12) {
            out.push_back(input[i++]);
            continue;
        }
        const auto entity = input.substr(i + 1, end - i - 1);
        if (entity == "amp") out.push_back('&');
        else if (entity == "lt") out.push_back('<');
        else if (entity == "gt") out.push_back('>');
        else if (entity == "quot") out.push_back('"');
        else if (entity == "apos" || entity == "#39") out.push_back('\'');
        else if (entity == "nbsp") out.push_back(' ');
        else if (!entity.empty() && entity.front() == '#') {
            try {
                const bool hex = entity.size() > 1 && (entity[1] == 'x' || entity[1] == 'X');
                const auto digits = entity.substr(hex ? 2 : 1);
                append_utf8(out, std::stoul(std::string(digits), nullptr, hex ? 16 : 10));
            } catch (...) {
                out.append(input.substr(i, end - i + 1));
            }
        } else out.append(input.substr(i, end - i + 1));
        i = end + 1;
    }
    return out;
}

bool block_tag(std::string_view name) {
    static constexpr std::string_view tags[] = {
        "address", "article", "blockquote", "br", "dd", "div", "dl", "dt",
        "figcaption", "figure", "h1", "h2", "h3", "h4", "h5", "h6", "hr",
        "li", "ol", "p", "pre", "section", "table", "td", "th", "tr", "ul"
    };
    return std::find(std::begin(tags), std::end(tags), name) != std::end(tags);
}

bool ignored_tag(std::string_view name, std::string_view attributes) {
    if (name == "head" || name == "script" || name == "style" ||
        name == "noscript" || name == "svg" || name == "nav" ||
        name == "header" || name == "footer" || name == "aside" ||
        name == "form" || name == "template") return true;

    const auto attrs = lower_ascii(attributes);
    return attrs.find("aria-hidden=\"true\"") != std::string::npos ||
           attrs.find("role=\"navigation\"") != std::string::npos ||
           attrs.find("role='navigation'") != std::string::npos ||
           attrs.find("class=\"sidebar") != std::string::npos ||
           attrs.find("class=\"breadcrumb") != std::string::npos;
}

std::string normalize(std::string_view input) {
    std::string out;
    bool pending_space = false;
    bool pending_line = false;
    for (unsigned char ch : input) {
        if (ch == '\r' || ch == '\n') {
            pending_space = false;
            pending_line = true;
            continue;
        }
        if (std::isspace(ch)) {
            pending_space = true;
            continue;
        }
        if (pending_line) {
            while (!out.empty() && out.back() == ' ') out.pop_back();
            if (!out.empty() && out.back() != '\n') out.push_back('\n');
            pending_line = false;
        } else if (pending_space && !out.empty() && out.back() != '\n') {
            out.push_back(' ');
        }
        pending_space = false;
        out.push_back(static_cast<char>(ch));
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '\n')) out.pop_back();
    return out;
}

std::string visible_text(std::string_view html) {
    std::string out;
    std::size_t pos = 0;
    while (pos < html.size()) {
        if (html.substr(pos, 4) == "<!--") {
            const auto end = html.find("-->", pos + 4);
            pos = end == std::string_view::npos ? html.size() : end + 3;
            continue;
        }
        if (html[pos] != '<') {
            const auto end = html.find('<', pos);
            const auto count = (end == std::string_view::npos ? html.size() : end) - pos;
            out += decode_entities(html.substr(pos, count));
            pos += count;
            continue;
        }
        const auto end = html.find('>', pos + 1);
        if (end == std::string_view::npos) {
            out.push_back('<');
            ++pos;
            continue;
        }
        auto tag = html.substr(pos + 1, end - pos - 1);
        std::size_t name_start = 0;
        while (name_start < tag.size() && std::isspace(static_cast<unsigned char>(tag[name_start])))
            ++name_start;
        const bool closing = name_start < tag.size() && tag[name_start] == '/';
        if (closing) ++name_start;
        std::size_t name_end = name_start;
        while (name_end < tag.size()) {
            const auto ch = static_cast<unsigned char>(tag[name_end]);
            if (!std::isalnum(ch) && ch != '-' && ch != ':') break;
            ++name_end;
        }
        if (name_end == name_start) {
            pos = end + 1;
            continue;
        }
        const auto name = lower_ascii(tag.substr(name_start, name_end - name_start));
        if (!closing && ignored_tag(name, tag.substr(name_end))) {
            const auto close_token = "</" + name;
            const auto lower_html = lower_ascii(html);
            const auto close_start = lower_html.find(close_token, end + 1);
            if (close_start == std::string::npos) {
                pos = html.size();
                continue;
            }
            const auto close_end = html.find('>', close_start);
            pos = close_end == std::string_view::npos ? html.size() : close_end + 1;
            continue;
        }
        if (block_tag(name)) out.push_back('\n');
        pos = end + 1;
    }
    return normalize(out);
}

std::string title_text(std::string_view html) {
    const auto lowered = lower_ascii(html);
    const auto start = lowered.find("<title");
    if (start == std::string::npos) return {};
    const auto content = html.find('>', start);
    if (content == std::string_view::npos) return {};
    const auto end = lowered.find("</title", content + 1);
    if (end == std::string::npos) return {};
    return visible_text(html.substr(content + 1, end - content - 1));
}

} // namespace

ExtractedPage extract_html(const std::string& html) {
    ExtractedPage page;
    page.title = title_text(html);
    page.text = visible_text(html);
    return page;
}

} // namespace
