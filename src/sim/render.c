#include "render.h"
#include "config.h"
#include <math.h>
#include <stdio.h>

// =============================================================================
// INTERNAL STATE
// =============================================================================
static Camera3D camera_3d;
static float view_offset_x = 0;
static float view_offset_y = 0;
static float view_scale = 1.0f;

// Colors
static const Color COLOR_BACKGROUND = {20, 24, 30, 255};
static const Color COLOR_FLOOR_TILE = {40, 44, 52, 255};
static const Color COLOR_WALL = {200, 200, 220, 255};
// static const Color COLOR_ROBOT_BODY = {50, 100, 200, 255}; // Removed,
// dynamic
static const Color COLOR_WHEEL_LEFT = {230, 80, 80, 255};
static const Color COLOR_WHEEL_RIGHT = {80, 230, 80, 255};
static const Color COLOR_CASTER = {120, 120, 130, 255};
static const Color COLOR_SENSOR = {255, 180, 0, 255};
static const Color COLOR_SENSOR_RAY = {255, 220, 0, 60};
static const Color COLOR_WALL_HIT = {255, 50, 50, 200};
static const Color COLOR_EXIT = {0, 255, 100, 100};
static const Color COLOR_START = {100, 100, 255, 100};

// =============================================================================
// INITIALIZATION
// =============================================================================
void render_init(int width, int height, const char *title) {
  InitWindow(width, height, title);
  SetTargetFPS(60);

  // Setup 3D camera
  camera_3d.position = (Vector3){0.0f, 100.0f, 100.0f};
  camera_3d.target = (Vector3){0.0f, 0.0f, 0.0f};
  camera_3d.up = (Vector3){0.0f, 1.0f, 0.0f};
  camera_3d.fovy = 45.0f;
  camera_3d.projection = CAMERA_PERSPECTIVE;
}

void render_cleanup(void) { CloseWindow(); }

// =============================================================================
// COORDINATE CONVERSION
// =============================================================================
Vector2 world_to_screen(float x_cm, float y_cm, float scale, float offset_x,
                        float offset_y) {
  Vector2 result;
  result.x = offset_x + x_cm * scale;
  result.y = offset_y + y_cm * scale; // Y flipped for screen coords
  return result;
}

float get_fit_scale(Maze *maze, int view_width, int view_height) {
  float maze_width_cm = maze->width * maze->cell_size_cm;
  float maze_height_cm = maze->height * maze->cell_size_cm;

  float scale_x = (float)(view_width - 40) / maze_width_cm;
  float scale_y = (float)(view_height - 40) / maze_height_cm;

  return fminf(scale_x, scale_y);
}

// =============================================================================
// 2D RENDERING
// =============================================================================
void render_2d_view(RobotState *robot, Maze *maze, RenderOptions *opts) {
  int width = GetScreenWidth();
  int height = GetScreenHeight();

  // Calculate scale and offset to center maze
  view_scale = get_fit_scale(
      maze, width - (opts->show_minimap ? MINIMAP_SIZE + 20 : 0), height - 80);
  float maze_width_px = maze->width * maze->cell_size_cm * view_scale;
  float maze_height_px = maze->height * maze->cell_size_cm * view_scale;
  view_offset_x = (width - maze_width_px) / 2.0f;
  if (opts->show_minimap)
    view_offset_x -= (MINIMAP_SIZE + 20) / 2.0f;
  view_offset_y = 40 + (height - 80 - maze_height_px) / 2.0f;

  // Draw floor
  DrawRectangle((int)view_offset_x, (int)view_offset_y, (int)maze_width_px,
                (int)maze_height_px, COLOR_FLOOR_TILE);

  // Draw grid lines
  for (int x = 0; x <= maze->width; x++) {
    Vector2 start = world_to_screen(x * maze->cell_size_cm, 0, view_scale,
                                    view_offset_x, view_offset_y);
    Vector2 end = world_to_screen(x * maze->cell_size_cm,
                                  maze->height * maze->cell_size_cm, view_scale,
                                  view_offset_x, view_offset_y);
    DrawLineV(start, end, (Color){80, 80, 90, 100});
  }
  for (int y = 0; y <= maze->height; y++) {
    Vector2 start = world_to_screen(0, y * maze->cell_size_cm, view_scale,
                                    view_offset_x, view_offset_y);
    Vector2 end = world_to_screen(maze->width * maze->cell_size_cm,
                                  y * maze->cell_size_cm, view_scale,
                                  view_offset_x, view_offset_y);
    DrawLineV(start, end, (Color){80, 80, 90, 100});
  }

  // Draw exit zone
  Vector2 exit_pos = world_to_screen(maze->exit_x, maze->exit_y, view_scale,
                                     view_offset_x, view_offset_y);
  DrawCircleV(exit_pos, maze->exit_width * view_scale / 2.0f, COLOR_EXIT);

  // Draw start zone
  Vector2 start_pos = world_to_screen(maze->start_x, maze->start_y, view_scale,
                                      view_offset_x, view_offset_y);
  DrawCircleV(start_pos, maze->cell_size_cm * view_scale / 3.0f, COLOR_START);

  // Draw walls
  if (opts->show_full_map) {
    for (int i = 0; i < maze->wall_count; i++) {
      WallSegment *wall = &maze->walls[i];
      Vector2 start = world_to_screen(wall->x1, wall->y1, view_scale,
                                      view_offset_x, view_offset_y);
      Vector2 end = world_to_screen(wall->x2, wall->y2, view_scale,
                                    view_offset_x, view_offset_y);
      DrawLineEx(start, end, 3.0f, COLOR_WALL);
    }
  }

  // Draw robot
  Vector2 robot_pos = world_to_screen(robot->x, robot->y, view_scale,
                                      view_offset_x, view_offset_y);
  render_robot_viz(robot, robot_pos.x, robot_pos.y, view_scale,
                   opts->show_sensor_rays);
}

// =============================================================================
// ROBOT VISUALIZATION (Shared by Sim and Editor)
// =============================================================================
void render_robot_viz(RobotState *robot, float screen_x, float screen_y,
                      float scale, bool show_rays) {
  float robot_width_px = robot->body_width_cm * scale;
  float robot_length_px = robot->body_length_cm * scale;
  (void)show_rays; // Unused, maybe for future

  // Robot body (rotated rectangle)
  float cos_a = cosf(robot->angle);
  float sin_a = sinf(robot->angle);

  // Body corners (before rotation)
  float hw = robot_width_px / 2.0f;
  float hl = robot_length_px / 2.0f;
  // Robot rotated 90 deg: L on X, W on Y
  Vector2 corners[4] = {{-hl, -hw}, {hl, -hw}, {hl, hw}, {-hl, hw}};

  Vector2 pos = {screen_x, screen_y};

  // Rotate and translate corners
  Vector2 rotated[4];
  for (int i = 0; i < 4; i++) {
    rotated[i].x = pos.x + corners[i].x * cos_a - corners[i].y * sin_a;
    rotated[i].y = pos.y + corners[i].x * sin_a + corners[i].y * cos_a;
  }

  // Draw Plywood Base (Brown)
  Color plywood_color = (Color){160, 100, 50, 255};
  DrawTriangle(rotated[0], rotated[1], rotated[2], plywood_color);
  DrawTriangle(rotated[0], rotated[2], rotated[3], plywood_color);

  // Draw body as quad
  Color body_color =
      (Color){robot->color_r, robot->color_g, robot->color_b, 255};
  // Draw slightly smaller body on top to show plywood edge?
  // User just said "visualize the base... like a plywood plank".
  // Assuming the 'body' IS the plywood + electronics.
  // Or maybe "base" is underneath.
  // I will draw it. If it overlaps exactly, only the last one is visible.
  // Maybe user implies the "color" is the electronics/acrylic on top?
  // I'll draw plywood first.
  // Actually, let's make plywood slightly larger? Or body slightly smaller?
  // User: "add a little rectangle to visualize the base".
  // I'll draw the plywood using the full body dimensions, and assuming the
  // config color acts as a module on top. If I draw same size, Z-fighting or
  // complete occlusion. I'll draw the body color as a smaller inner rectangle
  // to reveal the plywood edge. Scale down the body corners for the "body
  // color" part.

  // Plywood (Full Size)
  DrawTriangle(rotated[0], rotated[1], rotated[2], plywood_color);
  DrawTriangle(rotated[0], rotated[2], rotated[3], plywood_color);

  // Electronics/Body (Slightly inset, e.g. 90% size)
  float inset_scale = 0.9f;
  Vector2 inner_rotated[4];
  for (int i = 0; i < 4; i++) {
    Vector2 corner_inset = {corners[i].x * inset_scale,
                            corners[i].y * inset_scale};
    inner_rotated[i].x =
        pos.x + corner_inset.x * cos_a - corner_inset.y * sin_a;
    inner_rotated[i].y =
        pos.y + corner_inset.x * sin_a + corner_inset.y * cos_a;
  }
  DrawTriangle(inner_rotated[0], inner_rotated[1], inner_rotated[2],
               body_color);
  DrawTriangle(inner_rotated[0], inner_rotated[2], inner_rotated[3],
               body_color);

  // Draw PCB Board (Green)
  float board_w_px = robot_width_px * 0.85f;
  float board_l_px = robot_length_px * 0.85f;
  float bhw = board_w_px / 2.0f;
  float bhl = board_l_px / 2.0f;
  Vector2 board_corners[4] = {
      {-bhw, -bhl}, {bhw, -bhl}, {bhw, bhl}, {-bhw, bhl}};

  Vector2 b_rotated[4];
  for (int i = 0; i < 4; i++) {
    b_rotated[i].x =
        pos.x + board_corners[i].x * cos_a - board_corners[i].y * sin_a;
    b_rotated[i].y =
        pos.y + board_corners[i].x * sin_a + board_corners[i].y * cos_a;
  }

  Color pcb_color = (Color){20, 120, 40, 255}; // Dark Green
  DrawTriangle(b_rotated[0], b_rotated[1], b_rotated[2], pcb_color);
  DrawTriangle(b_rotated[0], b_rotated[2], b_rotated[3], pcb_color);

  // Draw Microcontroller (Black chip)
  float mcu_w = board_w_px * 0.3f;
  float mcu_l = board_l_px * 0.5f;
  float mhw = mcu_w / 2.0f;
  float mhl = mcu_l / 2.0f;
  Vector2 mcu_corners[4] = {{-mhw, -mhl}, {mhw, -mhl}, {mhw, mhl}, {-mhw, mhl}};

  Vector2 m_rotated[4];
  for (int i = 0; i < 4; i++) {
    m_rotated[i].x =
        pos.x + mcu_corners[i].x * cos_a - mcu_corners[i].y * sin_a;
    m_rotated[i].y =
        pos.y + mcu_corners[i].x * sin_a + mcu_corners[i].y * cos_a;
  }

  DrawTriangle(m_rotated[0], m_rotated[1], m_rotated[2], BLACK);
  DrawTriangle(m_rotated[0], m_rotated[2], m_rotated[3], BLACK);

  // Draw wheels
  float wheel_radius_px = robot->left_motor.wheel_radius_cm * scale * 0.5f;

  // Left wheel
  float lw_offset_x = robot->left_motor.x_offset_cm * scale;
  float lw_offset_y = robot->left_motor.y_offset_cm * scale; // REMOVED NEGATION
  float lw_wx = pos.x + lw_offset_x * cos_a - lw_offset_y * sin_a;
  float lw_wy = pos.y + lw_offset_x * sin_a + lw_offset_y * cos_a;
  DrawCircle((int)lw_wx, (int)lw_wy, wheel_radius_px, COLOR_WHEEL_LEFT);
  DrawCircleLines((int)lw_wx, (int)lw_wy, wheel_radius_px,
                  WHITE); // Debug outline

  // Right wheel
  float rw_offset_x = robot->right_motor.x_offset_cm * scale;
  float rw_offset_y =
      robot->right_motor.y_offset_cm * scale; // REMOVED NEGATION
  float rw_wx = pos.x + rw_offset_x * cos_a - rw_offset_y * sin_a;
  float rw_wy = pos.y + rw_offset_x * sin_a + rw_offset_y * cos_a;
  DrawCircle((int)rw_wx, (int)rw_wy, wheel_radius_px, COLOR_WHEEL_RIGHT);
  DrawCircleLines((int)rw_wx, (int)rw_wy, wheel_radius_px,
                  WHITE); // Debug outline

  // Caster
  float cw_offset_x = robot->caster_x_offset_cm * scale;
  float cw_offset_y = robot->caster_y_offset_cm * scale; // REMOVED NEGATION
  float cw_wx = pos.x + cw_offset_x * cos_a - cw_offset_y * sin_a;
  float cw_wy = pos.y + cw_offset_x * sin_a + cw_offset_y * cos_a;
  DrawCircle((int)cw_wx, (int)cw_wy, wheel_radius_px * 0.6f, COLOR_CASTER);

  // Draw sensors
  float sensor_size = 2.0f; // Fixed pixel size, not scaled

  // Front Sensor
  float fs_offset_x = robot->front_sensor.x_offset_cm * scale;
  float fs_offset_y =
      robot->front_sensor.y_offset_cm * scale; // REMOVED NEGATION
  float fs_wx = pos.x + fs_offset_x * cos_a - fs_offset_y * sin_a;
  float fs_wy = pos.y + fs_offset_x * sin_a + fs_offset_y * cos_a;
  Vector2 front_sensor_pos = {fs_wx, fs_wy};
  DrawCircleV(front_sensor_pos, sensor_size, COLOR_SENSOR);

  // Right Sensor
  float rs_offset_x = robot->right_sensor.x_offset_cm * scale;
  float rs_offset_y =
      robot->right_sensor.y_offset_cm * scale; // REMOVED NEGATION
  float rs_wx = pos.x + rs_offset_x * cos_a - rs_offset_y * sin_a;
  float rs_wy = pos.y + rs_offset_x * sin_a + rs_offset_y * cos_a;
  Vector2 right_sensor_pos = {rs_wx, rs_wy};
  DrawCircleV(right_sensor_pos, sensor_size, COLOR_SENSOR);

  // Direction indicator
  float dir_len_px = robot->body_length_cm * 0.7f * scale;
  Vector2 dir_end = {pos.x + cosf(robot->angle) * dir_len_px,
                     pos.y + sinf(robot->angle) * dir_len_px};
  DrawLineEx(pos, dir_end, 2.0f, WHITE);
}

// =============================================================================
// SENSOR RAY VISUALIZATION
// =============================================================================
void render_sensor_rays(SensorVisualization *left_viz,
                        SensorVisualization *right_viz, float scale) {
  // Draw left sensor rays and wall segments at hit points
  if (left_viz) {
    for (int i = 0; i < left_viz->ray_count; i++) {
      SensorRay *ray = &left_viz->rays[i];
      Vector2 start = world_to_screen(ray->start_x, ray->start_y, scale,
                                      view_offset_x, view_offset_y);
      Vector2 end = world_to_screen(ray->end_x, ray->end_y, scale,
                                    view_offset_x, view_offset_y);

      // Draw the ray itself (yellow translucent line)
      DrawLineEx(start, end, 2.0f, COLOR_SENSOR_RAY);

      if (ray->did_hit) {
        Vector2 hit = world_to_screen(ray->hit_x, ray->hit_y, scale,
                                      view_offset_x, view_offset_y);
        // Draw a small wall segment at hit point (perpendicular to ray)
        float wall_half_len = 10.0f; // pixels
        float ray_angle =
            atan2f(ray->end_y - ray->start_y, ray->end_x - ray->start_x);
        float perp_angle = ray_angle + 3.14159f / 2.0f;
        Vector2 wall_start = {hit.x + cosf(perp_angle) * wall_half_len,
                              hit.y + sinf(perp_angle) * wall_half_len};
        Vector2 wall_end = {hit.x - cosf(perp_angle) * wall_half_len,
                            hit.y - sinf(perp_angle) * wall_half_len};
        DrawLineEx(wall_start, wall_end, 4.0f, COLOR_WALL_HIT);
        DrawCircleV(hit, 4.0f, COLOR_WALL_HIT);
      }
    }
  }

  // Draw right sensor rays and wall segments at hit points
  if (right_viz) {
    for (int i = 0; i < right_viz->ray_count; i++) {
      SensorRay *ray = &right_viz->rays[i];
      Vector2 start = world_to_screen(ray->start_x, ray->start_y, scale,
                                      view_offset_x, view_offset_y);
      Vector2 end = world_to_screen(ray->end_x, ray->end_y, scale,
                                    view_offset_x, view_offset_y);

      // Draw the ray itself
      DrawLineEx(start, end, 2.0f, COLOR_SENSOR_RAY);

      if (ray->did_hit) {
        Vector2 hit = world_to_screen(ray->hit_x, ray->hit_y, scale,
                                      view_offset_x, view_offset_y);
        // Draw a small wall segment at hit point
        float wall_half_len = 10.0f;
        float ray_angle =
            atan2f(ray->end_y - ray->start_y, ray->end_x - ray->start_x);
        float perp_angle = ray_angle + 3.14159f / 2.0f;
        Vector2 wall_start = {hit.x + cosf(perp_angle) * wall_half_len,
                              hit.y + sinf(perp_angle) * wall_half_len};
        Vector2 wall_end = {hit.x - cosf(perp_angle) * wall_half_len,
                            hit.y - sinf(perp_angle) * wall_half_len};
        DrawLineEx(wall_start, wall_end, 4.0f, COLOR_WALL_HIT);
        DrawCircleV(hit, 4.0f, COLOR_WALL_HIT);
      }
    }
  }
}

// =============================================================================
// MINIMAP
// =============================================================================
void render_minimap(RobotState *robot, Maze *maze, int x, int y, int size) {
  // Background
  DrawRectangle(x - 5, y - 5, size + 10, size + 10, (Color){20, 20, 30, 200});
  DrawRectangleLines(x - 5, y - 5, size + 10, size + 10, WHITE);

  // Calculate scale for minimap
  float maze_width_cm = maze->width * maze->cell_size_cm;
  float maze_height_cm = maze->height * maze->cell_size_cm;
  float mini_scale = (float)(size - 10) / fmaxf(maze_width_cm, maze_height_cm);

  float mini_offset_x = x + 5;
  float mini_offset_y = y + 5;

  // Draw walls (simplified)
  for (int i = 0; i < maze->wall_count; i++) {
    WallSegment *wall = &maze->walls[i];
    Vector2 start = world_to_screen(wall->x1, wall->y1, mini_scale,
                                    mini_offset_x, mini_offset_y);
    Vector2 end = world_to_screen(wall->x2, wall->y2, mini_scale, mini_offset_x,
                                  mini_offset_y);
    DrawLineV(start, end, (Color){150, 150, 160, 255});
  }

  // Draw robot position
  Vector2 robot_pos = world_to_screen(robot->x, robot->y, mini_scale,
                                      mini_offset_x, mini_offset_y);
  Color body_color =
      (Color){robot->color_r, robot->color_g, robot->color_b, 255};
  DrawCircleV(robot_pos, 4, body_color);

  // Draw direction
  Vector2 dir = world_to_screen(robot->x + cosf(robot->angle) * 10,
                                robot->y + sinf(robot->angle) * 10, mini_scale,
                                mini_offset_x, mini_offset_y);
  DrawLineEx(robot_pos, dir, 2.0f, WHITE);

  // Label
  DrawText("MINIMAP", x, y - 20, 12, WHITE);
}

// =============================================================================
// HUD
// =============================================================================
void render_hud(BatteryState *battery, float sim_time, RobotState *robot,
                RenderOptions *opts) {
  int width = GetScreenWidth();

  // Top bar background
  DrawRectangle(0, 0, width, 35, (Color){20, 20, 30, 230});

  // Battery display
  int bat_x = 10;
  int bat_width = 60;
  int bat_height = 20;
  int bat_y = 8;

  // Battery outline
  DrawRectangleLines(bat_x, bat_y, bat_width, bat_height, WHITE);
  DrawRectangle(bat_x + bat_width, bat_y + 5, 4, 10, WHITE); // Terminal

  // Battery fill
  float fill_ratio = battery->soc_percent / 100.0f;
  Color fill_color = GREEN;
  if (fill_ratio < 0.3f)
    fill_color = RED;
  else if (fill_ratio < 0.5f)
    fill_color = ORANGE;

  DrawRectangle(bat_x + 2, bat_y + 2, (int)((bat_width - 4) * fill_ratio),
                bat_height - 4, fill_color);

  // Battery text
  char bat_text[32];
  snprintf(bat_text, sizeof(bat_text), "%.1fV %.0f%%", battery->voltage,
           battery->soc_percent);
  DrawText(bat_text, bat_x + bat_width + 15, bat_y + 3, 14, WHITE);

  // Brownout warning
  if (battery->is_brownout) {
    DrawText("BROWNOUT!", bat_x + bat_width + 100, bat_y + 3, 14, RED);
  }

  // Time display
  char time_text[32];
  int minutes = (int)(sim_time / 60.0f);
  float seconds = sim_time - minutes * 60.0f;
  snprintf(time_text, sizeof(time_text), "Time: %02d:%05.2f", minutes, seconds);
  DrawText(time_text, width / 2 - 50, bat_y + 3, 14, WHITE);

  // Speed display
  char speed_text[32];
  float speed = sqrtf(robot->vx * robot->vx + robot->vy * robot->vy);
  snprintf(speed_text, sizeof(speed_text), "Speed: %.1f cm/s", speed);
  DrawText(speed_text, width - 150, bat_y + 3, 14, WHITE);

  // Debug info
  if (opts->show_debug_info) {
    int debug_y = 45;
    DrawText(TextFormat("Pos: (%.1f, %.1f) cm", robot->x, robot->y), 10,
             debug_y, 12, GRAY);
    DrawText(TextFormat("Angle: %.1f deg", robot->angle * 180.0f / 3.14159f),
             10, debug_y + 15, 12, GRAY);
    DrawText(TextFormat("Stalled: %s", robot->is_stalled ? "YES" : "no"), 10,
             debug_y + 30, 12, robot->is_stalled ? RED : GRAY);
    DrawText(
        TextFormat("F Sensor: %.1f cm", robot->front_sensor.last_distance_cm),
        10, debug_y + 45, 12, GRAY);
    DrawText(
        TextFormat("R Sensor: %.1f cm", robot->right_sensor.last_distance_cm),
        10, debug_y + 60, 12, GRAY);
    DrawText(TextFormat("Current: %.0f mA", battery->current_draw_ma), 10,
             debug_y + 75, 12, GRAY);
  }

  // Controls help
  int help_y = GetScreenHeight() - 25;
  DrawText("[R] Rays  [M] Minimap  [D] Debug  [F] Fog  [SPACE] Pause  [N] New  "
           "[ESC] Quit",
           10, help_y, 12, DARKGRAY);
}

// =============================================================================
// UI CONTROLS
// =============================================================================
void render_ui_controls(RenderOptions *opts) {
  // This could be extended with imgui-style buttons
  // For now, just keyboard controls (handled in process_input)
  (void)opts;
}

void render_process_input(RenderOptions *opts, bool *reset_requested,
                          bool *pause_requested) {
  if (IsKeyPressed(KEY_R)) {
    opts->show_sensor_rays = !opts->show_sensor_rays;
    printf("Sensor rays: %s\n", opts->show_sensor_rays ? "ON" : "OFF");
  }
  if (IsKeyPressed(KEY_M)) {
    opts->show_minimap = !opts->show_minimap;
    printf("Minimap: %s\n", opts->show_minimap ? "ON" : "OFF");
  }
  if (IsKeyPressed(KEY_D)) {
    opts->show_debug_info = !opts->show_debug_info;
    printf("Debug info: %s\n", opts->show_debug_info ? "ON" : "OFF");
  }
  if (IsKeyPressed(KEY_F)) {
    opts->show_full_map = !opts->show_full_map;
    printf("Full map: %s\n", opts->show_full_map ? "ON" : "OFF");
  }
  if (IsKeyPressed(KEY_N)) {
    *reset_requested = true;
  }
  if (IsKeyPressed(KEY_SPACE)) {
    *pause_requested = true;
  }
}

// =============================================================================
// 3D RENDERING (simplified)
// =============================================================================
void render_3d_view(RobotState *robot, Maze *maze, RenderOptions *opts) {
  (void)opts;
  // Update camera to follow robot
  float maze_center_x = (maze->width * maze->cell_size_cm) / 2.0f;
  float maze_center_y = (maze->height * maze->cell_size_cm) / 2.0f;
  float maze_size = fmaxf(maze->width, maze->height) * maze->cell_size_cm;

  camera_3d.target = (Vector3){maze_center_x, 0, maze_center_y};
  camera_3d.position = (Vector3){maze_center_x, maze_size * 1.2f,
                                 maze_center_y + maze_size * 0.8f};

  BeginMode3D(camera_3d);

  // Draw floor
  DrawPlane((Vector3){maze_center_x, 0, maze_center_y},
            (Vector2){maze->width * maze->cell_size_cm,
                      maze->height * maze->cell_size_cm},
            COLOR_FLOOR_TILE);

  // Draw walls as boxes
  float wall_height = 10.0f;
  for (int i = 0; i < maze->wall_count; i++) {
    WallSegment *wall = &maze->walls[i];
    float dx = wall->x2 - wall->x1;
    float dy = wall->y2 - wall->y1;
    float len = sqrtf(dx * dx + dy * dy);
    float cx = (wall->x1 + wall->x2) / 2.0f;
    float cy = (wall->y1 + wall->y2) / 2.0f;
    float angle = atan2f(dy, dx); // Unused in Simplified Cube drawing but
                                  // useful for rotation if refined

    // Draw as cube (simplified - should be rotated)
    // Warning: DrawCube is axis-aligned. For diagonals, it will look blocky.
    // Ideally we use DrawCubeWires or a Model.
    // For now keep as is.
    DrawCube((Vector3){cx, wall_height / 2.0f, cy}, len, wall_height,
             maze->wall_thickness_cm, COLOR_WALL);
  }

  // Draw robot as cube + wheels
  Color body_color =
      (Color){robot->color_r, robot->color_g, robot->color_b, 255};
  DrawCube((Vector3){robot->x, 3.0f, robot->y}, robot->body_width_cm, 5.0f,
           robot->body_length_cm, body_color);

  // Wheels
  float cos_a = cosf(robot->angle);
  float sin_a = sinf(robot->angle);

  // Left Wheel World Pos
  float lx = robot->x + robot->left_motor.x_offset_cm * cos_a -
             robot->left_motor.y_offset_cm * sin_a;
  float ly = robot->y + robot->left_motor.x_offset_cm * sin_a +
             robot->left_motor.y_offset_cm * cos_a;

  // Right Wheel World Pos
  float rx = robot->x + robot->right_motor.x_offset_cm * cos_a -
             robot->right_motor.y_offset_cm * sin_a;
  float ry = robot->y + robot->right_motor.x_offset_cm * sin_a +
             robot->right_motor.y_offset_cm * cos_a;

  DrawSphere((Vector3){lx, 2.0f, ly}, robot->left_motor.wheel_radius_cm,
             COLOR_WHEEL_LEFT);
  DrawSphere((Vector3){rx, 2.0f, ry}, robot->right_motor.wheel_radius_cm,
             COLOR_WHEEL_RIGHT);

  EndMode3D();
}
