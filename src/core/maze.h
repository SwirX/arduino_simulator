#ifndef MAZE_H
#define MAZE_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  MAZE_MODE_RANDOM,
  MAZE_MODE_CUSTOM,
  MAZE_MODE_CORNER_START,
  MAZE_MODE_SIDE_ENTRY
} MazeMode;

typedef struct {
  float x1, y1;
  float x2, y2;
} WallSegment;

typedef struct Maze {
  int width;
  int height;
  float cell_size_cm;
  float wall_thickness_cm;

  unsigned char *cells;

  WallSegment *walls;
  int wall_count;
  int wall_capacity;

  float start_x, start_y;
  float start_angle;
  float exit_x, exit_y;
  float exit_width;

  MazeMode mode;
} Maze;

void maze_init(Maze *maze, int width, int height, float cell_size_cm);

void maze_free(Maze *maze);

void maze_generate_random(Maze *maze, unsigned int seed);

void maze_load_custom(Maze *maze, const char *json_path);

void maze_build_walls(Maze *maze);

bool maze_check_collision(Maze *maze, float x, float y, float radius);

float maze_raycast(Maze *maze, float origin_x, float origin_y, float angle,
                   float max_distance, float *hit_x, float *hit_y,
                   float *normal_x, float *normal_y);

bool maze_at_exit(Maze *maze, float x, float y, float radius);

int maze_get_cell(Maze *maze, int cell_x, int cell_y);

void maze_set_cell(Maze *maze, int cell_x, int cell_y, unsigned char walls);

#ifdef __cplusplus
}
#endif

#endif
