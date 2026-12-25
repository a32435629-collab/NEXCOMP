#include "nexcomp/core/reasoning.hpp"
#include <algorithm>
#include <cctype>
#include <sstream>
#include <string_view>
#include <unordered_set>

namespace nexcomp {
namespace {
std::vector<std::string> terms_of(const std::string& text) {
    static const std::unordered_set<std::string> stop{
        "the","and","for","are","was","with","that","this","from","what","when",
        "where","how","why","does","можно","какой","какая","какие","что","это",
        "как","для","или","при","над","под","есть","быть","про","где","когда"
    };
    std::vector<std::string> terms;
    std::string current;
    for (unsigned char ch : text) {
        if (std::isalnum(ch) || ch == '_') {
            current.push_back(static_cast<char>(std::tolower(ch)));
        } else if (!current.empty()) {
            if (current.size() > 1 && !stop.contains(current) &&
                std::find(terms.begin(), terms.end(), current) == terms.end()) {
                terms.push_back(current);
            }
            current.clear();
        }
    }
    if (current.size() > 1 && !stop.contains(current) &&
        std::find(terms.begin(), terms.end(), current) == terms.end()) {
        terms.push_back(current);
    }
    if (terms.size() > 12) terms.resize(12);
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

std::string relevant_passage(const std::string& body, const std::vector<std::string>& terms) {
    std::istringstream input(body);
    std::string sentence, best;
    std::size_t best_score = 0;
    while (std::getline(input, sentence, '.')) {
        std::string lower = sentence;
        std::transform(lower.begin(), lower.end(), lower.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::size_t score = 0;
        for (const auto& term : terms) {
            if (lower.find(term) != std::string::npos) ++score;
        }
        if (score > best_score) {
            best_score = score;
            best = sentence;
        }
    }
    if (best.empty()) best = body.substr(0, 700);
    if (best.size() > 900) best.resize(900);
    return best;
}
}

ReasoningResult ReasoningCore::think(const KnowledgeBase& knowledge,
                                    const std::string& question) const {
    ReasoningResult result;
    const auto terms = terms_of(question);
    if (terms.empty()) {
        result.response = "Не удалось выделить ключевые слова из вопроса. Переформулируй запрос.";
        return result;
    }

    try {
        result.sources = knowledge.search(make_fts_query(terms), 6);
    } catch (...) {
        // FTS syntax or tokenizer mismatch: retry with the first safe term.
        try {
            result.sources = knowledge.search('"' + terms.front() + '"', 6);
        } catch (...) {
            result.sources.clear();
        }
    }

    if (result.sources.empty()) {
        result.response =
            "В локальной базе пока нет подтверждающих материалов. "
            "Сначала добавь источники командой study <url>. "
            "Я не буду придумывать ответ без данных.";
        return result;
    }

    std::ostringstream answer;
    answer << "Нашёл " << result.sources.size()
           << " релевантных источников в базе. Вывод ниже основан только на сохранённых материалах.\n";
    const std::size_t count = std::min<std::size_t>(result.sources.size(), 3);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& doc = result.sources[i];
        answer << "\n[" << (i + 1) << "] " << doc.title << "\n"
               << relevant_passage(doc.body, terms) << "\nИсточник: " << doc.url << "\n";
    }
    if (result.sources.size() > 1) {
        answer << "\nПроверка: найдено несколько материалов. Сверь формулировки и даты источников "
                  "перед тем, как считать вывод окончательным.";
    }
    result.confidence = result.sources.size() >= 3 ? 0.75 :
                        result.sources.size() == 2 ? 0.60 : 0.40;
    result.response = answer.str();
    return result;
}
}
