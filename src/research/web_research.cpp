#include "nexcomp/research/web_research.hpp"

#include "nexcomp/research/html_extractor.hpp"
#include "nexcomp/net/http_client.hpp"

#include <algorithm>
#include <cctype>
#include <deque>
#include <regex>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace nexcomp::research {
namespace {

struct UrlParts { std::string origin; std::string path; };

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

UrlParts split_url(const std::string& url) {
    const auto scheme_end = url.find("://");
    if (scheme_end == std::string::npos) throw std::invalid_argument("URL must be absolute HTTP(S)");
    const auto scheme = lower(url.substr(0, scheme_end));
    if (scheme != "http" && scheme != "https") throw std::invalid_argument("Only HTTP(S) URLs are allowed");
    const auto authority_start = scheme_end + 3;
    const auto path_start = url.find_first_of("/?#", authority_start);
    auto authority = url.substr(authority_start, path_start == std::string::npos ? std::string::npos : path_start - authority_start);
    if (authority.empty() || authority.find('@') != std::string::npos)
        throw std::invalid_argument("Invalid URL authority");
    auto origin = scheme + "://" + lower(authority);
    std::string path = path_start == std::string::npos ? "/" : url.substr(path_start);
    const auto fragment = path.find('#');
    if (fragment != std::string::npos) path.resize(fragment);
    const auto query = path.find('?');
    if (query != std::string::npos) path.resize(query);
    if (path.empty()) path = "/";
    return {std::move(origin), std::move(path)};
}

std::string normalize_path(std::string path) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= path.size()) {
        const auto end = path.find('/', start);
        const auto part = path.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (part == "..") { if (!parts.empty()) parts.pop_back(); }
        else if (!part.empty() && part != ".") parts.push_back(part);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    std::string result = "/";
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) result += "/";
        result += parts[i];
    }
    return result;
}

std::string resolve_url(const std::string& base, std::string href) {
    const auto first = href.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    href = href.substr(first);
    const auto last = href.find_last_not_of(" \t\r\n");
    href.resize(last + 1);
    if (href.empty() || href[0] == '#' || lower(href).rfind("javascript:", 0) == 0 ||
        lower(href).rfind("mailto:", 0) == 0 || lower(href).rfind("data:", 0) == 0)
        return {};
    const auto base_parts = split_url(base);
    if (href.rfind("http://", 0) == 0 || href.rfind("https://", 0) == 0) {
        auto p = split_url(href);
        return p.origin + normalize_path(p.path);
    }
    if (href.rfind("//", 0) == 0) return base_parts.origin.substr(0, base_parts.origin.find(':')) + ":" + href;
    if (href[0] == '/') return base_parts.origin + normalize_path(href);
    if (href[0] == '?') return base_parts.origin + base_parts.path + href.substr(0, href.find('#'));
    const auto slash = base_parts.path.rfind('/');
    const auto directory = slash == std::string::npos ? "/" : base_parts.path.substr(0, slash + 1);
    const auto query = href.find_first_of("?#");
    const auto relative_path = href.substr(0, query);
    return base_parts.origin + normalize_path(directory + relative_path);
}

std::vector<std::string> page_links(const std::string& html, std::size_t limit) {
    std::vector<std::string> links;
    std::unordered_set<std::string> seen;
    static const std::regex href(R"re(href\s*=\s*["']([^"']+)["'])re", std::regex::icase);
    for (std::sregex_iterator it(html.begin(), html.end(), href), end; it != end && links.size() < limit; ++it) {
        auto value = (*it)[1].str();
        if (seen.insert(value).second) links.push_back(std::move(value));
    }
    return links;
}

struct RobotsRule { bool allow{}; std::string path; };

std::vector<RobotsRule> parse_robots(const std::string& body) {
    std::vector<RobotsRule> rules;
    bool relevant = false;
    bool group_has_rule = false;
    std::size_t pos = 0;
    while (pos <= body.size()) {
        const auto end = body.find('\n', pos);
        auto line = body.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
        if (const auto comment = line.find('#'); comment != std::string::npos) line.resize(comment);
        const auto colon = line.find(':');
        if (colon != std::string::npos) {
            auto key = lower(line.substr(0, colon));
            auto value = line.substr(colon + 1);
            const auto first = value.find_first_not_of(" \t\r");
            value = first == std::string::npos ? "" : value.substr(first);
            if (key == "user-agent") {
                if (group_has_rule) { relevant = false; group_has_rule = false; }
                const auto agent = lower(value);
                if (agent == "*" || agent == "nexcomp") relevant = true;
            } else if (relevant && (key == "allow" || key == "disallow")) {
                group_has_rule = true;
                if (!value.empty()) rules.push_back({key == "allow", value});
            }
        }
        if (end == std::string::npos) break;
        pos = end + 1;
    }
    return rules;
}

bool allowed_by_robots(const std::string& path, const std::vector<RobotsRule>& rules) {
    const RobotsRule* best = nullptr;
    for (const auto& rule : rules) {
        if (path.rfind(rule.path, 0) == 0 &&
            (!best || rule.path.size() > best->path.size() ||
             (rule.path.size() == best->path.size() && rule.allow)))
            best = &rule;
    }
    return !best || best->allow;
}

} // namespace

WebResearchEngine::WebResearchEngine(KnowledgeBase& knowledge, Fetch fetch)
    : knowledge_(knowledge), fetch_(fetch ? std::move(fetch) : Fetch{[](const std::string& url) {
          return HttpClient{}.get(url);
      }}) {}

WebResearchReport WebResearchEngine::run(const std::vector<std::string>& seed_urls,
                                         const WebResearchOptions& options) const {
    if (options.max_pages == 0 || options.max_links_per_page == 0)
        throw std::invalid_argument("Crawler limits must be greater than zero");

    struct QueueItem { std::string url; std::string origin; std::size_t depth{}; };
    std::deque<QueueItem> queue;
    std::unordered_set<std::string> visited;
    std::unordered_map<std::string, std::vector<RobotsRule>> robots_cache;
    WebResearchReport report;

    for (const auto& seed : seed_urls) {
        const auto parts = split_url(seed);
        const auto url = parts.origin + normalize_path(parts.path);
        if (visited.insert(url).second) queue.push_back({url, parts.origin, 0});
    }

    while (!queue.empty() && report.items.size() < options.max_pages) {
        auto current = std::move(queue.front());
        queue.pop_front();
        WebResearchItem item{current.url, current.url, "FAILED", current.depth};
        try {
            if (options.obey_robots) {
                auto found = robots_cache.find(current.origin);
                if (found == robots_cache.end()) {
                    std::vector<RobotsRule> rules;
                    try {
                        const auto robots = fetch_(current.origin + "/robots.txt");
                        if (robots.status >= 200 && robots.status < 300) rules = parse_robots(robots.body);
                        else if (robots.status == 401 || robots.status == 403 || robots.status >= 500)
                            rules.push_back({false, "/"});
                    } catch (...) {
                        rules.push_back({false, "/"});
                    }
                    found = robots_cache.emplace(current.origin, std::move(rules)).first;
                }
                if (!allowed_by_robots(split_url(current.url).path, found->second)) {
                    item.status = "BLOCKED_ROBOTS";
                    ++report.blocked;
                    report.items.push_back(std::move(item));
                    continue;
                }
            }

            const auto response = fetch_(current.url);
            if (response.status < 200 || response.status >= 300)
                throw std::runtime_error("HTTP status " + std::to_string(response.status));
            const auto page = extract_html(response.body);
            item.title = page.title.empty() ? current.url : page.title;
            if (page.text.size() < 200) {
                item.status = "SKIPPED_SHORT";
                ++report.skipped;
            } else if (knowledge_.save(current.url, item.title, page.text)) {
                item.status = "INDEXED";
                ++report.indexed;
            } else {
                item.status = "UNCHANGED";
                ++report.skipped;
            }

            if (current.depth < options.max_depth) {
                for (const auto& href : page_links(response.body, options.max_links_per_page)) {
                    try {
                        const auto resolved = resolve_url(current.url, href);
                        if (resolved.empty()) continue;
                        const auto parts = split_url(resolved);
                        const auto canonical = parts.origin + normalize_path(parts.path);
                        if (parts.origin == current.origin && visited.insert(canonical).second)
                            queue.push_back({canonical, current.origin, current.depth + 1});
                    } catch (const std::exception&) {
                        // Invalid and out-of-scope links are ignored.
                    }
                }
            }
        } catch (const std::exception&) {
            item.status = "FAILED";
            ++report.failed;
        }
        report.items.push_back(std::move(item));
    }
    return report;
}

} // namespace nexcomp::research
