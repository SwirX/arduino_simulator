#include "maze.h"
#include "../utils/json_utils.h"
#include "config.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Wall direction bits
#define WALL_NORTH 0x01
#define WALL_EAST 0x02
#define WALL_SOUTH 0x04
#define WALL_WEST 0x08
#define WALL_ALL 0x0F

// =============================================================================
// HELPER FUNCTIONS
// =============================================================================
static void add_wall(Maze *maze, float x1, float y1, float x2, float y2) {
  if (maze->wall_count >= maze->wall_capacity) {
    maze->wall_capacity *= 2;
    maze->walls =
        realloc(maze->walls, maze->wall_capacity * sizeof(WallSegment));
  }

  WallSegment *wall = &maze->walls[maze->wall_count++];
  wall->x1 = x1;
  wall->y1 = y1;
  wall->x2 = x2;
  wall->y2 = y2;
}

// =============================================================================
// MAZE GENERATION (Recursive Backtracker)
// =============================================================================
typedef struct {
  int x, y;
} CellPos;

static void shuffle_directions(int *dirs, int count) {
  for (int i = count - 1; i > 0; i--) {
    int j = rand() % (i + 1);
    int tmp = dirs[i];
    dirs[i] = dirs[j];
    dirs[j] = tmp;
  }
}

static void carve_maze(Maze *maze, int x, int y, bool *visited) {
  visited[y * maze->width + x] = true;

  // Directions: 0=N, 1=E, 2=S, 3=W
  int dirs[4] = {0, 1, 2, 3};
  shuffle_directions(dirs, 4);

  int dx[4] = {0, 1, 0, -1};
  int dy[4] = {-1, 0, 1, 0};
  int opposite[4] = {2, 3, 0, 1}; // Opposite walls
  int wall_bits[4] = {WALL_NORTH, WALL_EAST, WALL_SOUTH, WALL_WEST};

  for (int i = 0; i < 4; i++) {
    int dir = dirs[i];
    int nx = x + dx[dir];
    int ny = y + dy[dir];

    if (nx >= 0 && nx < maze->width && ny >= 0 && ny < maze->height) {
      if (!visited[ny * maze->width + nx]) {
        // Remove wall between current cell and neighbor
        maze->cells[y * maze->width + x] &= ~wall_bits[dir];
        maze->cells[ny * maze->width + nx] &= ~wall_bits[opposite[dir]];

        carve_maze(maze, nx, ny, visited);
      }
    }
  }
}

// =============================================================================
// API IMPLEMENTATION
// =============================================================================
void maze_init(Maze *maze, int width, int height, float cell_size_cm) {
  maze->width = width;
  maze->height = height;
  maze->cell_size_cm = cell_size_cm;
  maze->wall_thickness_cm = 1.2f;

  // Allocate cell grid
  maze->cells = malloc(width * height * sizeof(unsigned char));
  memset(maze->cells, WALL_ALL, width * height); // All walls initially

  // Allocate wall segments
  maze->wall_capacity = 256;
  maze->walls = malloc(maze->wall_capacity * sizeof(WallSegment));
  maze->wall_count = 0;

  // Default start/exit
  maze->start_x = cell_size_cm / 2.0f;
  maze->start_y = cell_size_cm / 2.0f;
  maze->start_angle = 0.0f;
  maze->exit_x = (width - 0.5f) * cell_size_cm;
  maze->exit_y = (height - 0.5f) * cell_size_cm;
  maze->exit_width = cell_size_cm;

  maze->mode = MAZE_MODE_RANDOM;
}

void maze_free(Maze *maze) {
  if (maze->cells) {
    free(maze->cells);
    maze->cells = NULL;
  }
  if (maze->walls) {
    free(maze->walls);
    maze->walls = NULL;
  }
}

void maze_generate_random(Maze *maze, unsigned int seed) {
  // Seed random generator
  if (seed == 0) {
    seed = (unsigned int)time(NULL);
  }
  srand(seed);

  // Reset all cells to have all walls
  memset(maze->cells, WALL_ALL, maze->width * maze->height);

  // Visited array for carving
  bool *visited = calloc(maze->width * maze->height, sizeof(bool));

  // Start carving from (0, 0)
  carve_maze(maze, 0, 0, visited);

  free(visited);

  // Build wall segments
  maze_build_walls(maze);
}

void maze_load_custom(Maze *maze, const char *json_path) {
  char *text = read_file(json_path);
  if (!text) {
    printf("Maze config not found: %s, generating random\n", json_path);
    maze_generate_random(maze, 0);
    return;
  }

  JsonNode *root = json_parse(text);
  free(text);

  if (!root || root->type != JSON_OBJECT) {
    printf("Invalid maze config format, generating random\n");
    json_delete(root);
    maze_generate_random(maze, 0);
    return;
  }

  // Parse dimensions
  int width = (int)json_get_number(json_get_member(root, "width"), maze->width);
  int height =
      (int)json_get_number(json_get_member(root, "height"), maze->height);
  float cell_size = (float)json_get_number(
      json_get_member(root, "cell_size_cm"), maze->cell_size_cm);

  // Re-initialize maze with new dimensions
  if (maze->cells)
    free(maze->cells);
  if (maze->walls)
    free(maze->walls);

  maze->width = width;
  maze->height = height;
  maze->cell_size_cm = cell_size;
  maze->wall_thickness_cm = 1.2f;
  maze->cells = malloc(width * height * sizeof(unsigned char));
  memset(maze->cells, WALL_ALL, width * height);
  maze->wall_capacity = 256;
  maze->walls = malloc(maze->wall_capacity * sizeof(WallSegment));
  maze->wall_count = 0;

  // Parse start position
  JsonNode *start_pos = json_get_member(root, "start_pos");
  if (start_pos) {
    int start_cell_x = (int)json_get_number(json_get_member(start_pos, "x"), 0);
    int start_cell_y = (int)json_get_number(json_get_member(start_pos, "y"), 0);
    maze->start_x = (start_cell_x + 0.5f) * cell_size;
    maze->start_y = (start_cell_y + 0.5f) * cell_size;
  } else {
    maze->start_x = cell_size / 2.0f;
    maze->start_y = cell_size / 2.0f;
  }
  maze->start_angle = 0.0f;
  maze->exit_x = (width - 0.5f) * cell_size;
  maze->exit_y = (height - 0.5f) * cell_size;
  maze->exit_width = cell_size;

  // Parse cells array (hex strings)
  JsonNode *cells_arr = json_get_member(root, "cells");
  if (cells_arr && cells_arr->type == JSON_ARRAY) {
    for (int y = 0; y < cells_arr->array.count && y < height; y++) {
      JsonNode *row = cells_arr->array.items[y];
      if (row && row->type == JSON_STRING && row->string) {
        const char *hex_str = row->string;
        int len = strlen(hex_str);
        for (int x = 0; x < len && x < width; x++) {
          char c = hex_str[x];
          int val;
          if (c >= '0' && c <= '9') {
            val = c - '0';
          } else if (c >= 'A' && c <= 'F') {
            val = 10 + (c - 'A');
          } else if (c >= 'a' && c <= 'f') {
            val = 10 + (c - 'a');
          } else {
            val = WALL_ALL; // Invalid char = all walls
          }
          maze->cells[y * width + x] = (unsigned char)val;
        }
      }
    }
  }

  json_delete(root);
  maze->mode = MAZE_MODE_CUSTOM;

  // Build wall segments
  maze_build_walls(maze);

  printf("Loaded maze from %s: %dx%d cells, %.1f cm/cell\n", json_path, width,
         height, cell_size);
}

void maze_build_walls(Maze *maze) {
  maze->wall_count = 0;
  float cs = maze->cell_size_cm;

  // Add outer boundary
  float maze_width = maze->width * cs;
  float maze_height = maze->height * cs;

  add_wall(maze, 0, 0, maze_width, 0);                     // Bottom
  add_wall(maze, maze_width, 0, maze_width, maze_height);  // Right
  add_wall(maze, maze_width, maze_height, 0, maze_height); // Top
  add_wall(maze, 0, maze_height, 0, 0);                    // Left

  // Add internal walls from cell grid
  for (int y = 0; y < maze->height; y++) {
    for (int x = 0; x < maze->width; x++) {
      unsigned char cell = maze->cells[y * maze->width + x];
      float cx = x * cs;
      float cy = y * cs;

      // Only add East and South walls to avoid duplicates
      if (cell & WALL_EAST) {
        add_wall(maze, cx + cs, cy, cx + cs, cy + cs);
      }
      if (cell & WALL_SOUTH) {
        add_wall(maze, cx, cy + cs, cx + cs, cy + cs);
      }
    }
  }

  // Remove exit wall (create opening)
  // For corner_start mode, remove the wall at the exit corner
  // This is simplified - in practice you'd remove specific segments
}

bool maze_check_collision(Maze *maze, float x, float y, float radius) {
  // Check against all wall segments
  for (int i = 0; i < maze->wall_count; i++) {
    WallSegment *wall = &maze->walls[i];

    // Point-to-segment distance
    float dx = wall->x2 - wall->x1;
    float dy = wall->y2 - wall->y1;
    float len_sq = dx * dx + dy * dy;

    float t = 0.0f;
    if (len_sq > 0.0001f) {
      t = ((x - wall->x1) * dx + (y - wall->y1) * dy) / len_sq;
      if (t < 0.0f)
        t = 0.0f;
      if (t > 1.0f)
        t = 1.0f;
    }

    float closest_x = wall->x1 + t * dx;
    float closest_y = wall->y1 + t * dy;

    float dist_x = x - closest_x;
    float dist_y = y - closest_y;
    float dist_sq = dist_x * dist_x + dist_y * dist_y;

    float min_dist = radius + maze->wall_thickness_cm / 2.0f;
    if (dist_sq < min_dist * min_dist) {
      return true;
    }
  }

  return false;
}

float maze_raycast(Maze *maze, float origin_x, float origin_y, float angle,
                   float max_distance, float *hit_x, float *hit_y,
                   float *normal_x, float *normal_y) {
  float ray_dx = cosf(angle);
  float ray_dy = sinf(angle);

  float min_dist = max_distance;
  *normal_x = 0.0f;
  *normal_y = 0.0f;

  for (int i = 0; i < maze->wall_count; i++) {
    WallSegment *wall = &maze->walls[i];

    // Ray-segment intersection
    float wall_dx = wall->x2 - wall->x1;
    float wall_dy = wall->y2 - wall->y1;

    float denom = ray_dx * wall_dy - ray_dy * wall_dx;
    if (fabsf(denom) < 0.0001f)
      continue; // Parallel

    float t =
        ((wall->x1 - origin_x) * wall_dy - (wall->y1 - origin_y) * wall_dx) /
        denom;
    float u =
        -((origin_x - wall->x1) * ray_dy - (origin_y - wall->y1) * ray_dx) /
        denom;

    if (t > 0 && t < min_dist && u >= 0 && u <= 1) {
      min_dist = t;
      *hit_x = origin_x + t * ray_dx;
      *hit_y = origin_y + t * ray_dy;

      // Calculate wall normal (perpendicular to wall)
      float wall_len = sqrtf(wall_dx * wall_dx + wall_dy * wall_dy);
      if (wall_len > 0.0001f) {
        *normal_x = -wall_dy / wall_len;
        *normal_y = wall_dx / wall_len;

        // Make sure normal points towards ray origin
        if (ray_dx * (*normal_x) + ray_dy * (*normal_y) > 0) {
          *normal_x = -*normal_x;
          *normal_y = -*normal_y;
        }
      }
    }
  }

  if (min_dist >= max_distance) {
    *hit_x = origin_x + max_distance * ray_dx;
    *hit_y = origin_y + max_distance * ray_dy;
  }

  return min_dist;
}

bool maze_at_exit(Maze *maze, float x, float y, float radius) {
  float dx = x - maze->exit_x;
  float dy = y - maze->exit_y;
  float dist = sqrtf(dx * dx + dy * dy);
  return dist < (maze->exit_width / 2.0f + radius);
}

int maze_get_cell(Maze *maze, int cell_x, int cell_y) {
  if (cell_x < 0 || cell_x >= maze->width || cell_y < 0 ||
      cell_y >= maze->height) {
    return WALL_ALL;
  }
  return maze->cells[cell_y * maze->width + cell_x];
}

void maze_set_cell(Maze *maze, int cell_x, int cell_y, unsigned char walls) {
  if (cell_x < 0 || cell_x >= maze->width || cell_y < 0 ||
      cell_y >= maze->height) {
    return;
  }
  maze->cells[cell_y * maze->width + cell_x] = walls;
}