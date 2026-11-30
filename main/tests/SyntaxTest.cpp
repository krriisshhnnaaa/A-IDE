#include "ced/Syntax.hpp"

#include <gtest/gtest.h>

namespace ced {
namespace {

TEST(SyntaxTest, LanguageDetection) {
    EXPECT_EQ(SyntaxHighlighter::detectLanguage("main.cpp"), Language::Cpp);
    EXPECT_EQ(SyntaxHighlighter::detectLanguage("header.HPP"), Language::Cpp);
    EXPECT_EQ(SyntaxHighlighter::detectLanguage("legacy.c"), Language::Cpp);
    EXPECT_EQ(SyntaxHighlighter::detectLanguage("notes.md"), Language::PlainText);
    EXPECT_EQ(SyntaxHighlighter::detectLanguage(""), Language::PlainText);
}

TEST(SyntaxTest, HighlightsKeywordsTypesStringsNumbersAndComments) {
    const std::vector<std::string> lines = {
        "#include <iostream>",
        "int main() {",
        "    const char* msg = \"hi\"; // note",
        "    /* multi",
        "       line */ return 42;",
        "}"
    };

    const auto tokens = SyntaxHighlighter::highlightLines(lines, Language::Cpp);
    ASSERT_EQ(tokens.size(), lines.size());

    // #include
    EXPECT_EQ(tokens[0][0], TokenType::Preprocessor);
    EXPECT_EQ(tokens[0][10], TokenType::String);

    // int main()
    EXPECT_EQ(tokens[1][0], TokenType::Type);
    EXPECT_EQ(tokens[1][4], TokenType::Normal);

    // const char* msg = "hi"; // note
    EXPECT_EQ(tokens[2][4], TokenType::Keyword);
    EXPECT_EQ(tokens[2][10], TokenType::Type);
    EXPECT_EQ(tokens[2][23], TokenType::String);
    EXPECT_EQ(tokens[2][29], TokenType::Comment);

    // Multi-line block comment spans lines 3 and 4, followed by keyword + number
    EXPECT_EQ(tokens[3][4], TokenType::Comment);
    EXPECT_EQ(tokens[4][7], TokenType::Comment);
    EXPECT_EQ(tokens[4][15], TokenType::Keyword);
    EXPECT_EQ(tokens[4][22], TokenType::Number);
}

TEST(SyntaxTest, OverlaysSearchMatches) {
    const std::vector<std::string> lines = {"int value = value + 1;"};
    const auto tokens = SyntaxHighlighter::highlightLines(lines, Language::Cpp, "value");

    EXPECT_EQ(tokens[0][4], TokenType::SearchMatch);
    EXPECT_EQ(tokens[0][8], TokenType::SearchMatch);
    EXPECT_EQ(tokens[0][12], TokenType::SearchMatch);
}

} // namespace
} // namespace ced
