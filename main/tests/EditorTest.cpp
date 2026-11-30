#include "ced/Editor.hpp"
#include "ced/ITerminal.hpp"
#include "ced/Input.hpp"
#include "ced/Renderer.hpp"

#include <gtest/gtest.h>

#include <deque>
#include <filesystem>

namespace ced {
namespace {

constexpr TerminalSize kView{24, 80};

class FakeTerminal final : public ITerminal {
public:
    explicit FakeTerminal(std::initializer_list<uint8_t> bytes) : bytes_(bytes) {}

    TerminalSize size() const override { return kView; }
    std::optional<uint8_t> readByte(int /*timeoutMs*/) override {
        if (bytes_.empty()) {
            return std::nullopt;
        }
        uint8_t b = bytes_.front();
        bytes_.pop_front();
        return b;
    }
    void writeFrame(std::string_view /*frame*/) override {}
    bool pollResize() override { return false; }

private:
    std::deque<uint8_t> bytes_;
};

void sendText(Editor& ed, std::string_view text) {
    for (char c : text) {
        ed.handleKey({KeyCode::Char, c}, kView);
    }
}

TEST(InputDecoderTest, ParsesEscapeAndArrowSequences) {
    FakeTerminal escOnly{0x1b};
    EXPECT_EQ(InputDecoder::readKey(escOnly), (KeyEvent{KeyCode::Escape, 0}));

    FakeTerminal arrowUp{0x1b, '[', 'A'};
    EXPECT_EQ(InputDecoder::readKey(arrowUp), (KeyEvent{KeyCode::ArrowUp, 0}));

    FakeTerminal delKey{0x1b, '[', '3', '~'};
    EXPECT_EQ(InputDecoder::readKey(delKey), (KeyEvent{KeyCode::Delete, 0}));

    FakeTerminal ctrlR{18};
    EXPECT_EQ(InputDecoder::readKey(ctrlR), (KeyEvent{KeyCode::Ctrl, 'r'}));
}

TEST(EditorTest, InsertAutoIndentAndUndoRedo) {
    Editor ed;
    ed.handleKey({KeyCode::Char, 'i'}, kView);
    EXPECT_EQ(ed.mode(), EditorMode::Insert);

    sendText(ed, "  int x = 1;");
    ed.handleKey({KeyCode::Enter, 0}, kView);
    sendText(ed, "return x;");
    ed.handleKey({KeyCode::Escape, 0}, kView);

    EXPECT_EQ(ed.mode(), EditorMode::Normal);
    ASSERT_EQ(ed.buffer().lineCount(), 2);
    EXPECT_EQ(ed.buffer().line(0), "  int x = 1;");
    EXPECT_EQ(ed.buffer().line(1), "  return x;");

    // One 'u' undoes the entire insert session.
    ed.handleKey({KeyCode::Char, 'u'}, kView);
    EXPECT_EQ(ed.buffer().lineCount(), 1);
    EXPECT_EQ(ed.buffer().line(0), "");
    EXPECT_FALSE(ed.buffer().isDirty());

    // Ctrl+R restores it.
    ed.handleKey({KeyCode::Ctrl, 'r'}, kView);
    EXPECT_EQ(ed.buffer().lineCount(), 2);
    EXPECT_EQ(ed.buffer().line(1), "  return x;");
}

TEST(EditorTest, MotionsYankDeletePasteAndSearch) {
    Editor ed;
    ed.handleKey({KeyCode::Char, 'i'}, kView);
    sendText(ed, "first line");
    ed.handleKey({KeyCode::Enter, 0}, kView);
    sendText(ed, "second target");
    ed.handleKey({KeyCode::Enter, 0}, kView);
    sendText(ed, "third line");
    ed.handleKey({KeyCode::Escape, 0}, kView);

    // gg jumps to top, yy yanks, G jumps to bottom, p pastes.
    sendText(ed, "ggyyGp");
    ASSERT_EQ(ed.buffer().lineCount(), 4);
    EXPECT_EQ(ed.buffer().line(3), "first line");

    // dd deletes current line.
    sendText(ed, "dd");
    ASSERT_EQ(ed.buffer().lineCount(), 3);

    // Search forward with /target<Enter>.
    sendText(ed, "gg/target");
    ed.handleKey({KeyCode::Enter, 0}, kView);
    EXPECT_EQ(ed.cursor(), (Position{1, 7}));
}

TEST(EditorTest, DirtyQuitProtectionAndSaveQuit) {
    const auto path = std::filesystem::temp_directory_path() / "ced_editor_cmd_test.cpp";
    std::filesystem::remove(path);

    Editor ed;
    ed.openFile(path.string());
    EXPECT_EQ(ed.language(), Language::Cpp);

    ed.handleKey({KeyCode::Char, 'i'}, kView);
    sendText(ed, "int a = 5;");
    ed.handleKey({KeyCode::Escape, 0}, kView);

    // :q should refuse when buffer is dirty.
    sendText(ed, ":q");
    ed.handleKey({KeyCode::Enter, 0}, kView);
    EXPECT_FALSE(ed.shouldQuit());
    EXPECT_TRUE(ed.statusIsError());

    // :wq should save and quit.
    sendText(ed, ":wq");
    ed.handleKey({KeyCode::Enter, 0}, kView);
    EXPECT_TRUE(ed.shouldQuit());
    EXPECT_TRUE(std::filesystem::exists(path));

    const std::string frame = Renderer::render(ed, kView);
    EXPECT_NE(frame.find("NORMAL"), std::string::npos);
    EXPECT_NE(frame.find("C++"), std::string::npos);

    std::filesystem::remove(path);
}

TEST(EditorTest, GenCommandInvokesHandlerAndReportsErrors) {
    const auto path = std::filesystem::temp_directory_path() / "ced_editor_gen_test.cpp";
    std::filesystem::remove(path);

    Editor ed;
    // :gen without file name should fail cleanly.
    sendText(ed, ":gen");
    ed.handleKey({KeyCode::Enter, 0}, kView);
    EXPECT_TRUE(ed.statusIsError());

    ed.openFile(path.string());
    ed.handleKey({KeyCode::Char, 'i'}, kView);
    sendText(ed, "int g = 1;");
    ed.handleKey({KeyCode::Escape, 0}, kView);

    std::string calledWith;
    ed.setGenHandler([&](const std::string& p) -> std::pair<bool, std::string> {
        calledWith = p;
        return {true, "Generated in engg/"};
    });

    sendText(ed, ":gen");
    ed.handleKey({KeyCode::Enter, 0}, kView);
    EXPECT_FALSE(ed.statusIsError());
    EXPECT_EQ(calledWith, path.string());
    EXPECT_EQ(ed.statusMessage(), "Generated in engg/");
    EXPECT_FALSE(ed.buffer().isDirty());

    std::filesystem::remove(path);
}

} // namespace
} // namespace ced
