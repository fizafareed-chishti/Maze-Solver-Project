#include "Algorithms.h"

#include "MinHeap.h"
#include "Queue.h"
#include "Stack.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>

namespace {

// Four orthogonal movement directions: Up, Right, Down, Left.
constexpr int DR[4] = {-1, 0, 1, 0};
constexpr int DC[4] = {0, 1, 0, -1};

// Node stored inside our custom MinHeap for Dijkstra and A*.
struct HeapNode {
    int priority = 0;  // gCost for Dijkstra, fCost (g + h) for A*
    int gCost = 0;     // Distance from start so far (tie-breaker / staleness check)
    Point pos{0, 0};

    // MinHeap pops the node with the smallest priority first.
    bool operator<(const HeapNode& other) const {
        if (priority != other.priority) {
            return priority < other.priority;
        }
        // Tie-break on smaller gCost so A* prefers paths closer to the goal.
        if (gCost != other.gCost) {
            return gCost > other.gCost;
        }
        if (pos.row != other.pos.row) {
            return pos.row < other.pos.row;
        }
        return pos.col < other.pos.col;
    }
};

// Manhattan distance heuristic: admissible when every step costs at least 1.
int manhattanDistance(const Point& a, const Point& b) {
    return std::abs(a.row - b.row) + std::abs(a.col - b.col);
}

// Validates start and end before running any search.
// Returns true if the algorithm can run normally, or fills earlyResult and returns false.
bool validateEndpoints(const Maze& maze, Result& earlyResult) {
    if (!maze.hasStart() || !maze.hasEnd()) {
        earlyResult.found = false;
        return false;
    }

    Point start = maze.getStart();
    Point end = maze.getEnd();

    if (!maze.isWalkable(start) || !maze.isWalkable(end)) {
        earlyResult.found = false;
        return false;
    }

    // Trivial edge case: start and end are the exact same cell.
    if (start == end) {
        earlyResult.visitedOrder.push_back(start);
        earlyResult.path.push_back(start);
        earlyResult.pathLength = 0;
        earlyResult.totalCost = 0;
        earlyResult.nodesExplored = 1;
        earlyResult.found = true;
        return false;
    }

    return true;
}

// Walks backward through the parent table from end to start, then reverses.
std::vector<Point> reconstructPath(const std::vector<std::vector<Point>>& parent,
                                   const Point& start,
                                   const Point& end) {
    std::vector<Point> path;
    Point current = end;
    while (current != start) {
        path.push_back(current);
        current = parent[current.row][current.col];
    }
    path.push_back(start);
    std::reverse(path.begin(), path.end());
    return path;
}

// Computes the real weighted cost along a path (ignoring the starting cell itself).
int computePathCost(const Maze& maze, const std::vector<Point>& path) {
    int total = 0;
    for (std::size_t i = 1; i < path.size(); ++i) {
        total += maze.getCost(path[i].row, path[i].col);
    }
    return total;
}

// Returns elapsed time in microseconds between two steady_clock timestamps.
double elapsedMicroseconds(std::chrono::steady_clock::time_point startTime,
                           std::chrono::steady_clock::time_point endTime) {
    using Micro = std::chrono::duration<double, std::micro>;
    return std::chrono::duration_cast<Micro>(endTime - startTime).count();
}

} // namespace

// Breadth-First Search (BFS)
// Explores the maze layer by layer using our custom FIFO Queue<Point>.
// Guarantees the shortest path (fewest steps) on unweighted grids.
// Time Complexity:  O(V + E) = O(R * C)
// Space Complexity: O(V)     = O(R * C)
Result runBFS(const Maze& maze) {
    auto tStart = std::chrono::steady_clock::now();
    Result result;

    if (!validateEndpoints(maze, result)) {
        result.timeMicroseconds = elapsedMicroseconds(tStart, std::chrono::steady_clock::now());
        return result;
    }

    int rows = maze.rows();
    int cols = maze.cols();
    Point start = maze.getStart();
    Point end = maze.getEnd();

    std::vector<std::vector<bool>> visited(rows, std::vector<bool>(cols, false));
    std::vector<std::vector<Point>> parent(rows, std::vector<Point>(cols, {-1, -1}));

    Queue<Point> frontier;
    frontier.push(start);
    visited[start.row][start.col] = true;

    while (!frontier.empty()) {
        Point current = frontier.front();
        frontier.pop();
        result.visitedOrder.push_back(current);

        if (current == end) {
            result.found = true;
            break;
        }

        for (int dir = 0; dir < 4; ++dir) {
            int nr = current.row + DR[dir];
            int nc = current.col + DC[dir];

            if (maze.isWalkable(nr, nc) && !visited[nr][nc]) {
                visited[nr][nc] = true;
                parent[nr][nc] = current;
                frontier.push({nr, nc});
            }
        }
    }

    result.nodesExplored = static_cast<int>(result.visitedOrder.size());
    if (result.found) {
        result.path = reconstructPath(parent, start, end);
        result.pathLength = static_cast<int>(result.path.size()) - 1;
        // BFS treats every cell as cost 1 internally, while reporting actual terrain cost
        // so students can directly compare Total Cost with Dijkstra and A* on weighted mazes.
        result.totalCost = computePathCost(maze, result.path);
    }

    result.timeMicroseconds = elapsedMicroseconds(tStart, std::chrono::steady_clock::now());
    return result;
}

// Depth-First Search (DFS)
// Dives deep down one corridor before backtracking using our custom LIFO Stack<Point>.
// Does NOT guarantee the shortest path.
// Time Complexity:  O(V + E) = O(R * C)
// Space Complexity: O(V)     = O(R * C)
Result runDFS(const Maze& maze) {
    auto tStart = std::chrono::steady_clock::now();
    Result result;

    if (!validateEndpoints(maze, result)) {
        result.timeMicroseconds = elapsedMicroseconds(tStart, std::chrono::steady_clock::now());
        return result;
    }

    int rows = maze.rows();
    int cols = maze.cols();
    Point start = maze.getStart();
    Point end = maze.getEnd();

    std::vector<std::vector<bool>> visited(rows, std::vector<bool>(cols, false));
    std::vector<std::vector<Point>> parent(rows, std::vector<Point>(cols, {-1, -1}));

    Stack<Point> frontier;
    frontier.push(start);

    while (!frontier.empty()) {
        Point current = frontier.top();
        frontier.pop();

        // A cell may be pushed more than once before it is popped and visited.
        if (visited[current.row][current.col]) {
            continue;
        }
        visited[current.row][current.col] = true;
        result.visitedOrder.push_back(current);

        if (current == end) {
            result.found = true;
            break;
        }

        // Push in reverse direction order so neighbors are popped Up, Right, Down, Left.
        for (int dir = 3; dir >= 0; --dir) {
            int nr = current.row + DR[dir];
            int nc = current.col + DC[dir];

            if (maze.isWalkable(nr, nc) && !visited[nr][nc]) {
                parent[nr][nc] = current;
                frontier.push({nr, nc});
            }
        }
    }

    result.nodesExplored = static_cast<int>(result.visitedOrder.size());
    if (result.found) {
        result.path = reconstructPath(parent, start, end);
        result.pathLength = static_cast<int>(result.path.size()) - 1;
        // Report actual terrain cost along the discovered path for fair comparison.
        result.totalCost = computePathCost(maze, result.path);
    }

    result.timeMicroseconds = elapsedMicroseconds(tStart, std::chrono::steady_clock::now());
    return result;
}

// Dijkstra's Algorithm
// Always expands the unvisited node with the smallest accumulated cost g(n)
// using our custom binary MinHeap<HeapNode>. Guarantees minimum total cost.
// Time Complexity:  O((V + E) log V) = O((R * C) log(R * C))
// Space Complexity: O(V)             = O(R * C)
Result runDijkstra(const Maze& maze) {
    auto tStart = std::chrono::steady_clock::now();
    Result result;

    if (!validateEndpoints(maze, result)) {
        result.timeMicroseconds = elapsedMicroseconds(tStart, std::chrono::steady_clock::now());
        return result;
    }

    int rows = maze.rows();
    int cols = maze.cols();
    Point start = maze.getStart();
    Point end = maze.getEnd();

    const int INF = std::numeric_limits<int>::max() / 4;
    std::vector<std::vector<int>> dist(rows, std::vector<int>(cols, INF));
    std::vector<std::vector<bool>> visited(rows, std::vector<bool>(cols, false));
    std::vector<std::vector<Point>> parent(rows, std::vector<Point>(cols, {-1, -1}));

    MinHeap<HeapNode> frontier;
    dist[start.row][start.col] = 0;
    frontier.push({0, 0, start});

    while (!frontier.empty()) {
        HeapNode node = frontier.top();
        frontier.pop();
        Point current = node.pos;

        // Skip outdated heap entries whose distance was already finalized.
        if (visited[current.row][current.col]) {
            continue;
        }
        visited[current.row][current.col] = true;
        result.visitedOrder.push_back(current);

        if (current == end) {
            result.found = true;
            break;
        }

        for (int dir = 0; dir < 4; ++dir) {
            int nr = current.row + DR[dir];
            int nc = current.col + DC[dir];
            if (!maze.isWalkable(nr, nc) || visited[nr][nc]) {
                continue;
            }

            int newCost = dist[current.row][current.col] + maze.getCost(nr, nc);
            if (newCost < dist[nr][nc]) {
                dist[nr][nc] = newCost;
                parent[nr][nc] = current;
                frontier.push({newCost, newCost, {nr, nc}});
            }
        }
    }

    result.nodesExplored = static_cast<int>(result.visitedOrder.size());
    if (result.found) {
        result.path = reconstructPath(parent, start, end);
        result.pathLength = static_cast<int>(result.path.size()) - 1;
        result.totalCost = dist[end.row][end.col];
    }

    result.timeMicroseconds = elapsedMicroseconds(tStart, std::chrono::steady_clock::now());
    return result;
}

// A* Search Algorithm
// Uses f(n) = g(n) + h(n), where g(n) is cost from start and h(n) is the
// Manhattan distance to the goal. Uses our custom binary MinHeap<HeapNode>.
// Guarantees minimum total cost while exploring fewer nodes than Dijkstra.
// Time Complexity:  O((V + E) log V) worst case
// Space Complexity: O(V) = O(R * C)
Result runAStar(const Maze& maze) {
    auto tStart = std::chrono::steady_clock::now();
    Result result;

    if (!validateEndpoints(maze, result)) {
        result.timeMicroseconds = elapsedMicroseconds(tStart, std::chrono::steady_clock::now());
        return result;
    }

    int rows = maze.rows();
    int cols = maze.cols();
    Point start = maze.getStart();
    Point end = maze.getEnd();

    const int INF = std::numeric_limits<int>::max() / 4;
    std::vector<std::vector<int>> gScore(rows, std::vector<int>(cols, INF));
    std::vector<std::vector<bool>> closed(rows, std::vector<bool>(cols, false));
    std::vector<std::vector<Point>> parent(rows, std::vector<Point>(cols, {-1, -1}));

    MinHeap<HeapNode> openSet;
    gScore[start.row][start.col] = 0;
    openSet.push({manhattanDistance(start, end), 0, start});

    while (!openSet.empty()) {
        HeapNode node = openSet.top();
        openSet.pop();
        Point current = node.pos;

        if (closed[current.row][current.col]) {
            continue;
        }
        closed[current.row][current.col] = true;
        result.visitedOrder.push_back(current);

        if (current == end) {
            result.found = true;
            break;
        }

        for (int dir = 0; dir < 4; ++dir) {
            int nr = current.row + DR[dir];
            int nc = current.col + DC[dir];
            if (!maze.isWalkable(nr, nc) || closed[nr][nc]) {
                continue;
            }

            int tentativeG = gScore[current.row][current.col] + maze.getCost(nr, nc);
            if (tentativeG < gScore[nr][nc]) {
                gScore[nr][nc] = tentativeG;
                parent[nr][nc] = current;
                int fScore = tentativeG + manhattanDistance({nr, nc}, end);
                openSet.push({fScore, tentativeG, {nr, nc}});
            }
        }
    }

    result.nodesExplored = static_cast<int>(result.visitedOrder.size());
    if (result.found) {
        result.path = reconstructPath(parent, start, end);
        result.pathLength = static_cast<int>(result.path.size()) - 1;
        result.totalCost = gScore[end.row][end.col];
    }

    result.timeMicroseconds = elapsedMicroseconds(tStart, std::chrono::steady_clock::now());
    return result;
}

Result runAlgorithm(const Maze& maze, AlgorithmType type) {
    switch (type) {
        case AlgorithmType::BFS:
            return runBFS(maze);
        case AlgorithmType::DFS:
            return runDFS(maze);
        case AlgorithmType::Dijkstra:
            return runDijkstra(maze);
        case AlgorithmType::AStar:
            return runAStar(maze);
    }
    return Result{};
}

std::string algorithmName(AlgorithmType type) {
    switch (type) {
        case AlgorithmType::BFS:
            return "BFS";
        case AlgorithmType::DFS:
            return "DFS";
        case AlgorithmType::Dijkstra:
            return "Dijkstra";
        case AlgorithmType::AStar:
            return "A*";
    }
    return "Unknown";
}
