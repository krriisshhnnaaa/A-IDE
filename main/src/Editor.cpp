#include "ced/Editor.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace ced {

namespace {

bool isWordChar(char c) {
    const unsigned char uc = static_cast<unsigned char>(c);
    return std::isalnum(uc) != 0 || c == '_';
}

bool isSpaceChar(char c) {
    return c == ' ' || c == '\t';
}

std::string trimWhitespace(std::string_view sv) {
    std::size_t start = 0;
    while (start < sv.size() && std::isspace(static_cast<unsigned char>(sv[start])) != 0) {
        ++start;
    }
    std::size_t end = sv.size();
    while (end > start && std::isspace(static_cast<unsigned char>(sv[end - 1])) != 0) {
        --end;
    }
    return std::string(sv.substr(start, end - start));
}

} // namespace

Editor::Editor() {
    setStatus("HELP: i=insert | Esc=normal | /=search | :w=save | :q=quit");
}

bool Editor::openFile(const std::string& path) {
    std::string err;
    if (!buffer_.loadFromFile(path, err)) {
        setStatus(err, true);
        return false;
    }
    language_ = SyntaxHighlighter::detectLanguage(path);
    undoStack_.clear();
    cursor_ = {0, 0};
    preferredCol_ = 0;
    rowOffset_ = 0;
    colOffset_ = 0;
    setStatus("\"" + path + "\" " + std::to_string(buffer_.lineCount()) + "L");
    return true;
}

int Editor::visualColumn(const std::string& line, int col) {
    int vcol = 0;
    const int limit = std::clamp(col, 0, static_cast<int>(line.size()));
    for (int i = 0; i < limit; ++i) {
        if (line[static_cast<std::size_t>(i)] == '\t') {
            vcol += kTabWidth - (vcol % kTabWidth);
        } else {
            ++vcol;
        }
    }
    return vcol;
}

int Editor::gutterWidth() const {
    if (!showLineNumbers_) {
        return 0;
    }
    int lines = std::max(1, buffer_.lineCount());
    int digits = 0;
    while (lines > 0) {
        lines /= 10;
        ++digits;
    }
    return std::max(3, digits) + 2; // space + digits + space
}

void Editor::handleKey(KeyEvent event, TerminalSize viewSize) {
    if (event.code == KeyCode::None) {
        return;
    }

    switch (mode_) {
    case EditorMode::Normal:
        handleNormalKey(event, viewSize);
        break;
    case EditorMode::Insert:
        handleInsertKey(event);
        break;
    case EditorMode::Command:
        handleCommandKey(event);
        break;
    case EditorMode::Search:
        handleSearchKey(event);
        break;
    }

    ensureCursorVisible(viewSize);
}

void Editor::ensureCursorVisible(TerminalSize viewSize) {
    const int textRows = std::max(1, viewSize.rows - 2);
    const int textCols = std::max(1, viewSize.cols - gutterWidth());

    if (cursor_.row < rowOffset_) {
        rowOffset_ = cursor_.row;
    }
    if (cursor_.row >= rowOffset_ + textRows) {
        rowOffset_ = cursor_.row - textRows + 1;
    }

    const int vcol = visualColumn(buffer_.line(cursor_.row), cursor_.col);
    if (vcol < colOffset_) {
        colOffset_ = vcol;
    }
    if (vcol >= colOffset_ + textCols) {
        colOffset_ = vcol - textCols + 1;
    }
}

void Editor::clampCursor() {
    cursor_.row = std::clamp(cursor_.row, 0, std::max(0, buffer_.lineCount() - 1));
    const int len = buffer_.lineLength(cursor_.row);
    if (mode_ == EditorMode::Insert) {
        cursor_.col = std::clamp(cursor_.col, 0, len);
    } else {
        cursor_.col = std::clamp(cursor_.col, 0, std::max(0, len - 1));
    }
}

int Editor::takeCountOrDefault(int def) {
    const int c = (countPrefix_ > 0) ? countPrefix_ : def;
    countPrefix_ = 0;
    return c;
}

void Editor::setStatus(std::string msg, bool isError) {
    statusMessage_ = std::move(msg);
    statusIsError_ = isError;
}

void Editor::handleNormalKey(KeyEvent event, TerminalSize viewSize) {
    const int textRows = std::max(1, viewSize.rows - 2);

    if (event.code == KeyCode::Escape) {
        pendingOp_ = '\0';
        countPrefix_ = 0;
        setStatus("");
        return;
    }

    if (event.code == KeyCode::Ctrl) {
        pendingOp_ = '\0';
        countPrefix_ = 0;
        if (event.ch == 'd') {
            moveDown(std::max(1, textRows / 2));
        } else if (event.ch == 'u') {
            moveUp(std::max(1, textRows / 2));
        } else if (event.ch == 'r') {
            auto restored = undoStack_.redo(buffer_);
            if (restored.has_value()) {
                cursor_ = *restored;
                clampCursor();
                preferredCol_ = cursor_.col;
                setStatus("Redo");
            } else {
                setStatus("Already at newest change");
            }
        }
        return;
    }

    if (event.code == KeyCode::ArrowLeft) {
        pendingOp_ = '\0';
        moveLeft(takeCountOrDefault());
        return;
    }
    if (event.code == KeyCode::ArrowRight) {
        pendingOp_ = '\0';
        moveRight(takeCountOrDefault());
        return;
    }
    if (event.code == KeyCode::ArrowUp) {
        pendingOp_ = '\0';
        moveUp(takeCountOrDefault());
        return;
    }
    if (event.code == KeyCode::ArrowDown) {
        pendingOp_ = '\0';
        moveDown(takeCountOrDefault());
        return;
    }
    if (event.code == KeyCode::Home) {
        pendingOp_ = '\0';
        countPrefix_ = 0;
        cursor_.col = 0;
        preferredCol_ = 0;
        return;
    }
    if (event.code == KeyCode::End) {
        pendingOp_ = '\0';
        countPrefix_ = 0;
        cursor_.col = std::max(0, buffer_.lineLength(cursor_.row) - 1);
        preferredCol_ = cursor_.col;
        return;
    }
    if (event.code == KeyCode::PageDown) {
        pendingOp_ = '\0';
        countPrefix_ = 0;
        moveDown(textRows);
        return;
    }
    if (event.code == KeyCode::PageUp) {
        pendingOp_ = '\0';
        countPrefix_ = 0;
        moveUp(textRows);
        return;
    }
    if (event.code == KeyCode::Delete) {
        pendingOp_ = '\0';
        deleteCharUnderCursor(takeCountOrDefault());
        return;
    }

    if (event.code != KeyCode::Char) {
        return;
    }

    const char ch = event.ch;

    // Numeric count prefix (0 is line-start when no count has started yet).
    if (ch >= '1' && ch <= '9') {
        countPrefix_ = std::min(100000, countPrefix_ * 10 + (ch - '0'));
        return;
    }
    if (ch == '0' && countPrefix_ > 0) {
        countPrefix_ = std::min(100000, countPrefix_ * 10);
        return;
    }

    // Two-key operator completions: dd, yy, gg.
    if (pendingOp_ != '\0') {
        const char op = pendingOp_;
        pendingOp_ = '\0';
        if (op == 'd' && ch == 'd') {
            deleteLines(takeCountOrDefault());
            return;
        }
        if (op == 'y' && ch == 'y') {
            yankLines(takeCountOrDefault());
            return;
        }
        if (op == 'g' && ch == 'g') {
            const int targetLine = (countPrefix_ > 0) ? (countPrefix_ - 1) : 0;
            countPrefix_ = 0;
            cursor_.row = std::clamp(targetLine, 0, buffer_.lineCount() - 1);
            clampCursor();
            preferredCol_ = cursor_.col;
            return;
        }
        countPrefix_ = 0;
        return;
    }

    switch (ch) {
    case 'h':
        moveLeft(takeCountOrDefault());
        break;
    case 'j':
        moveDown(takeCountOrDefault());
        break;
    case 'k':
        moveUp(takeCountOrDefault());
        break;
    case 'l':
        moveRight(takeCountOrDefault());
        break;
    case '0':
        countPrefix_ = 0;
        cursor_.col = 0;
        preferredCol_ = 0;
        break;
    case '^':
        countPrefix_ = 0;
        moveFirstNonBlank();
        break;
    case '$':
        countPrefix_ = 0;
        cursor_.col = std::max(0, buffer_.lineLength(cursor_.row) - 1);
        preferredCol_ = cursor_.col;
        break;
    case 'w':
        moveWordForward(takeCountOrDefault());
        break;
    case 'b':
        moveWordBackward(takeCountOrDefault());
        break;
    case 'G': {
        const int targetLine = (countPrefix_ > 0) ? (countPrefix_ - 1) : (buffer_.lineCount() - 1);
        countPrefix_ = 0;
        cursor_.row = std::clamp(targetLine, 0, buffer_.lineCount() - 1);
        clampCursor();
        preferredCol_ = cursor_.col;
        break;
    }
    case 'g':
    case 'd':
    case 'y':
        pendingOp_ = ch;
        break;
    case 'i':
        countPrefix_ = 0;
        enterInsertMode(true);
        break;
    case 'a':
        countPrefix_ = 0;
        if (buffer_.lineLength(cursor_.row) > 0) {
            ++cursor_.col;
        }
        enterInsertMode(true);
        break;
    case 'I':
        countPrefix_ = 0;
        moveFirstNonBlank();
        enterInsertMode(true);
        break;
    case 'A':
        countPrefix_ = 0;
        cursor_.col = buffer_.lineLength(cursor_.row);
        enterInsertMode(true);
        break;
    case 'o': {
        countPrefix_ = 0;
        undoStack_.beginGroup();
        const Position before = cursor_;
        const bool dirtyBefore = buffer_.isDirty();
        const std::string& cur = buffer_.line(cursor_.row);
        std::string indent;
        for (char c : cur) {
            if (isSpaceChar(c)) {
                indent.push_back(c);
            } else {
                break;
            }
        }
        const int newRow = cursor_.row + 1;
        buffer_.insertLine(newRow, indent);
        cursor_ = {newRow, static_cast<int>(indent.size())};
        undoStack_.push(UndoRecord{
            InsertLineOp{newRow, indent},
            before,
            cursor_,
            undoStack_.currentGroup(),
            dirtyBefore
        });
        enterInsertMode(false);
        break;
    }
    case 'O': {
        countPrefix_ = 0;
        undoStack_.beginGroup();
        const Position before = cursor_;
        const bool dirtyBefore = buffer_.isDirty();
        const std::string& cur = buffer_.line(cursor_.row);
        std::string indent;
        for (char c : cur) {
            if (isSpaceChar(c)) {
                indent.push_back(c);
            } else {
                break;
            }
        }
        const int newRow = cursor_.row;
        buffer_.insertLine(newRow, indent);
        cursor_ = {newRow, static_cast<int>(indent.size())};
        undoStack_.push(UndoRecord{
            InsertLineOp{newRow, indent},
            before,
            cursor_,
            undoStack_.currentGroup(),
            dirtyBefore
        });
        enterInsertMode(false);
        break;
    }
    case 'x':
        deleteCharUnderCursor(takeCountOrDefault());
        break;
    case 'p':
        countPrefix_ = 0;
        pasteLines(true);
        break;
    case 'P':
        countPrefix_ = 0;
        pasteLines(false);
        break;
    case 'J':
        countPrefix_ = 0;
        joinLines();
        break;
    case 'u': {
        countPrefix_ = 0;
        auto restored = undoStack_.undo(buffer_);
        if (restored.has_value()) {
            cursor_ = *restored;
            clampCursor();
            preferredCol_ = cursor_.col;
            setStatus("Undo");
        } else {
            setStatus("Already at oldest change");
        }
        break;
    }
    case ':':
        countPrefix_ = 0;
        mode_ = EditorMode::Command;
        commandInput_.clear();
        setStatus("");
        break;
    case '/':
        countPrefix_ = 0;
        mode_ = EditorMode::Search;
        searchInput_.clear();
        setStatus("");
        break;
    case 'n':
        countPrefix_ = 0;
        performSearch(true);
        break;
    case 'N':
        countPrefix_ = 0;
        performSearch(false);
        break;
    default:
        countPrefix_ = 0;
        break;
    }
}

void Editor::handleInsertKey(KeyEvent event) {
    if (event.code == KeyCode::Escape) {
        exitInsertMode();
        return;
    }

    if (event.code == KeyCode::ArrowLeft) {
        moveLeft(1);
        return;
    }
    if (event.code == KeyCode::ArrowRight) {
        moveRight(1);
        return;
    }
    if (event.code == KeyCode::ArrowUp) {
        moveUp(1);
        return;
    }
    if (event.code == KeyCode::ArrowDown) {
        moveDown(1);
        return;
    }
    if (event.code == KeyCode::Home) {
        cursor_.col = 0;
        preferredCol_ = 0;
        return;
    }
    if (event.code == KeyCode::End) {
        cursor_.col = buffer_.lineLength(cursor_.row);
        preferredCol_ = cursor_.col;
        return;
    }

    if (event.code == KeyCode::Char) {
        const Position before = cursor_;
        const bool dirtyBefore = buffer_.isDirty();
        buffer_.insertChar(cursor_.row, cursor_.col, event.ch);
        ++cursor_.col;
        preferredCol_ = cursor_.col;
        undoStack_.push(UndoRecord{
            InsertCharOp{before.row, before.col, event.ch},
            before,
            cursor_,
            undoStack_.currentGroup(),
            dirtyBefore
        });
        return;
    }

    if (event.code == KeyCode::Tab) {
        for (int i = 0; i < kTabWidth; ++i) {
            const Position before = cursor_;
            const bool dirtyBefore = buffer_.isDirty();
            buffer_.insertChar(cursor_.row, cursor_.col, ' ');
            ++cursor_.col;
            undoStack_.push(UndoRecord{
                InsertCharOp{before.row, before.col, ' '},
                before,
                cursor_,
                undoStack_.currentGroup(),
                dirtyBefore
            });
        }
        preferredCol_ = cursor_.col;
        return;
    }

    if (event.code == KeyCode::Enter) {
        const Position before = cursor_;
        const bool dirtyBefore = buffer_.isDirty();
        const std::string& cur = buffer_.line(cursor_.row);

        std::string indent;
        for (int i = 0; i < cursor_.col && i < static_cast<int>(cur.size()); ++i) {
            const char c = cur[static_cast<std::size_t>(i)];
            if (isSpaceChar(c)) {
                indent.push_back(c);
            } else {
                break;
            }
        }

        buffer_.splitLine(cursor_.row, cursor_.col);
        cursor_.row += 1;
        cursor_.col = 0;
        undoStack_.push(UndoRecord{
            SplitLineOp{before.row, before.col},
            before,
            cursor_,
            undoStack_.currentGroup(),
            dirtyBefore
        });

        for (char c : indent) {
            const Position indentBefore = cursor_;
            const bool indentDirty = buffer_.isDirty();
            buffer_.insertChar(cursor_.row, cursor_.col, c);
            ++cursor_.col;
            undoStack_.push(UndoRecord{
                InsertCharOp{indentBefore.row, indentBefore.col, c},
                indentBefore,
                cursor_,
                undoStack_.currentGroup(),
                indentDirty
            });
        }
        preferredCol_ = cursor_.col;
        return;
    }

    if (event.code == KeyCode::Backspace) {
        const Position before = cursor_;
        const bool dirtyBefore = buffer_.isDirty();
        if (cursor_.col > 0) {
            const int delCol = cursor_.col - 1;
            const char removed = buffer_.line(cursor_.row)[static_cast<std::size_t>(delCol)];
            buffer_.eraseChar(cursor_.row, delCol);
            --cursor_.col;
            preferredCol_ = cursor_.col;
            undoStack_.push(UndoRecord{
                DeleteCharOp{cursor_.row, delCol, removed},
                before,
                cursor_,
                undoStack_.currentGroup(),
                dirtyBefore
            });
        } else if (cursor_.row > 0) {
            const int prevRow = cursor_.row - 1;
            const int joinCol = buffer_.lineLength(prevRow);
            buffer_.joinWithNext(prevRow);
            cursor_ = {prevRow, joinCol};
            preferredCol_ = cursor_.col;
            undoStack_.push(UndoRecord{
                JoinLineOp{prevRow, joinCol},
                before,
                cursor_,
                undoStack_.currentGroup(),
                dirtyBefore
            });
        }
        return;
    }

    if (event.code == KeyCode::Delete) {
        const Position before = cursor_;
        const bool dirtyBefore = buffer_.isDirty();
        const int len = buffer_.lineLength(cursor_.row);
        if (cursor_.col < len) {
            const char removed = buffer_.line(cursor_.row)[static_cast<std::size_t>(cursor_.col)];
            buffer_.eraseChar(cursor_.row, cursor_.col);
            undoStack_.push(UndoRecord{
                DeleteCharOp{cursor_.row, cursor_.col, removed},
                before,
                cursor_,
                undoStack_.currentGroup(),
                dirtyBefore
            });
        } else if (cursor_.row + 1 < buffer_.lineCount()) {
            const int joinCol = len;
            buffer_.joinWithNext(cursor_.row);
            undoStack_.push(UndoRecord{
                JoinLineOp{cursor_.row, joinCol},
                before,
                cursor_,
                undoStack_.currentGroup(),
                dirtyBefore
            });
        }
    }
}

void Editor::handleCommandKey(KeyEvent event) {
    if (event.code == KeyCode::Escape) {
        mode_ = EditorMode::Normal;
        commandInput_.clear();
        return;
    }
    if (event.code == KeyCode::Enter) {
        const std::string cmd = commandInput_;
        commandInput_.clear();
        mode_ = EditorMode::Normal;
        executeCommand(cmd);
        return;
    }
    if (event.code == KeyCode::Backspace) {
        if (commandInput_.empty()) {
            mode_ = EditorMode::Normal;
        } else {
            commandInput_.pop_back();
        }
        return;
    }
    if (event.code == KeyCode::Char) {
        commandInput_.push_back(event.ch);
    }
}

void Editor::handleSearchKey(KeyEvent event) {
    if (event.code == KeyCode::Escape) {
        mode_ = EditorMode::Normal;
        searchInput_.clear();
        return;
    }
    if (event.code == KeyCode::Enter) {
        if (!searchInput_.empty()) {
            lastSearch_ = searchInput_;
        }
        searchInput_.clear();
        mode_ = EditorMode::Normal;
        performSearch(true);
        return;
    }
    if (event.code == KeyCode::Backspace) {
        if (searchInput_.empty()) {
            mode_ = EditorMode::Normal;
        } else {
            searchInput_.pop_back();
        }
        return;
    }
    if (event.code == KeyCode::Char) {
        searchInput_.push_back(event.ch);
    }
}

void Editor::enterInsertMode(bool beginNewGroup) {
    if (beginNewGroup) {
        undoStack_.beginGroup();
    }
    mode_ = EditorMode::Insert;
    clampCursor();
    setStatus("-- INSERT --");
}

void Editor::exitInsertMode() {
    mode_ = EditorMode::Normal;
    if (cursor_.col > 0) {
        --cursor_.col;
    }
    clampCursor();
    preferredCol_ = cursor_.col;
    setStatus("");
}

void Editor::moveLeft(int count) {
    cursor_.col = std::max(0, cursor_.col - count);
    preferredCol_ = cursor_.col;
}

void Editor::moveRight(int count) {
    const int maxCol = (mode_ == EditorMode::Insert)
        ? buffer_.lineLength(cursor_.row)
        : std::max(0, buffer_.lineLength(cursor_.row) - 1);
    cursor_.col = std::min(maxCol, cursor_.col + count);
    preferredCol_ = cursor_.col;
}

void Editor::moveUp(int count) {
    cursor_.row = std::max(0, cursor_.row - count);
    cursor_.col = preferredCol_;
    clampCursor();
}

void Editor::moveDown(int count) {
    cursor_.row = std::min(buffer_.lineCount() - 1, cursor_.row + count);
    cursor_.col = preferredCol_;
    clampCursor();
}

void Editor::moveFirstNonBlank() {
    const std::string& l = buffer_.line(cursor_.row);
    int col = 0;
    while (col < static_cast<int>(l.size()) && isSpaceChar(l[static_cast<std::size_t>(col)])) {
        ++col;
    }
    cursor_.col = col;
    clampCursor();
    preferredCol_ = cursor_.col;
}

void Editor::moveWordForward(int count) {
    for (int step = 0; step < count; ++step) {
        int r = cursor_.row;
        int c = cursor_.col;
        const int numLines = buffer_.lineCount();

        auto advanceLine = [&]() -> bool {
            if (r + 1 >= numLines) {
                return false;
            }
            ++r;
            c = 0;
            return true;
        };

        const std::string* linePtr = &buffer_.line(r);
        const int len = static_cast<int>(linePtr->size());
        if (c < len) {
            if (isWordChar((*linePtr)[static_cast<std::size_t>(c)])) {
                while (c < len && isWordChar((*linePtr)[static_cast<std::size_t>(c)])) {
                    ++c;
                }
            } else if (!isSpaceChar((*linePtr)[static_cast<std::size_t>(c)])) {
                while (c < len && !isWordChar((*linePtr)[static_cast<std::size_t>(c)]) &&
                       !isSpaceChar((*linePtr)[static_cast<std::size_t>(c)])) {
                    ++c;
                }
            }
        }

        while (true) {
            linePtr = &buffer_.line(r);
            const int curLen = static_cast<int>(linePtr->size());
            while (c < curLen && isSpaceChar((*linePtr)[static_cast<std::size_t>(c)])) {
                ++c;
            }
            if (c < curLen) {
                break;
            }
            if (!advanceLine()) {
                c = std::max(0, curLen - 1);
                break;
            }
            // Empty line counts as a stop in Vim-like w motion.
            if (buffer_.lineLength(r) == 0) {
                c = 0;
                break;
            }
        }

        cursor_ = {r, c};
    }
    clampCursor();
    preferredCol_ = cursor_.col;
}

void Editor::moveWordBackward(int count) {
    for (int step = 0; step < count; ++step) {
        int r = cursor_.row;
        int c = cursor_.col;

        if (c == 0) {
            if (r == 0) {
                break;
            }
            --r;
            c = buffer_.lineLength(r);
        }

        while (true) {
            const std::string& l = buffer_.line(r);
            if (l.empty()) {
                c = 0;
                break;
            }
            if (c > 0) {
                --c;
            }
            while (c > 0 && isSpaceChar(l[static_cast<std::size_t>(c)])) {
                --c;
            }
            if (isSpaceChar(l[static_cast<std::size_t>(c)])) {
                if (r == 0) {
                    c = 0;
                    break;
                }
                --r;
                c = buffer_.lineLength(r);
                continue;
            }
            const bool word = isWordChar(l[static_cast<std::size_t>(c)]);
            while (c > 0) {
                const char prev = l[static_cast<std::size_t>(c - 1)];
                if (isSpaceChar(prev) || isWordChar(prev) != word) {
                    break;
                }
                --c;
            }
            break;
        }

        cursor_ = {r, c};
    }
    clampCursor();
    preferredCol_ = cursor_.col;
}

void Editor::deleteCharUnderCursor(int count) {
    const int len = buffer_.lineLength(cursor_.row);
    if (len == 0) {
        return;
    }

    undoStack_.beginGroup();
    const int toDelete = std::min(count, len - cursor_.col);
    for (int i = 0; i < toDelete; ++i) {
        const Position before = cursor_;
        const bool dirtyBefore = buffer_.isDirty();
        const char removed = buffer_.line(cursor_.row)[static_cast<std::size_t>(cursor_.col)];
        buffer_.eraseChar(cursor_.row, cursor_.col);
        clampCursor();
        undoStack_.push(UndoRecord{
            DeleteCharOp{before.row, before.col, removed},
            before,
            cursor_,
            undoStack_.currentGroup(),
            dirtyBefore
        });
    }
    preferredCol_ = cursor_.col;
}

void Editor::deleteLines(int count) {
    undoStack_.beginGroup();
    yankBuffer_.clear();

    const int toDelete = std::min(count, buffer_.lineCount() - cursor_.row);
    for (int i = 0; i < toDelete; ++i) {
        const Position before = cursor_;
        const bool dirtyBefore = buffer_.isDirty();
        const std::string lineText = buffer_.line(cursor_.row);
        yankBuffer_.push_back(lineText);

        if (buffer_.lineCount() == 1) {
            buffer_.replaceLine(0, "");
            cursor_ = {0, 0};
            undoStack_.push(UndoRecord{
                ReplaceLineOp{0, lineText, ""},
                before,
                cursor_,
                undoStack_.currentGroup(),
                dirtyBefore
            });
        } else {
            const int delRow = cursor_.row;
            buffer_.eraseLine(delRow);
            clampCursor();
            undoStack_.push(UndoRecord{
                DeleteLineOp{delRow, lineText},
                before,
                cursor_,
                undoStack_.currentGroup(),
                dirtyBefore
            });
        }
    }

    moveFirstNonBlank();
    setStatus(std::to_string(yankBuffer_.size()) + " line(s) deleted");
}

void Editor::yankLines(int count) {
    yankBuffer_.clear();
    const int toYank = std::min(count, buffer_.lineCount() - cursor_.row);
    for (int i = 0; i < toYank; ++i) {
        yankBuffer_.push_back(buffer_.line(cursor_.row + i));
    }
    setStatus(std::to_string(yankBuffer_.size()) + " line(s) yanked");
}

void Editor::pasteLines(bool below) {
    if (yankBuffer_.empty()) {
        return;
    }

    undoStack_.beginGroup();
    const int baseRow = below ? (cursor_.row + 1) : cursor_.row;
    for (std::size_t i = 0; i < yankBuffer_.size(); ++i) {
        const Position before = cursor_;
        const bool dirtyBefore = buffer_.isDirty();
        const int targetRow = baseRow + static_cast<int>(i);
        buffer_.insertLine(targetRow, yankBuffer_[i]);
        const Position after{baseRow, 0};
        undoStack_.push(UndoRecord{
            InsertLineOp{targetRow, yankBuffer_[i]},
            before,
            after,
            undoStack_.currentGroup(),
            dirtyBefore
        });
    }

    cursor_.row = baseRow;
    moveFirstNonBlank();
}

void Editor::joinLines() {
    if (cursor_.row + 1 >= buffer_.lineCount()) {
        return;
    }

    undoStack_.beginGroup();
    const Position before = cursor_;
    const bool dirtyBefore = buffer_.isDirty();
    const int curLen = buffer_.lineLength(cursor_.row);
    const std::string& nextLine = buffer_.line(cursor_.row + 1);

    std::size_t firstNonWs = 0;
    while (firstNonWs < nextLine.size() && isSpaceChar(nextLine[firstNonWs])) {
        ++firstNonWs;
    }

    const std::string trimmedNext = nextLine.substr(firstNonWs);
    const bool needSpace = !buffer_.line(cursor_.row).empty() &&
                           !trimmedNext.empty() &&
                           !isSpaceChar(buffer_.line(cursor_.row).back());

    const std::string oldCur = buffer_.line(cursor_.row);
    const std::string oldNext = nextLine;
    const std::string joined = oldCur + (needSpace ? " " : "") + trimmedNext;

    buffer_.replaceLine(cursor_.row, joined);
    buffer_.eraseLine(cursor_.row + 1);
    cursor_.col = curLen;
    clampCursor();
    preferredCol_ = cursor_.col;

    undoStack_.push(UndoRecord{
        ReplaceLineOp{before.row, oldCur, joined},
        before,
        cursor_,
        undoStack_.currentGroup(),
        dirtyBefore
    });
    undoStack_.push(UndoRecord{
        DeleteLineOp{before.row + 1, oldNext},
        before,
        cursor_,
        undoStack_.currentGroup(),
        dirtyBefore
    });
}

void Editor::executeCommand(const std::string& rawCmd) {
    const std::string cmd = trimWhitespace(rawCmd);
    if (cmd.empty()) {
        return;
    }

    // :<number> jumps to line.
    if (std::all_of(cmd.begin(), cmd.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) {
        int target = 1;
        try {
            target = std::stoi(cmd);
        } catch (...) {
            target = buffer_.lineCount();
        }
        cursor_.row = std::clamp(target - 1, 0, buffer_.lineCount() - 1);
        clampCursor();
        preferredCol_ = cursor_.col;
        return;
    }

    std::istringstream iss(cmd);
    std::string verb;
    iss >> verb;
    std::string arg;
    std::getline(iss, arg);
    arg = trimWhitespace(arg);

    if (verb == "q") {
        if (buffer_.isDirty()) {
            setStatus("No write since last change (add ! to override)", true);
        } else {
            shouldQuit_ = true;
        }
        return;
    }

    if (verb == "q!") {
        shouldQuit_ = true;
        return;
    }

    if (verb == "w" || verb == "wq" || verb == "x") {
        const std::string targetPath = arg.empty() ? buffer_.filePath() : arg;
        if (targetPath.empty()) {
            setStatus("No file name", true);
            return;
        }
        std::size_t bytes = 0;
        std::string err;
        if (!buffer_.saveToFile(targetPath, bytes, err)) {
            setStatus(err, true);
            return;
        }
        language_ = SyntaxHighlighter::detectLanguage(targetPath);
        setStatus("\"" + targetPath + "\" " + std::to_string(buffer_.lineCount()) +
                  "L, " + std::to_string(bytes) + "B written");
        if (verb == "wq" || verb == "x") {
            shouldQuit_ = true;
        }
        return;
    }

    if (verb == "gen") {
        const std::string targetPath = arg.empty() ? buffer_.filePath() : arg;
        if (targetPath.empty()) {
            setStatus("No file name (save with :w <file> first)", true);
            return;
        }
        if (buffer_.isDirty() && arg.empty()) {
            std::size_t bytes = 0;
            std::string err;
            if (!buffer_.saveToFile(targetPath, bytes, err)) {
                setStatus(err, true);
                return;
            }
        }
        if (!genHandler_) {
            setStatus("Context generator is not configured", true);
            return;
        }
        auto [ok, msg] = genHandler_(targetPath);
        setStatus(msg, !ok);
        return;
    }

    if (verb == "set") {
        if (arg == "number" || arg == "nu") {
            showLineNumbers_ = true;
            return;
        }
        if (arg == "nonumber" || arg == "nonu") {
            showLineNumbers_ = false;
            return;
        }
    }

    setStatus("Not an editor command: " + cmd, true);
}

void Editor::performSearch(bool forward) {
    if (lastSearch_.empty()) {
        setStatus("No previous search pattern", true);
        return;
    }

    std::optional<Position> match;
    if (forward) {
        const Position start{cursor_.row, cursor_.col + 1};
        match = buffer_.findNext(lastSearch_, start, true);
    } else {
        const Position start = (cursor_.col > 0)
            ? Position{cursor_.row, cursor_.col - 1}
            : Position{(cursor_.row - 1 + buffer_.lineCount()) % buffer_.lineCount(),
                       buffer_.lineLength((cursor_.row - 1 + buffer_.lineCount()) % buffer_.lineCount())};
        match = buffer_.findPrev(lastSearch_, start, true);
    }

    if (match.has_value()) {
        cursor_ = *match;
        clampCursor();
        preferredCol_ = cursor_.col;
        setStatus((forward ? "/" : "?") + lastSearch_);
    } else {
        setStatus("Pattern not found: " + lastSearch_, true);
    }
}

} // namespace ced
