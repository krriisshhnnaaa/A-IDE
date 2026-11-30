#pragma once

#include "ced/Buffer.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace ced {

struct InsertCharOp {
    int row = 0;
    int col = 0;
    char ch = '\0';
};

struct DeleteCharOp {
    int row = 0;
    int col = 0;
    char ch = '\0';
};

struct SplitLineOp {
    int row = 0;
    int col = 0;
};

struct JoinLineOp {
    int row = 0;
    int col = 0;
};

struct InsertLineOp {
    int row = 0;
    std::string text;
};

struct DeleteLineOp {
    int row = 0;
    std::string text;
};

struct ReplaceLineOp {
    int row = 0;
    std::string oldText;
    std::string newText;
};

using EditOp = std::variant<
    InsertCharOp,
    DeleteCharOp,
    SplitLineOp,
    JoinLineOp,
    InsertLineOp,
    DeleteLineOp,
    ReplaceLineOp>;

struct UndoRecord {
    EditOp op;
    Position beforeCursor;
    Position afterCursor;
    std::uint64_t groupId = 0;
    bool wasDirtyBefore = false;
};

/**
 * Multi-level grouped undo/redo stack operating on Buffer mutations.
 */
class UndoStack {
public:
    std::uint64_t beginGroup();
    std::uint64_t currentGroup() const { return currentGroupId_; }

    void push(UndoRecord record);
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }

    std::optional<Position> undo(Buffer& buffer);
    std::optional<Position> redo(Buffer& buffer);

    void clear();

private:
    std::vector<UndoRecord> undo_;
    std::vector<UndoRecord> redo_;
    std::uint64_t nextGroupId_ = 1;
    std::uint64_t currentGroupId_ = 1;
};

} // namespace ced
