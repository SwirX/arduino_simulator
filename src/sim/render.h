#ifndef RENDER_H
#define RENDER_H

#include "../core/battery.h"
#include "../core/maze.h"
#include "../core/physics.h"
#include "../core/sensors.h"
#include "raylib.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  bool show_sensor_rays;
  bool show_minimap;
  bool show_debug_info;
  bool show_3d_view;
  bool show_wall_hits;
  bool show_full_map;
} RenderOptions;

void render_init(int width, int height, const char *title);

void render_cleanup(void);

void render_3d_view(RobotState *robot, Maze *maze, RenderOptions *opts);

void render_2d_view(RobotState *robot, Maze *maze, RenderOptions *opts);

void render_robot_viz(RobotState *robot, float screen_x, float screen_y,
                      float scale, bool show_rays);

void render_minimap(RobotState *robot, Maze *maze, int x, int y, int size);

void render_hud(BatteryState *battery, float sim_time, RobotState *robot,
                RenderOptions *opts);

void render_sensor_rays(SensorVisualization *left_viz,
                        SensorVisualization *right_viz, float scale);

void render_ui_controls(RenderOptions *opts);

void render_process_input(RenderOptions *opts, bool *reset_requested,
                          bool *pause_requested);

Vector2 world_to_screen(float x_cm, float y_cm, float scale, float offset_x,
                        float offset_y);

float get_fit_scale(Maze *maze, int view_width, int view_height);

#ifdef __cplusplus
}
#endif

#endif
