#include "ced/UndoStack.hpp"

namespace ced {

namespace {

void applyForward(Buffer& buffer, const EditOp& op) {
    std::visit(
        [&](const auto& act) {
            using T = std::decay_t<decltype(act)>;
            if constexpr (std::is_same_v<T, InsertCharOp>) {
                buffer.insertChar(act.row, act.col, act.ch);
            } else if constexpr (std::is_same_v<T, DeleteCharOp>) {
                buffer.eraseChar(act.row, act.col);
            } else if constexpr (std::is_same_v<T, SplitLineOp>) {
                buffer.splitLine(act.row, act.col);
            } else if constexpr (std::is_same_v<T, JoinLineOp>) {
                buffer.joinWithNext(act.row);
            } else if constexpr (std::is_same_v<T, InsertLineOp>) {
                buffer.insertLine(act.row, act.text);
            } else if constexpr (std::is_same_v<T, DeleteLineOp>) {
                buffer.eraseLine(act.row);
            } else if constexpr (std::is_same_v<T, ReplaceLineOp>) {
                buffer.replaceLine(act.row, act.newText);
            }
        },
        op);
}

void applyInverse(Buffer& buffer, const EditOp& op) {
    std::visit(
        [&](const auto& act) {
            using T = std::decay_t<decltype(act)>;
            if constexpr (std::is_same_v<T, InsertCharOp>) {
                buffer.eraseChar(act.row, act.col);
            } else if constexpr (std::is_same_v<T, DeleteCharOp>) {
                buffer.insertChar(act.row, act.col, act.ch);
            } else if constexpr (std::is_same_v<T, SplitLineOp>) {
                buffer.joinWithNext(act.row);
            } else if constexpr (std::is_same_v<T, JoinLineOp>) {
                buffer.splitLine(act.row, act.col);
            } else if constexpr (std::is_same_v<T, InsertLineOp>) {
                buffer.eraseLine(act.row);
            } else if constexpr (std::is_same_v<T, DeleteLineOp>) {
                buffer.insertLine(act.row, act.text);
            } else if constexpr (std::is_same_v<T, ReplaceLineOp>) {
                buffer.replaceLine(act.row, act.oldText);
            }
        },
        op);
}

} // namespace

std::uint64_t UndoStack::beginGroup() {
    currentGroupId_ = ++nextGroupId_;
    return currentGroupId_;
}

void UndoStack::push(UndoRecord record) {
    if (record.groupId == 0) {
        record.groupId = currentGroupId_;
    }
    undo_.push_back(std::move(record));
    redo_.clear();
}

std::optional<Position> UndoStack::undo(Buffer& buffer) {
    if (undo_.empty()) {
        return std::nullopt;
    }

    const std::uint64_t targetGroup = undo_.back().groupId;
    Position restoredCursor{};
    bool dirtyBefore = true;

    while (!undo_.empty() && undo_.back().groupId == targetGroup) {
        UndoRecord rec = std::move(undo_.back());
        undo_.pop_back();
        applyInverse(buffer, rec.op);
        restoredCursor = rec.beforeCursor;
        dirtyBefore = rec.wasDirtyBefore;
        redo_.push_back(std::move(rec));
    }

    buffer.setDirty(dirtyBefore);
    return restoredCursor;
}

std::optional<Position> UndoStack::redo(Buffer& buffer) {
    if (redo_.empty()) {
        return std::nullopt;
    }

    const std::uint64_t targetGroup = redo_.back().groupId;
    Position restoredCursor{};

    while (!redo_.empty() && redo_.back().groupId == targetGroup) {
        UndoRecord rec = std::move(redo_.back());
        redo_.pop_back();
        applyForward(buffer, rec.op);
        restoredCursor = rec.afterCursor;
        undo_.push_back(std::move(rec));
    }

    buffer.setDirty(true);
    return restoredCursor;
}

void UndoStack::clear() {
    undo_.clear();
    redo_.clear();
    nextGroupId_ = 1;
    currentGroupId_ = 1;
}

} // namespace ced
