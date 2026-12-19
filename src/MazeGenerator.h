#ifndef MAZE_GENERATOR_H
#define MAZE_GENERATOR_H

#include "Maze.h"

// Generates random walls across the grid according to wallDensity (0.0 to 0.7).
// Keeps Start and End cells open so the user can test immediately.
void generateRandomMaze(Maze& maze, double wallDensity);

// Generates a "perfect" maze (one unique path between carved cells) using the
// iterative Recursive Backtracker algorithm with our own custom Stack<Point>.
void generatePerfectMaze(Maze& maze);

// Clears all walls and weighted terrain back to Open cells.
void clearMaze(Maze& maze);

#endif // MAZE_GENERATOR_H
