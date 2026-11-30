#include "ced/Buffer.hpp"
#include "ced/UndoStack.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

namespace ced {
namespace {

TEST(BufferTest, LoadSaveRoundTrip) {
    const auto tempDir = std::filesystem::temp_directory_path();
    const auto path = tempDir / "ced_buffer_roundtrip_test.txt";
    std::filesystem::remove(path);

    Buffer buf;
    std::string err;
    // Non-existent file creates an empty named buffer.
    ASSERT_TRUE(buf.loadFromFile(path.string(), err));
    EXPECT_EQ(buf.lineCount(), 1);
    EXPECT_FALSE(buf.isDirty());

    buf.insertChar(0, 0, 'h');
    buf.insertChar(0, 1, 'i');
    buf.splitLine(0, 2);
    buf.insertChar(1, 0, '!');
    EXPECT_TRUE(buf.isDirty());

    std::size_t bytes = 0;
    ASSERT_TRUE(buf.saveToFile(path.string(), bytes, err));
    EXPECT_FALSE(buf.isDirty());
    EXPECT_EQ(bytes, 5u); // "hi\n!\n"

    Buffer reloaded;
    ASSERT_TRUE(reloaded.loadFromFile(path.string(), err));
    ASSERT_EQ(reloaded.lineCount(), 2);
    EXPECT_EQ(reloaded.line(0), "hi");
    EXPECT_EQ(reloaded.line(1), "!");

    std::filesystem::remove(path);
}

TEST(BufferTest, SearchForwardAndBackwardWithWrap) {
    Buffer buf;
    buf.replaceLine(0, "alpha beta alpha");
    buf.insertLine(1, "gamma alpha");

    auto m1 = buf.findNext("alpha", {0, 1});
    ASSERT_TRUE(m1.has_value());
    EXPECT_EQ(*m1, (Position{0, 11}));

    auto m2 = buf.findNext("alpha", {0, 12});
    ASSERT_TRUE(m2.has_value());
    EXPECT_EQ(*m2, (Position{1, 6}));

    auto mWrap = buf.findNext("alpha", {1, 7}, true);
    ASSERT_TRUE(mWrap.has_value());
    EXPECT_EQ(*mWrap, (Position{0, 0}));

    auto prev = buf.findPrev("alpha", {0, 10});
    ASSERT_TRUE(prev.has_value());
    EXPECT_EQ(*prev, (Position{0, 0}));

    auto prevWrap = buf.findPrev("beta", {0, 0}, true);
    ASSERT_TRUE(prevWrap.has_value());
    EXPECT_EQ(*prevWrap, (Position{0, 6}));
}

TEST(UndoStackTest, GroupedUndoAndRedo) {
    Buffer buf;
    UndoStack stack;

    stack.beginGroup();
    buf.insertChar(0, 0, 'a');
    stack.push({InsertCharOp{0, 0, 'a'}, {0, 0}, {0, 1}, stack.currentGroup(), false});
    buf.insertChar(0, 1, 'b');
    stack.push({InsertCharOp{0, 1, 'b'}, {0, 1}, {0, 2}, stack.currentGroup(), true});

    EXPECT_EQ(buf.line(0), "ab");
    EXPECT_TRUE(buf.isDirty());

    auto cur = stack.undo(buf);
    ASSERT_TRUE(cur.has_value());
    EXPECT_EQ(*cur, (Position{0, 0}));
    EXPECT_EQ(buf.line(0), "");
    EXPECT_FALSE(buf.isDirty());

    cur = stack.redo(buf);
    ASSERT_TRUE(cur.has_value());
    EXPECT_EQ(*cur, (Position{0, 2}));
    EXPECT_EQ(buf.line(0), "ab");
    EXPECT_TRUE(buf.isDirty());
}

} // namespace
} // namespace ced
