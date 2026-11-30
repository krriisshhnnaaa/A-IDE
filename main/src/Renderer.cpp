#include "ced/Renderer.hpp"
#include "ced/Syntax.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace ced {

namespace {

std::string_view tokenColor(TokenType tok) {
    switch (tok) {
    case TokenType::Keyword:
        return "\x1b[95m";
    case TokenType::Type:
        return "\x1b[36m";
    case TokenType::Preprocessor:
        return "\x1b[33m";
    case TokenType::String:
        return "\x1b[32m";
    case TokenType::Comment:
        return "\x1b[90m";
    case TokenType::Number:
        return "\x1b[94m";
    case TokenType::SearchMatch:
        return "\x1b[30;43m";
    case TokenType::Normal:
    default:
        return "\x1b[0m";
    }
}

std::string_view modeLabel(EditorMode mode) {
    switch (mode) {
    case EditorMode::Normal:
        return "NORMAL";
    case EditorMode::Insert:
        return "INSERT";
    case EditorMode::Command:
        return "COMMAND";
    case EditorMode::Search:
        return "SEARCH";
    }
    return "NORMAL";
}

} // namespace

std::string Renderer::render(const Editor& editor, TerminalSize size) {
    const int totalRows = std::max(3, size.rows);
    const int totalCols = std::max(20, size.cols);
    const int textRows = totalRows - 2;
    const int gutter = editor.gutterWidth();
    const int textCols = std::max(1, totalCols - gutter);

    const Buffer& buf = editor.buffer();
    const int lineCount = buf.lineCount();

    const std::vector<std::vector<TokenType>> tokens = SyntaxHighlighter::highlightLines(
        buf.lines(), editor.language(), editor.activeSearchQuery());

    std::string out;
    out.reserve(static_cast<std::size_t>(totalRows * totalCols * 2));

    // Hide cursor and move to top-left.
    out += "\x1b[?25l\x1b[H";

    for (int screenRow = 0; screenRow < textRows; ++screenRow) {
        const int fileRow = editor.rowOffset() + screenRow;
        if (fileRow >= lineCount) {
            if (gutter > 0) {
                out += "\x1b[90m";
                out.append(static_cast<std::size_t>(gutter - 2), ' ');
                out += "~ \x1b[0m";
            } else {
                out += "\x1b[90m~\x1b[0m";
            }
            out += "\x1b[K\r\n";
            continue;
        }

        if (gutter > 0) {
            std::ostringstream gs;
            gs << "\x1b[90m" << std::setw(gutter - 1) << (fileRow + 1) << " \x1b[0m";
            out += gs.str();
        }

        const std::string& line = buf.line(fileRow);
        const std::vector<TokenType>& lineTokens = tokens[static_cast<std::size_t>(fileRow)];
        const int colOff = editor.colOffset();

        int vcol = 0;
        int printedCols = 0;
        TokenType activeTok = TokenType::Normal;

        for (std::size_t i = 0; i < line.size() && printedCols < textCols; ++i) {
            const char ch = line[i];
            const TokenType tok = (i < lineTokens.size()) ? lineTokens[i] : TokenType::Normal;

            if (ch == '\t') {
                const int tabAdvance = Editor::kTabWidth - (vcol % Editor::kTabWidth);
                for (int s = 0; s < tabAdvance && printedCols < textCols; ++s) {
                    if (vcol >= colOff) {
                        if (tok != activeTok) {
                            out += "\x1b[0m";
                            if (tok != TokenType::Normal) {
                                out += tokenColor(tok);
                            }
                            activeTok = tok;
                        }
                        out.push_back(' ');
                        ++printedCols;
                    }
                    ++vcol;
                }
            } else {
                if (vcol >= colOff) {
                    if (tok != activeTok) {
                        out += "\x1b[0m";
                        if (tok != TokenType::Normal) {
                            out += tokenColor(tok);
                        }
                        activeTok = tok;
                    }
                    out.push_back(ch);
                    ++printedCols;
                }
                ++vcol;
            }
        }

        if (activeTok != TokenType::Normal) {
            out += "\x1b[0m";
        }
        out += "\x1b[K\r\n";
    }

    // Status bar (inverted video).
    const std::string fileName = buf.filePath().empty() ? "[No Name]" : buf.filePath();
    const std::string leftStatus = std::string(" ") + std::string(modeLabel(editor.mode())) +
                                   " | " + fileName + (buf.isDirty() ? " [+]" : "");
    const Position cur = editor.cursor();
    const int pct = (lineCount > 0) ? ((cur.row + 1) * 100) / lineCount : 100;
    const std::string rightStatus =
        std::string(SyntaxHighlighter::languageName(editor.language())) +
        " | Ln " + std::to_string(cur.row + 1) +
        ", Col " + std::to_string(cur.col + 1) +
        "  " + std::to_string(pct) + "% ";

    std::string statusLine;
    statusLine.reserve(static_cast<std::size_t>(totalCols));
    if (static_cast<int>(leftStatus.size()) >= totalCols) {
        statusLine = leftStatus.substr(0, static_cast<std::size_t>(totalCols));
    } else {
        statusLine = leftStatus;
        const int remaining = totalCols - static_cast<int>(leftStatus.size());
        if (static_cast<int>(rightStatus.size()) <= remaining) {
            statusLine.append(static_cast<std::size_t>(remaining - static_cast<int>(rightStatus.size())), ' ');
            statusLine += rightStatus;
        } else {
            statusLine.append(static_cast<std::size_t>(remaining), ' ');
        }
    }
    out += "\x1b[7m";
    out += statusLine;
    out += "\x1b[0m\x1b[K\r\n";

    // Command / Search / Status message row.
    if (editor.mode() == EditorMode::Command) {
        std::string prompt = ":" + editor.commandInput();
        if (static_cast<int>(prompt.size()) > totalCols) {
            prompt.resize(static_cast<std::size_t>(totalCols));
        }
        out += prompt;
    } else if (editor.mode() == EditorMode::Search) {
        std::string prompt = "/" + editor.searchInput();
        if (static_cast<int>(prompt.size()) > totalCols) {
            prompt.resize(static_cast<std::size_t>(totalCols));
        }
        out += prompt;
    } else if (!editor.statusMessage().empty()) {
        std::string msg = editor.statusMessage();
        if (static_cast<int>(msg.size()) > totalCols) {
            msg.resize(static_cast<std::size_t>(totalCols));
        }
        if (editor.statusIsError()) {
            out += "\x1b[31m";
            out += msg;
            out += "\x1b[0m";
        } else {
            out += msg;
        }
    }
    out += "\x1b[K";

    // Cursor shape & position.
    if (editor.mode() == EditorMode::Insert) {
        out += "\x1b[6 q";
    } else {
        out += "\x1b[2 q";
    }

    int cursorScreenRow = 1;
    int cursorScreenCol = 1;
    if (editor.mode() == EditorMode::Command) {
        cursorScreenRow = totalRows;
        cursorScreenCol = std::min(totalCols, 2 + static_cast<int>(editor.commandInput().size()));
    } else if (editor.mode() == EditorMode::Search) {
        cursorScreenRow = totalRows;
        cursorScreenCol = std::min(totalCols, 2 + static_cast<int>(editor.searchInput().size()));
    } else {
        const int vcol = Editor::visualColumn(buf.line(cur.row), cur.col);
        cursorScreenRow = std::clamp(cur.row - editor.rowOffset() + 1, 1, textRows);
        cursorScreenCol = std::clamp(gutter + (vcol - editor.colOffset()) + 1, 1, totalCols);
    }

    out += "\x1b[" + std::to_string(cursorScreenRow) + ";" + std::to_string(cursorScreenCol) + "H";
    out += "\x1b[?25h";
    return out;
}

} // namespace ced
