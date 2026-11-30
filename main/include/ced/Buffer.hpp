#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ced {

struct Position {
    int row = 0;
    int col = 0;

    bool operator==(const Position&) const = default;
};

/**
 * Line-oriented text buffer with file I/O, search, and low-level mutations.
 */
class Buffer {
public:
    Buffer();

    bool loadFromFile(const std::string& path, std::string& errorOut);
    bool saveToFile(const std::string& path, std::size_t& bytesOut, std::string& errorOut);

    const std::string& filePath() const { return filePath_; }
    void setFilePath(std::string path) { filePath_ = std::move(path); }

    bool isDirty() const { return dirty_; }
    void setDirty(bool dirty) { dirty_ = dirty; }

    int lineCount() const { return static_cast<int>(lines_.size()); }
    const std::vector<std::string>& lines() const { return lines_; }
    const std::string& line(int row) const;
    int lineLength(int row) const;

    void insertChar(int row, int col, char ch);
    void eraseChar(int row, int col);
    void splitLine(int row, int col);
    void joinWithNext(int row);
    void insertLine(int row, std::string text);
    void eraseLine(int row);
    void replaceLine(int row, std::string text);

    std::optional<Position> findNext(std::string_view query, Position from, bool wrap = true) const;
    std::optional<Position> findPrev(std::string_view query, Position from, bool wrap = true) const;

private:
    std::vector<std::string> lines_;
    std::string filePath_;
    bool dirty_ = false;
};

} // namespace ced
