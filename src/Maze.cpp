#include "Maze.h"

#include <cctype>
#include <fstream>
#include <sstream>

int Maze::clampValue(int value, int minVal, int maxVal) {
    if (value < minVal) {
        return minVal;
    }
    if (value > maxVal) {
        return maxVal;
    }
    return value;
}

Maze::Maze(int rows, int cols) {
    resize(rows, cols);
}

void Maze::resize(int rows, int cols) {
    rows_ = clampValue(rows, MIN_ROWS, MAX_ROWS);
    cols_ = clampValue(cols, MIN_COLS, MAX_COLS);
    grid_.assign(rows_, std::vector<CellType>(cols_, CellType::Open));

    // Place default Start near the left side and End near the right side.
    start_ = {rows_ / 2, cols_ / 6};
    end_ = {rows_ / 2, cols_ - 1 - cols_ / 6};
    if (start_ == end_) {
        end_ = {rows_ - 1, cols_ - 1};
    }
    hasStart_ = true;
    hasEnd_ = true;
}

void Maze::clear() {
    for (int r = 0; r < rows_; ++r) {
        for (int c = 0; c < cols_; ++c) {
            grid_[r][c] = CellType::Open;
        }
    }
}

void Maze::fillWithWalls() {
    for (int r = 0; r < rows_; ++r) {
        for (int c = 0; c < cols_; ++c) {
            grid_[r][c] = CellType::Wall;
        }
    }
}

bool Maze::inBounds(int row, int col) const {
    return row >= 0 && row < rows_ && col >= 0 && col < cols_;
}

bool Maze::inBounds(const Point& p) const {
    return inBounds(p.row, p.col);
}

CellType Maze::getCell(int row, int col) const {
    if (!inBounds(row, col)) {
        return CellType::Wall;
    }
    return grid_[row][col];
}

void Maze::setCell(int row, int col, CellType type) {
    if (!inBounds(row, col)) {
        return;
    }
    grid_[row][col] = type;
}

bool Maze::isWalkable(int row, int col) const {
    return inBounds(row, col) && grid_[row][col] != CellType::Wall;
}

bool Maze::isWalkable(const Point& p) const {
    return isWalkable(p.row, p.col);
}

int Maze::getCost(int row, int col) const {
    if (!inBounds(row, col)) {
        return OPEN_COST;
    }
    return (grid_[row][col] == CellType::Weighted) ? WEIGHTED_COST : OPEN_COST;
}

bool Maze::setStart(int row, int col) {
    if (!inBounds(row, col)) {
        return false;
    }
    bool clearedWall = (grid_[row][col] == CellType::Wall);
    if (clearedWall) {
        grid_[row][col] = CellType::Open;
    }
    start_ = {row, col};
    hasStart_ = true;
    return clearedWall;
}

bool Maze::setEnd(int row, int col) {
    if (!inBounds(row, col)) {
        return false;
    }
    bool clearedWall = (grid_[row][col] == CellType::Wall);
    if (clearedWall) {
        grid_[row][col] = CellType::Open;
    }
    end_ = {row, col};
    hasEnd_ = true;
    return clearedWall;
}

bool Maze::loadFromFile(const std::string& filePath, std::string& message) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        message = "Could not open file: " + filePath;
        return false;
    }

    // Read all non-empty lines while stripping trailing carriage returns.
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        // Ignore comment lines starting with ';' or completely empty lines.
        if (line.empty() || line[0] == ';') {
            continue;
        }
        lines.push_back(line);
    }

    if (lines.empty()) {
        message = "File is empty or contains no maze data.";
        return false;
    }

    int fileRows = static_cast<int>(lines.size());
    int fileCols = static_cast<int>(lines[0].size());

    if (fileRows < MIN_ROWS || fileRows > MAX_ROWS ||
        fileCols < MIN_COLS || fileCols > MAX_COLS) {
        std::ostringstream oss;
        oss << "Maze size " << fileRows << "x" << fileCols
            << " is out of range (" << MIN_ROWS << "-" << MAX_ROWS
            << " rows, " << MIN_COLS << "-" << MAX_COLS << " cols).";
        message = oss.str();
        return false;
    }

    // Validate uniform row length and allowed characters before overwriting state.
    std::vector<std::vector<CellType>> parsed(
        fileRows, std::vector<CellType>(fileCols, CellType::Open));
    bool foundStart = false;
    bool foundEnd = false;
    Point parsedStart{0, 0};
    Point parsedEnd{0, 0};

    for (int r = 0; r < fileRows; ++r) {
        if (static_cast<int>(lines[r].size()) != fileCols) {
            std::ostringstream oss;
            oss << "Invalid maze: row " << (r + 1) << " has wrong length.";
            message = oss.str();
            return false;
        }

        for (int c = 0; c < fileCols; ++c) {
            char ch = static_cast<char>(std::toupper(static_cast<unsigned char>(lines[r][c])));
            if (ch == '.' || ch == ' ') {
                parsed[r][c] = CellType::Open;
            } else if (ch == '#') {
                parsed[r][c] = CellType::Wall;
            } else if (ch == 'W' || ch == '~') {
                parsed[r][c] = CellType::Weighted;
            } else if (ch == 'S') {
                if (foundStart) {
                    message = "Invalid maze: more than one Start (S) found.";
                    return false;
                }
                parsed[r][c] = CellType::Open;
                parsedStart = {r, c};
                foundStart = true;
            } else if (ch == 'E') {
                if (foundEnd) {
                    message = "Invalid maze: more than one End (E) found.";
                    return false;
                }
                parsed[r][c] = CellType::Open;
                parsedEnd = {r, c};
                foundEnd = true;
            } else {
                std::ostringstream oss;
                oss << "Invalid character '" << lines[r][c]
                    << "' at row " << (r + 1) << ", col " << (c + 1) << ".";
                message = oss.str();
                return false;
            }
        }
    }

    // Commit parsed grid to this Maze object.
    rows_ = fileRows;
    cols_ = fileCols;
    grid_ = std::move(parsed);
    hasStart_ = foundStart;
    hasEnd_ = foundEnd;
    start_ = parsedStart;
    end_ = parsedEnd;

    if (!hasStart_ || !hasEnd_) {
        message = "Loaded maze, but Start or End marker is missing.";
    } else {
        std::ostringstream oss;
        oss << "Loaded " << rows_ << "x" << cols_ << " maze successfully.";
        message = oss.str();
    }
    return true;
}

bool Maze::saveToFile(const std::string& filePath, std::string& message) const {
    std::ofstream file(filePath);
    if (!file.is_open()) {
        message = "Could not save file: " + filePath;
        return false;
    }

    for (int r = 0; r < rows_; ++r) {
        for (int c = 0; c < cols_; ++c) {
            if (hasStart_ && start_.row == r && start_.col == c) {
                file << 'S';
            } else if (hasEnd_ && end_.row == r && end_.col == c) {
                file << 'E';
            } else if (grid_[r][c] == CellType::Wall) {
                file << '#';
            } else if (grid_[r][c] == CellType::Weighted) {
                file << 'W';
            } else {
                file << '.';
            }
        }
        file << '\n';
    }

    if (!file.good()) {
        message = "Error while writing file: " + filePath;
        return false;
    }

    std::ostringstream oss;
    oss << "Saved " << rows_ << "x" << cols_ << " maze to file.";
    message = oss.str();
    return true;
}
