#ifndef MAZE_H
#define MAZE_H

#include <stdbool.h>

// =============================================================================
// MAZE MODES
// =============================================================================
typedef enum {
  MAZE_MODE_RANDOM,       // Generate random solvable maze
  MAZE_MODE_CUSTOM,       // Load from custom_walls in config
  MAZE_MODE_CORNER_START, // Robot starts in corner, exits at opposite
  MAZE_MODE_SIDE_ENTRY    // Enter from side, exit from other side
} MazeMode;

// =============================================================================
// WALL SEGMENT
// =============================================================================
typedef struct {
  float x1, y1;
  float x2, y2;
} WallSegment;

// =============================================================================
// MAZE STATE
// =============================================================================
typedef struct Maze {
  int width;  // Cells wide
  int height; // Cells tall
  float cell_size_cm;
  float wall_thickness_cm;

  // Cell grid (for generation algorithm)
  // Each cell has 4 walls: N, E, S, W
  // Bit 0 = North, Bit 1 = East, Bit 2 = South, Bit 3 = West
  unsigned char *cells;

  // Wall segments (for raycasting and rendering)
  WallSegment *walls;
  int wall_count;
  int wall_capacity;

  // Start and exit positions (in cm)
  float start_x, start_y;
  float start_angle;
  float exit_x, exit_y;
  float exit_width;

  MazeMode mode;
} Maze;

// =============================================================================
// API
// =============================================================================

// Initialize maze with dimensions
void maze_init(Maze *maze, int width, int height, float cell_size_cm);

// Free maze resources
void maze_free(Maze *maze);

// Generate random maze using recursive backtracker
void maze_generate_random(Maze *maze, unsigned int seed);

// Load maze from JSON config
void maze_load_custom(Maze *maze, const char *json_path);

// Build wall segments from cell grid
void maze_build_walls(Maze *maze);

// Check if a circle collides with any wall
bool maze_check_collision(Maze *maze, float x, float y, float radius);

// Cast a ray and find distance to nearest wall
// Returns distance, sets hit_x/hit_y to intersection point
// Sets normal_x/normal_y to wall normal at hit point
float maze_raycast(Maze *maze, float origin_x, float origin_y, float angle,
                   float max_distance, float *hit_x, float *hit_y,
                   float *normal_x, float *normal_y);

// Check if position is at the exit
bool maze_at_exit(Maze *maze, float x, float y, float radius);

// Get cell at position
int maze_get_cell(Maze *maze, int cell_x, int cell_y);

// Set cell walls
void maze_set_cell(Maze *maze, int cell_x, int cell_y, unsigned char walls);

#endif // MAZE_H
