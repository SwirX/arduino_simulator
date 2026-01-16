#ifndef RENDER_H
#define RENDER_H

#include "battery.h"
#include "maze.h"
#include "physics.h"
#include "raylib.h"
#include "sensors.h"
#include <stdbool.h>

// =============================================================================
// RENDER OPTIONS
// =============================================================================
typedef struct {
  bool show_sensor_rays;
  bool show_minimap;
  bool show_debug_info;
  bool show_3d_view;   // false = top-down 2D view
  bool show_wall_hits; // Highlight where sensors hit walls
  bool show_full_map;  // If false, only show walls detected by sensors
} RenderOptions;

// =============================================================================
// API
// =============================================================================

// Initialize rendering (create window, load resources)
void render_init(int width, int height, const char *title);

// Cleanup rendering resources
void render_cleanup(void);

// Render the 3D view of the maze and robot
void render_3d_view(RobotState *robot, Maze *maze, RenderOptions *opts);

// Render top-down 2D view
void render_2d_view(RobotState *robot, Maze *maze, RenderOptions *opts);

// NEW: Renders robot at specific screen coordinates (for editor/HUD)
void render_robot_viz(RobotState *robot, float screen_x, float screen_y,
                      float scale, bool show_rays);

// Render 2D minimap in corner
void render_minimap(RobotState *robot, Maze *maze, int x, int y, int size);

// Render HUD (battery, time, debug info)
void render_hud(BatteryState *battery, float sim_time, RobotState *robot,
                RenderOptions *opts);

// Render sensor ray visualization
void render_sensor_rays(SensorVisualization *left_viz,
                        SensorVisualization *right_viz, float scale);

// Render UI controls
void render_ui_controls(RenderOptions *opts);

// Process input for toggling options
void render_process_input(RenderOptions *opts, bool *reset_requested,
                          bool *pause_requested);

// Helper: Convert world coordinates to screen coordinates
Vector2 world_to_screen(float x_cm, float y_cm, float scale, float offset_x,
                        float offset_y);

// Helper: Get appropriate scale to fit maze in view
float get_fit_scale(Maze *maze, int view_width, int view_height);

#endif // RENDER_H
