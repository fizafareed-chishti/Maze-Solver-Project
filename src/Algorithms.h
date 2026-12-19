#ifndef ALGORITHMS_H
#define ALGORITHMS_H

#include "Maze.h"

#include <string>
#include <vector>

// Identifies which pathfinding algorithm to execute.
enum class AlgorithmType {
    BFS,
    DFS,
    Dijkstra,
    AStar
};

// Stores the full trace, reconstructed path, and metrics of one search run.
struct Result {
    std::vector<Point> visitedOrder;
    std::vector<Point> path;
    int pathLength = 0;
    int totalCost = 0;
    int nodesExplored = 0;
    double timeMicroseconds = 0.0;
    bool found = false;
};

// Breadth-First Search using custom Queue<Point>. Treats every cell as cost 1.
// Time: O(R * C), Space: O(R * C).
Result runBFS(const Maze& maze);

// Depth-First Search using custom Stack<Point>. Treats every cell as cost 1.
// Time: O(R * C), Space: O(R * C).
Result runDFS(const Maze& maze);

// Dijkstra's Algorithm using custom MinHeap<T>. Uses weighted cell costs.
// Time: O((R * C) log(R * C)), Space: O(R * C).
Result runDijkstra(const Maze& maze);

// A* Search using custom MinHeap<T> and Manhattan distance heuristic.
// Time: O((R * C) log(R * C)) worst case, Space: O(R * C).
Result runAStar(const Maze& maze);

// Dispatches to the selected algorithm helper.
Result runAlgorithm(const Maze& maze, AlgorithmType type);

// Returns a short human-readable display name for an algorithm.
std::string algorithmName(AlgorithmType type);

#endif // ALGORITHMS_H
