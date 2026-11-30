#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ced {

enum class Language {
    PlainText,
    Cpp
};

enum class TokenType {
    Normal,
    Keyword,
    Type,
    Preprocessor,
    String,
    Comment,
    Number,
    SearchMatch
};

/**
 * Lightweight stateful syntax highlighter for C/C++ with search-match overlay.
 */
class SyntaxHighlighter {
public:
    static Language detectLanguage(std::string_view filePath);
    static std::string_view languageName(Language lang);

    static std::vector<std::vector<TokenType>> highlightLines(
        const std::vector<std::string>& lines,
        Language lang,
        std::string_view searchQuery = {});
};

} // namespace ced
