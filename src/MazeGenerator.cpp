#include "MazeGenerator.h"

#include "Stack.h"

#include <random>
#include <vector>

namespace {

// Returns a reusable thread-local random engine seeded from std::random_device.
std::mt19937& getRng() {
    static std::random_device rd;
    static std::mt19937 engine(rd());
    return engine;
}

// Ensures a cell and its direct neighbor link to the carved maze if dimensions are even.
void connectEndpoint(Maze& maze, const Point& p) {
    maze.setCell(p.row, p.col, CellType::Open);
    int rows = maze.rows();
    int cols = maze.cols();

    // Check if any orthogonal neighbor is already open.
    const int dr[4] = {-1, 0, 1, 0};
    const int dc[4] = {0, 1, 0, -1};
    for (int d = 0; d < 4; ++d) {
        int nr = p.row + dr[d];
        int nc = p.col + dc[d];
        if (maze.isWalkable(nr, nc)) {
            return;
        }
    }

    // If surrounded by walls, open one step inward toward the center.
    int tr = (p.row < rows / 2) ? p.row + 1 : p.row - 1;
    int tc = (p.col < cols / 2) ? p.col + 1 : p.col - 1;
    if (maze.inBounds(tr, p.col)) {
        maze.setCell(tr, p.col, CellType::Open);
    }
    if (maze.inBounds(p.row, tc)) {
        maze.setCell(p.row, tc, CellType::Open);
    }
}

} // namespace

void generateRandomMaze(Maze& maze, double wallDensity) {
    if (wallDensity < 0.0) {
        wallDensity = 0.0;
    }
    if (wallDensity > 0.70) {
        wallDensity = 0.70;
    }

    maze.clear();
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    std::mt19937& rng = getRng();

    int rows = maze.rows();
    int cols = maze.cols();

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            if (maze.hasStart() && maze.getStart().row == r && maze.getStart().col == c) {
                continue;
            }
            if (maze.hasEnd() && maze.getEnd().row == r && maze.getEnd().col == c) {
                continue;
            }
            if (dist(rng) < wallDensity) {
                maze.setCell(r, c, CellType::Wall);
            }
        }
    }
}

void generatePerfectMaze(Maze& maze) {
    int rows = maze.rows();
    int cols = maze.cols();
    maze.fillWithWalls();

    // Carve on odd row/col cells so walls cleanly separate every corridor.
    const int dr[4] = {-2, 0, 2, 0};
    const int dc[4] = {0, 2, 0, -2};

    std::vector<std::vector<bool>> carved(rows, std::vector<bool>(cols, false));
    Stack<Point> stack;
    std::mt19937& rng = getRng();

    Point origin{1, 1};
    carved[origin.row][origin.col] = true;
    maze.setCell(origin.row, origin.col, CellType::Open);
    stack.push(origin);

    while (!stack.empty()) {
        Point current = stack.top();

        // Collect all uncarved cells two steps away.
        std::vector<int> candidates;
        for (int d = 0; d < 4; ++d) {
            int nr = current.row + dr[d];
            int nc = current.col + dc[d];
            if (nr >= 1 && nr < rows - 1 && nc >= 1 && nc < cols - 1 && !carved[nr][nc]) {
                candidates.push_back(d);
            }
        }

        if (candidates.empty()) {
            // Dead end: backtrack using our custom Stack.
            stack.pop();
            continue;
        }

        std::uniform_int_distribution<std::size_t> pick(0, candidates.size() - 1);
        int chosenDir = candidates[pick(rng)];

        int wallR = current.row + dr[chosenDir] / 2;
        int wallC = current.col + dc[chosenDir] / 2;
        int nextR = current.row + dr[chosenDir];
        int nextC = current.col + dc[chosenDir];

        // Carve the wall between current and next cell, then advance.
        maze.setCell(wallR, wallC, CellType::Open);
        maze.setCell(nextR, nextC, CellType::Open);
        carved[nextR][nextC] = true;
        stack.push({nextR, nextC});
    }

    // Place Start near the top-left corridor and End near the bottom-right corridor.
    int endR = (rows - 2) % 2 == 1 ? rows - 2 : rows - 3;
    int endC = (cols - 2) % 2 == 1 ? cols - 2 : cols - 3;
    if (endR < 1) endR = rows - 2;
    if (endC < 1) endC = cols - 2;

    maze.setStart(1, 1);
    maze.setEnd(endR, endC);
    connectEndpoint(maze, maze.getStart());
    connectEndpoint(maze, maze.getEnd());
}

void clearMaze(Maze& maze) {
    maze.clear();
}
