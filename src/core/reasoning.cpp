#include "nexcomp/core/reasoning.hpp"

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace nexcomp {
namespace {

std::uint32_t next_codepoint(std::string_view text, std::size_t& offset) {
    const auto first = static_cast<unsigned char>(text[offset++]);
    if (first < 0x80) return first;

    unsigned count = 0;
    std::uint32_t value = 0;
    if ((first & 0xE0) == 0xC0) { count = 1; value = first & 0x1F; }
    else if ((first & 0xF0) == 0xE0) { count = 2; value = first & 0x0F; }
    else if ((first & 0xF8) == 0xF0) { count = 3; value = first & 0x07; }
    else return first;

    if (offset + count > text.size()) return first;
    for (unsigned i = 0; i < count; ++i) {
        const auto ch = static_cast<unsigned char>(text[offset]);
        if ((ch & 0xC0) != 0x80) return first;
        ++offset;
        value = (value << 6) | (ch & 0x3F);
    }
    return value;
}

void append_utf8(std::string& out, std::uint32_t cp) {
    if (cp <= 0x7F) out.push_back(static_cast<char>(cp));
    else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

std::uint32_t lower_codepoint(std::uint32_t cp) {
    if (cp >= 'A' && cp <= 'Z') return cp + 32;
    if (cp >= 0x0410 && cp <= 0x042F) return cp + 32;
    if (cp == 0x0401) return 0x0451; // Ё -> ё
    if (cp >= 0x00C0 && cp <= 0x00DE && cp != 0x00D7) return cp + 32;
    return cp;
}

bool is_word_codepoint(std::uint32_t cp) {
    return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
           (cp >= '0' && cp <= '9') || cp == '_' ||
           (cp >= 0x00C0 && cp <= 0x02AF) ||
           (cp >= 0x0370 && cp <= 0x052F) ||
           (cp >= 0x1E00 && cp <= 0x1EFF);
}

const std::unordered_set<std::string>& stop_words() {
    static const std::unordered_set<std::string> words{
        "the","and","for","are","was","were","with","that","this","from","what",
        "when","where","how","why","does","did","has","have","had","into","between",
        "можно","какой","какая","какие","какое","что","это","как","для","или","при",
        "над","под","есть","быть","про","где","когда","чем","его","ее","их","этот",
        "эта","эти","так","же","не","на","в","во","к","ко","с","со","по","из","от",
        "до","а","но","и","ли","у","о","об","за","без"
    };
    return words;
}

std::vector<std::string> terms_of(std::string_view text) {
    std::vector<std::string> terms;
    std::unordered_set<std::string> seen;
    std::string current;

    auto flush = [&] {
        if (current.size() > 1 && !stop_words().contains(current) &&
            seen.insert(current).second) {
            terms.push_back(current);
        }
        current.clear();
    };

    std::size_t offset = 0;
    while (offset < text.size()) {
        const auto cp = lower_codepoint(next_codepoint(text, offset));
        if (is_word_codepoint(cp)) append_utf8(current, cp);
        else flush();
    }
    flush();
    if (terms.size() > 20) terms.resize(20);
    return terms;
}

std::string make_fts_query(const std::vector<std::string>& terms) {
    std::string query;
    for (const auto& term : terms) {
        if (!query.empty()) query += " OR ";
        query += '"' + term + '"';
    }
    return query;
}

std::unordered_set<std::string> term_set(std::string_view text) {
    const auto terms = terms_of(text);
    return {terms.begin(), terms.end()};
}

struct Passage {
    const Document* document{};
    std::string text;
    std::vector<std::string> matched;
    double score{};
};

std::vector<std::string> split_passages(const std::string& body) {
    std::vector<std::string> result;
    std::string current;
    for (char ch : body) {
        current.push_back(ch);
        if (ch == '.' || ch == '!' || ch == '?' || ch == '\n') {
            if (current.find_first_not_of(" \t\r\n") != std::string::npos)
                result.push_back(std::move(current));
            current.clear();
        }
    }
    if (current.find_first_not_of(" \t\r\n") != std::string::npos)
        result.push_back(std::move(current));
    return result;
}

std::vector<Passage> rank_passages(const std::vector<Document>& documents,
                                   const std::vector<std::string>& query_terms) {
    std::vector<Passage> passages;
    const double minimum_coverage = query_terms.size() >= 3 ? 0.34 : 0.25;

    for (const auto& document : documents) {
        const auto title_terms = term_set(document.title);
        for (auto& text : split_passages(document.body)) {
            const auto words = term_set(text);
            std::vector<std::string> matched;
            std::size_t title_matches = 0;
            for (const auto& term : query_terms) {
                if (words.contains(term)) matched.push_back(term);
                if (title_terms.contains(term)) ++title_matches;
            }

            const double coverage = static_cast<double>(matched.size()) /
                                    static_cast<double>(query_terms.size());
            if (coverage < minimum_coverage) continue;

            const double title_coverage = static_cast<double>(title_matches) /
                                          static_cast<double>(query_terms.size());
            const double density = static_cast<double>(matched.size()) /
                                   static_cast<double>(std::max<std::size_t>(words.size(), 1));
            const double score = coverage * 0.78 + title_coverage * 0.17 +
                                 std::min(density, 0.20) * 0.25;

            if (text.size() > 1100) text.resize(1100);
            passages.push_back({&document, std::move(text), std::move(matched), score});
        }
    }

    std::stable_sort(passages.begin(), passages.end(),
        [](const Passage& a, const Passage& b) { return a.score > b.score; });

    // Avoid flooding the answer with several fragments from one page.
    std::vector<Passage> diverse;
    std::unordered_set<int> used_documents;
    std::unordered_set<std::string> used_passages;
    for (auto& passage : passages) {
        if (used_passages.insert(passage.text).second &&
            std::count_if(diverse.begin(), diverse.end(), [&](const Passage& item) {
                return item.document->id == passage.document->id;
            }) < 2) {
            used_documents.insert(passage.document->id);
            diverse.push_back(std::move(passage));
        }
        if (diverse.size() == 6) break;
    }
    return diverse;
}

} // namespace

ReasoningResult ReasoningCore::think(const KnowledgeBase& knowledge,
                                    const std::string& question) const {
    ReasoningResult result;
    const auto query_terms = terms_of(question);
    if (query_terms.empty()) {
        result.response = "Не удалось выделить слова запроса. Укажи конкретные термины или названия технологий.";
        return result;
    }

    std::vector<Document> candidates;
    try {
        candidates = knowledge.search(make_fts_query(query_terms), 16);
    } catch (...) {
        try {
            candidates = knowledge.search('"' + query_terms.front() + '"', 16);
        } catch (...) {
            candidates.clear();
        }
    }

    if (candidates.empty()) {
        result.response =
            "В локальной базе нет материалов, совпадающих с запросом. "
            "Добавь документацию командой study <url> или запусти research msvc. "
            "Ответ без источников не сформирован.";
        return result;
    }

    const auto passages = rank_passages(candidates, query_terms);
    if (passages.empty()) {
        result.response =
            "Поиск нашёл документы, но ни один фрагмент не прошёл порог релевантности. "
            "Это предотвращает выдачу случайного совпадения за ответ. "
            "Попробуй уточнить запрос или добавить более подходящие источники.";
        return result;
    }

    std::unordered_set<std::string> covered_terms;
    std::unordered_set<int> source_ids;
    for (const auto& passage : passages) {
        source_ids.insert(passage.document->id);
        covered_terms.insert(passage.matched.begin(), passage.matched.end());
        result.sources.push_back(*passage.document);
    }

    std::ostringstream answer;
    answer << "Анализ локальной базы\n"
           << "Кандидатов поиска: " << candidates.size() << '\n'
           << "Релевантных фрагментов: " << passages.size() << '\n'
           << "Независимых документов: " << source_ids.size() << '\n'
           << "Покрытие терминов запроса: " << covered_terms.size()
           << '/' << query_terms.size() << "\n\n"
           << "Подтверждающие фрагменты (отсортированы по совпадению с запросом):\n";

    for (std::size_t i = 0; i < passages.size(); ++i) {
        const auto& passage = passages[i];
        answer << "\n[" << (i + 1) << "] " << passage.document->title << "\n"
               << passage.text << "\nСовпавшие термины: ";
        for (std::size_t j = 0; j < passage.matched.size(); ++j) {
            if (j) answer << ", ";
            answer << passage.matched[j];
        }
        answer << "\nИсточник: " << passage.document->url << '\n';
    }

    answer << "\nОграничения анализа: фрагменты подтверждают только приведённые формулировки. "
              "Автоматическое доказательство причинно-следственных связей и выявление противоречий "
              "между документами пока не выполняются. Числовая оценка уверенности не используется.";
    result.response = answer.str();
    return result;
}

} // namespace nexcomp
