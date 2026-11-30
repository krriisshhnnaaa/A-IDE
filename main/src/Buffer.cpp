#include "ced/Buffer.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace ced {

Buffer::Buffer() : lines_{""} {}

bool Buffer::loadFromFile(const std::string& path, std::string& errorOut) {
    filePath_ = path;
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        if (ec) {
            errorOut = "Cannot access file: " + ec.message();
            return false;
        }
        lines_ = {""};
        dirty_ = false;
        return true;
    }

    if (std::filesystem::is_directory(path, ec)) {
        errorOut = "Path is a directory";
        return false;
    }

    std::ifstream in(path, std::ios::binary);
    if (!in) {
        errorOut = "Failed to open file for reading";
        return false;
    }

    std::vector<std::string> loaded;
    std::string current;
    while (std::getline(in, current)) {
        if (!current.empty() && current.back() == '\r') {
            current.pop_back();
        }
        loaded.push_back(std::move(current));
    }

    if (loaded.empty()) {
        loaded.emplace_back("");
    }

    lines_ = std::move(loaded);
    dirty_ = false;
    return true;
}

bool Buffer::saveToFile(const std::string& path, std::size_t& bytesOut, std::string& errorOut) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        errorOut = "Failed to open file for writing";
        return false;
    }

    std::size_t totalBytes = 0;
    const bool emptySingleLine = (lines_.size() == 1 && lines_[0].empty());
    if (!emptySingleLine) {
        for (const auto& l : lines_) {
            out.write(l.data(), static_cast<std::streamsize>(l.size()));
            out.put('\n');
            totalBytes += l.size() + 1;
        }
    }

    if (!out.good()) {
        errorOut = "Write error while saving file";
        return false;
    }

    filePath_ = path;
    dirty_ = false;
    bytesOut = totalBytes;
    return true;
}

const std::string& Buffer::line(int row) const {
    static const std::string kEmpty;
    if (row < 0 || row >= lineCount()) {
        return kEmpty;
    }
    return lines_[static_cast<std::size_t>(row)];
}

int Buffer::lineLength(int row) const {
    return static_cast<int>(line(row).size());
}

void Buffer::insertChar(int row, int col, char ch) {
    if (row < 0 || row >= lineCount()) {
        return;
    }
    auto& target = lines_[static_cast<std::size_t>(row)];
    const int clampedCol = std::clamp(col, 0, static_cast<int>(target.size()));
    target.insert(target.begin() + clampedCol, ch);
    dirty_ = true;
}

void Buffer::eraseChar(int row, int col) {
    if (row < 0 || row >= lineCount()) {
        return;
    }
    auto& target = lines_[static_cast<std::size_t>(row)];
    if (col < 0 || col >= static_cast<int>(target.size())) {
        return;
    }
    target.erase(target.begin() + col);
    dirty_ = true;
}

void Buffer::splitLine(int row, int col) {
    if (row < 0 || row >= lineCount()) {
        return;
    }
    auto& target = lines_[static_cast<std::size_t>(row)];
    const int clampedCol = std::clamp(col, 0, static_cast<int>(target.size()));
    std::string tail = target.substr(static_cast<std::size_t>(clampedCol));
    target.erase(static_cast<std::size_t>(clampedCol));
    lines_.insert(lines_.begin() + row + 1, std::move(tail));
    dirty_ = true;
}

void Buffer::joinWithNext(int row) {
    if (row < 0 || row + 1 >= lineCount()) {
        return;
    }
    lines_[static_cast<std::size_t>(row)] += lines_[static_cast<std::size_t>(row + 1)];
    lines_.erase(lines_.begin() + row + 1);
    dirty_ = true;
}

void Buffer::insertLine(int row, std::string text) {
    const int clampedRow = std::clamp(row, 0, lineCount());
    lines_.insert(lines_.begin() + clampedRow, std::move(text));
    dirty_ = true;
}

void Buffer::eraseLine(int row) {
    if (row < 0 || row >= lineCount()) {
        return;
    }
    if (lines_.size() == 1) {
        lines_[0].clear();
    } else {
        lines_.erase(lines_.begin() + row);
    }
    dirty_ = true;
}

void Buffer::replaceLine(int row, std::string text) {
    if (row < 0 || row >= lineCount()) {
        return;
    }
    lines_[static_cast<std::size_t>(row)] = std::move(text);
    dirty_ = true;
}

std::optional<Position> Buffer::findNext(std::string_view query, Position from, bool wrap) const {
    if (query.empty() || lines_.empty()) {
        return std::nullopt;
    }

    const int n = lineCount();
    const int startRow = std::clamp(from.row, 0, n - 1);
    const int startCol = std::max(0, from.col);

    for (int offset = 0; offset < n; ++offset) {
        const int r = (startRow + offset) % n;
        if (!wrap && startRow + offset >= n) {
            break;
        }
        const std::string& l = lines_[static_cast<std::size_t>(r)];
        const std::size_t searchFrom = (offset == 0) ? static_cast<std::size_t>(startCol) : 0;
        if (searchFrom <= l.size()) {
            const std::size_t found = l.find(query, searchFrom);
            if (found != std::string::npos) {
                return Position{r, static_cast<int>(found)};
            }
        }
    }

    if (wrap && startCol > 0) {
        const std::string& l = lines_[static_cast<std::size_t>(startRow)];
        const std::size_t found = l.find(query, 0);
        if (found != std::string::npos && static_cast<int>(found) < startCol) {
            return Position{startRow, static_cast<int>(found)};
        }
    }

    return std::nullopt;
}

std::optional<Position> Buffer::findPrev(std::string_view query, Position from, bool wrap) const {
    if (query.empty() || lines_.empty()) {
        return std::nullopt;
    }

    const int n = lineCount();
    const int startRow = std::clamp(from.row, 0, n - 1);

    for (int offset = 0; offset < n; ++offset) {
        const int rawRow = startRow - offset;
        if (!wrap && rawRow < 0) {
            break;
        }
        const int r = (rawRow % n + n) % n;
        const std::string& l = lines_[static_cast<std::size_t>(r)];
        if (offset == 0) {
            if (from.col < 0) {
                continue;
            }
            const std::size_t maxPos = static_cast<std::size_t>(from.col);
            const std::size_t found = l.rfind(query, maxPos);
            if (found != std::string::npos) {
                return Position{r, static_cast<int>(found)};
            }
        } else {
            const std::size_t found = l.rfind(query);
            if (found != std::string::npos) {
                return Position{r, static_cast<int>(found)};
            }
        }
    }

    if (wrap) {
        const std::string& l = lines_[static_cast<std::size_t>(startRow)];
        const std::size_t found = l.rfind(query);
        if (found != std::string::npos && static_cast<int>(found) > from.col) {
            return Position{startRow, static_cast<int>(found)};
        }
    }

    return std::nullopt;
}

} // namespace ced
