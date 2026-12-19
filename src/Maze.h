#ifndef MAZE_H
#define MAZE_H

#include <string>
#include <vector>

// Represents a single (row, col) coordinate inside the maze grid.
struct Point {
    int row = 0;
    int col = 0;

    bool operator==(const Point& other) const {
        return row == other.row && col == other.col;
    }

    bool operator!=(const Point& other) const {
        return !(*this == other);
    }
};

// Terrain type stored in each cell of the maze grid.
enum class CellType {
    Open,
    Wall,
    Weighted
};

// Holds the 2D grid, start/end markers, cell costs, and text file I/O.
// Completely independent from raylib and GUI code.
class Maze {
public:
    static constexpr int DEFAULT_ROWS = 20;
    static constexpr int DEFAULT_COLS = 30;
    static constexpr int MIN_ROWS = 10;
    static constexpr int MAX_ROWS = 40;
    static constexpr int MIN_COLS = 10;
    static constexpr int MAX_COLS = 60;
    static constexpr int OPEN_COST = 1;
    static constexpr int WEIGHTED_COST = 5;

    // Creates a maze with default dimensions and default start/end positions.
    Maze(int rows = DEFAULT_ROWS, int cols = DEFAULT_COLS);

    // Resizes the grid (clamped to valid limits) and keeps start/end in bounds.
    void resize(int rows, int cols);

    // Clears all walls and weighted cells back to Open.
    void clear();

    // Sets every cell to Wall (useful before carving a perfect maze).
    void fillWithWalls();

    // Grid dimensions.
    int rows() const { return rows_; }
    int cols() const { return cols_; }

    // Checks whether (row, col) is inside the grid boundaries.
    bool inBounds(int row, int col) const;
    bool inBounds(const Point& p) const;

    // Gets or sets the terrain type of a cell (safely ignores out-of-bounds).
    CellType getCell(int row, int col) const;
    void setCell(int row, int col, CellType type);

    // Returns true if the cell is inside bounds and not a Wall.
    bool isWalkable(int row, int col) const;
    bool isWalkable(const Point& p) const;

    // Returns movement cost for entering a cell (1 for Open, 5 for Weighted).
    int getCost(int row, int col) const;

    // Start and End accessors.
    bool hasStart() const { return hasStart_; }
    bool hasEnd() const { return hasEnd_; }
    Point getStart() const { return start_; }
    Point getEnd() const { return end_; }

    // Places Start or End at (row, col). Returns true if a wall was cleared underneath.
    bool setStart(int row, int col);
    bool setEnd(int row, int col);

    // Clears the Start or End marker (used when testing missing start/end edge cases).
    void clearStart() { hasStart_ = false; }
    void clearEnd() { hasEnd_ = false; }

    // Loads a maze from an ASCII text file ('.' Open, '#' Wall, 'W' Weighted, 'S' Start, 'E' End).
    // Returns true on success; populates message with a friendly description or error.
    bool loadFromFile(const std::string& filePath, std::string& message);

    // Saves the current maze to an ASCII text file.
    // Returns true on success; populates message with a friendly description or error.
    bool saveToFile(const std::string& filePath, std::string& message) const;

private:
    int rows_ = DEFAULT_ROWS;
    int cols_ = DEFAULT_COLS;
    std::vector<std::vector<CellType>> grid_;
    bool hasStart_ = false;
    bool hasEnd_ = false;
    Point start_{0, 0};
    Point end_{0, 0};

    // Clamps row and column counts to the allowed range.
    static int clampValue(int value, int minVal, int maxVal);
};

#endif // MAZE_H
