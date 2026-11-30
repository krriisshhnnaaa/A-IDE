#include "ced/Syntax.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <unordered_set>

namespace ced {

namespace {

bool isIdentStart(char c) {
    const unsigned char uc = static_cast<unsigned char>(c);
    return std::isalpha(uc) != 0 || c == '_';
}

bool isIdentChar(char c) {
    const unsigned char uc = static_cast<unsigned char>(c);
    return std::isalnum(uc) != 0 || c == '_';
}

bool isDigit(char c) {
    return std::isdigit(static_cast<unsigned char>(c)) != 0;
}

bool isHexDigit(char c) {
    return std::isxdigit(static_cast<unsigned char>(c)) != 0;
}

const std::unordered_set<std::string_view>& cppKeywords() {
    static const std::unordered_set<std::string_view> kKeywords = {
        "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor",
        "break", "case", "catch", "class", "co_await", "co_return", "co_yield",
        "compl", "concept", "const", "const_cast", "consteval", "constexpr",
        "constinit", "continue", "decltype", "default", "delete", "do",
        "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false",
        "final", "for", "friend", "goto", "if", "inline", "mutable", "namespace",
        "new", "noexcept", "not", "not_eq", "nullptr", "operator", "or", "or_eq",
        "override", "private", "protected", "public", "register", "reinterpret_cast",
        "requires", "return", "sizeof", "static", "static_assert", "static_cast",
        "struct", "switch", "template", "this", "thread_local", "throw", "true",
        "try", "typedef", "typeid", "typename", "union", "using", "virtual",
        "volatile", "while", "xor", "xor_eq"
    };
    return kKeywords;
}

const std::unordered_set<std::string_view>& cppTypes() {
    static const std::unordered_set<std::string_view> kTypes = {
        "bool", "char", "char8_t", "char16_t", "char32_t", "double", "float",
        "int", "long", "short", "signed", "unsigned", "void", "wchar_t",
        "int8_t", "int16_t", "int32_t", "int64_t",
        "uint8_t", "uint16_t", "uint32_t", "uint64_t",
        "size_t", "ssize_t", "ptrdiff_t", "intptr_t", "uintptr_t",
        "string", "string_view", "vector", "optional", "variant",
        "unique_ptr", "shared_ptr", "weak_ptr", "span"
    };
    return kTypes;
}

void highlightCppLine(std::string_view line, std::vector<TokenType>& out, bool& inBlockComment) {
    const std::size_t n = line.size();
    out.assign(n, TokenType::Normal);

    std::size_t i = 0;

    // Check for preprocessor directive on the first non-whitespace token if not inside a block comment.
    if (!inBlockComment) {
        std::size_t ws = 0;
        while (ws < n && (line[ws] == ' ' || line[ws] == '\t')) {
            ++ws;
        }
        if (ws < n && line[ws] == '#') {
            std::size_t dirEnd = ws + 1;
            while (dirEnd < n && (line[dirEnd] == ' ' || line[dirEnd] == '\t')) {
                ++dirEnd;
            }
            while (dirEnd < n && isIdentChar(line[dirEnd])) {
                ++dirEnd;
            }
            std::fill(out.begin() + static_cast<std::ptrdiff_t>(ws),
                      out.begin() + static_cast<std::ptrdiff_t>(dirEnd),
                      TokenType::Preprocessor);

            // Highlight <header> in #include <...>
            const std::string_view directive = line.substr(ws, dirEnd - ws);
            if (directive.find("include") != std::string_view::npos) {
                std::size_t p = dirEnd;
                while (p < n && (line[p] == ' ' || line[p] == '\t')) {
                    ++p;
                }
                if (p < n && line[p] == '<') {
                    std::size_t close = line.find('>', p + 1);
                    if (close != std::string_view::npos) {
                        std::fill(out.begin() + static_cast<std::ptrdiff_t>(p),
                                  out.begin() + static_cast<std::ptrdiff_t>(close + 1),
                                  TokenType::String);
                        i = close + 1;
                    }
                }
            }
            if (i < dirEnd) {
                i = dirEnd;
            }
        }
    }

    while (i < n) {
        if (inBlockComment) {
            out[i] = TokenType::Comment;
            if (i + 1 < n && line[i] == '*' && line[i + 1] == '/') {
                out[i + 1] = TokenType::Comment;
                inBlockComment = false;
                i += 2;
            } else {
                ++i;
            }
            continue;
        }

        // Line comment //
        if (i + 1 < n && line[i] == '/' && line[i + 1] == '/') {
            std::fill(out.begin() + static_cast<std::ptrdiff_t>(i), out.end(), TokenType::Comment);
            break;
        }

        // Block comment start /*
        if (i + 1 < n && line[i] == '/' && line[i + 1] == '*') {
            out[i] = TokenType::Comment;
            out[i + 1] = TokenType::Comment;
            inBlockComment = true;
            i += 2;
            continue;
        }

        // String or char literal
        if (line[i] == '"' || line[i] == '\'') {
            const char quote = line[i];
            out[i] = TokenType::String;
            ++i;
            while (i < n) {
                out[i] = TokenType::String;
                if (line[i] == '\\' && i + 1 < n) {
                    out[i + 1] = TokenType::String;
                    i += 2;
                    continue;
                }
                if (line[i] == quote) {
                    ++i;
                    break;
                }
                ++i;
            }
            continue;
        }

        // Numeric literal
        const bool prevWasIdent = (i > 0 && isIdentChar(line[i - 1]));
        if (!prevWasIdent && (isDigit(line[i]) || (line[i] == '.' && i + 1 < n && isDigit(line[i + 1])))) {
            const std::size_t start = i;
            if (line[i] == '0' && i + 1 < n && (line[i + 1] == 'x' || line[i + 1] == 'X')) {
                i += 2;
                while (i < n && (isHexDigit(line[i]) || line[i] == '\'')) {
                    ++i;
                }
            } else {
                while (i < n && (isDigit(line[i]) || line[i] == '.' || line[i] == '\'')) {
                    ++i;
                }
                if (i < n && (line[i] == 'e' || line[i] == 'E')) {
                    ++i;
                    if (i < n && (line[i] == '+' || line[i] == '-')) {
                        ++i;
                    }
                    while (i < n && isDigit(line[i])) {
                        ++i;
                    }
                }
            }
            while (i < n && (std::isalpha(static_cast<unsigned char>(line[i])) != 0)) {
                ++i;
            }
            std::fill(out.begin() + static_cast<std::ptrdiff_t>(start),
                      out.begin() + static_cast<std::ptrdiff_t>(i),
                      TokenType::Number);
            continue;
        }

        // Identifiers / Keywords / Types
        if (isIdentStart(line[i])) {
            const std::size_t start = i;
            ++i;
            while (i < n && isIdentChar(line[i])) {
                ++i;
            }
            const std::string_view word = line.substr(start, i - start);
            TokenType tok = TokenType::Normal;
            if (cppKeywords().contains(word)) {
                tok = TokenType::Keyword;
            } else if (cppTypes().contains(word)) {
                tok = TokenType::Type;
            }
            if (tok != TokenType::Normal) {
                std::fill(out.begin() + static_cast<std::ptrdiff_t>(start),
                          out.begin() + static_cast<std::ptrdiff_t>(i),
                          tok);
            }
            continue;
        }

        ++i;
    }
}

void overlaySearchMatches(std::string_view line, std::string_view query, std::vector<TokenType>& tokens) {
    if (query.empty()) {
        return;
    }
    std::size_t pos = 0;
    while ((pos = line.find(query, pos)) != std::string_view::npos) {
        std::fill(tokens.begin() + static_cast<std::ptrdiff_t>(pos),
                  tokens.begin() + static_cast<std::ptrdiff_t>(pos + query.size()),
                  TokenType::SearchMatch);
        pos += query.size();
    }
}

} // namespace

Language SyntaxHighlighter::detectLanguage(std::string_view filePath) {
    if (filePath.empty()) {
        return Language::PlainText;
    }
    std::string ext = std::filesystem::path(filePath).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    if (ext == ".c" || ext == ".cc" || ext == ".cpp" || ext == ".cxx" ||
        ext == ".h" || ext == ".hh" || ext == ".hpp" || ext == ".hxx") {
        return Language::Cpp;
    }
    return Language::PlainText;
}

std::string_view SyntaxHighlighter::languageName(Language lang) {
    switch (lang) {
    case Language::Cpp:
        return "C++";
    case Language::PlainText:
    default:
        return "Text";
    }
}

std::vector<std::vector<TokenType>> SyntaxHighlighter::highlightLines(
    const std::vector<std::string>& lines,
    Language lang,
    std::string_view searchQuery) {
    std::vector<std::vector<TokenType>> result(lines.size());
    bool inBlockComment = false;

    for (std::size_t r = 0; r < lines.size(); ++r) {
        if (lang == Language::Cpp) {
            highlightCppLine(lines[r], result[r], inBlockComment);
        } else {
            result[r].assign(lines[r].size(), TokenType::Normal);
        }
        overlaySearchMatches(lines[r], searchQuery, result[r]);
    }

    return result;
}

} // namespace ced
