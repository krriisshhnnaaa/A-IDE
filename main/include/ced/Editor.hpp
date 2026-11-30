#pragma once

#include "ced/Buffer.hpp"
#include "ced/ITerminal.hpp"
#include "ced/Input.hpp"
#include "ced/Syntax.hpp"
#include "ced/UndoStack.hpp"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace ced {

enum class EditorMode {
    Normal,
    Insert,
    Command,
    Search
};

/**
 * Core modal editor state machine (Normal, Insert, Command, Search).
 * Decoupled from POSIX I/O so every keystroke and state transition is unit-testable.
 */
class Editor {
public:
    using GenHandler = std::function<std::pair<bool, std::string>(const std::string& filePath)>;

    Editor();

    bool openFile(const std::string& path);
    void setGenHandler(GenHandler handler) { genHandler_ = std::move(handler); }

    void handleKey(KeyEvent event, TerminalSize viewSize);
    void ensureCursorVisible(TerminalSize viewSize);

    EditorMode mode() const { return mode_; }
    const Buffer& buffer() const { return buffer_; }
    Position cursor() const { return cursor_; }
    int rowOffset() const { return rowOffset_; }
    int colOffset() const { return colOffset_; }

    bool shouldQuit() const { return shouldQuit_; }
    bool showLineNumbers() const { return showLineNumbers_; }
    Language language() const { return language_; }

    const std::string& commandInput() const { return commandInput_; }
    const std::string& searchInput() const { return searchInput_; }
    const std::string& activeSearchQuery() const { return lastSearch_; }
    const std::string& statusMessage() const { return statusMessage_; }
    bool statusIsError() const { return statusIsError_; }

    static constexpr int kTabWidth = 4;
    static int visualColumn(const std::string& line, int col);
    int gutterWidth() const;

private:
    void handleNormalKey(KeyEvent event, TerminalSize viewSize);
    void handleInsertKey(KeyEvent event);
    void handleCommandKey(KeyEvent event);
    void handleSearchKey(KeyEvent event);

    void clampCursor();
    void moveLeft(int count);
    void moveRight(int count);
    void moveUp(int count);
    void moveDown(int count);
    void moveWordForward(int count);
    void moveWordBackward(int count);
    void moveFirstNonBlank();

    void enterInsertMode(bool beginNewGroup = true);
    void exitInsertMode();

    void deleteCharUnderCursor(int count);
    void deleteLines(int count);
    void yankLines(int count);
    void pasteLines(bool below);
    void joinLines();
    void executeCommand(const std::string& cmd);
    void performSearch(bool forward);

    void setStatus(std::string msg, bool isError = false);
    int takeCountOrDefault(int def = 1);

    Buffer buffer_;
    UndoStack undoStack_;
    Language language_ = Language::PlainText;

    EditorMode mode_ = EditorMode::Normal;
    Position cursor_{0, 0};
    int preferredCol_ = 0;
    int rowOffset_ = 0;
    int colOffset_ = 0;

    char pendingOp_ = '\0';
    int countPrefix_ = 0;

    std::vector<std::string> yankBuffer_;
    std::string commandInput_;
    std::string searchInput_;
    std::string lastSearch_;

    std::string statusMessage_;
    bool statusIsError_ = false;
    bool showLineNumbers_ = true;
    bool shouldQuit_ = false;
    GenHandler genHandler_;
};

} // namespace ced
