/**
 * render.c - The Pretty Pictures Department
 *
 * Renders the robot sim using raylib because OpenGL raw is for masochists.
 * Procedurally generates textures because I'm too lazy to make real assets.
 *
 * Coordinate system reminder (because I keep forgetting):
 *   - Robot angle 0 = pointing RIGHT (+X)
 *   - Positive rotation = counter-clockwise
 *   - Sensor angle_deg is RELATIVE to robot facing direction
 *   - angle -90 = pointing to the robot's RIGHT
 *   - angle +90 = pointing to the robot's LEFT
 *
 * If sensors look wrong, check the damn angle_deg in robot_config.json
 */

#include "render.h"

#include <math.h>
#include <stdio.h>

static Camera3D camera_3d;
static float view_offset_x = 0;
static float view_offset_y = 0;
static float view_scale = 1.0f;

static const Color COLOR_BACKGROUND = {20, 24, 30, 255};
static const Color COLOR_FLOOR_TILE = {40, 44, 52, 255};
static const Color COLOR_WALL = {200, 200, 220, 255};

static const Color COLOR_WHEEL_RUBBER = {36, 46, 60, 255};
static const Color COLOR_PLYWOOD = {222, 184, 135, 255};
static const Color COLOR_SENSOR_PCB = {0, 85, 180, 255};
static const Color COLOR_SENSOR_EYE = {200, 200, 210, 255};
static const Color COLOR_SENSOR_RAY = {255, 220, 0, 60};
static const Color COLOR_WALL_HIT = {255, 50, 50, 200};
static const Color COLOR_EXIT = {0, 255, 100, 100};
static const Color COLOR_START = {100, 100, 255, 100};

static Texture2D tex_arduino;
static Texture2D tex_l298n;
static Texture2D tex_hcsr04;
static Texture2D tex_motor;
static Texture2D tex_wheel;
static Texture2D tex_baseplate;

static Model mdl_cube;

// Debug panel dragging state
#define DEBUG_PANEL_COUNT 3
typedef struct {
  int x, y;
  int width, height;
  bool is_dragging;
  int drag_offset_x, drag_offset_y;
} DebugPanel;

static DebugPanel debug_panels[DEBUG_PANEL_COUNT] = {
    {10, 45, 200, 145, false, 0, 0},  // General
    {10, 200, 200, 145, false, 0, 0}, // Motors
    {10, 355, 200, 100, false, 0, 0}  // Sensors
};
static bool debug_panels_initialized = false;

// Helper to generate a solid color texture with THICC borders
// Because who needs Photoshop when you can just smash the keyboard?
Texture2D gen_texture_rect(int width, int height, Color fill, Color border) {
  Image img = GenImageColor(width, height, fill);
  // Drawing THICC lines
  ImageDrawRectangleLines(&img, (Rectangle){0, 0, width, height}, 2, border);
  Texture2D tex = LoadTextureFromImage(img);
  UnloadImage(img);
  SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
  return tex;
}

// Procedurally generate "High Fidelity" assets
// (Unity missing texture purple)
void generate_assets() {
  // 1. Baseplate: It's wood. Or cardboard. Some brown stuff.
  tex_baseplate = gen_texture_rect(140, 200, (Color){222, 184, 135, 255},
                                   (Color){180, 150, 100, 255});

  // 2. Arduino Uno: The brain (blue thingy)
  {
    int w = 106, h = 136; // Approx 5.3x6.8cm @ 20px/cm
    Image img = GenImageColor(w, h, (Color){0, 120, 180, 255}); // Blue PCB
    ImageDrawRectangle(&img, 5, 40, 20, 30, LIGHTGRAY);         // USB hole
    ImageDrawRectangle(&img, 5, 80, 20, 30, BLACK);             // Power juice
    ImageDrawRectangle(&img, 30, 20, 60, 20,
                       (Color){40, 40, 40, 255}); // The chip
    ImageDrawRectangle(&img, 80, 10, 15, 116,
                       BLACK); // Headers (ouch to step on)
    ImageDrawRectangle(&img, 10, 10, 15, 20, BLACK); // Headers
    tex_arduino = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex_arduino, TEXTURE_FILTER_BILINEAR);
  }

  // 3. L298N: The hot boi (Motor Driver)
  {
    int w = 86, h = 86; // 4.3x4.3cm
    Image img =
        GenImageColor(w, h, (Color){200, 40, 40, 255}); // Red means fast
    ImageDrawRectangle(&img, 20, 20, 46, 46,
                       DARKGRAY);                   // Heatsink (it gets hot)
    ImageDrawRectangle(&img, 10, 10, 15, 15, BLUE); // Wires go here
    ImageDrawRectangle(&img, 10, 61, 15, 15, BLUE); // And here
    ImageDrawRectangle(&img, 61, 10, 15, 15, BLUE); // And here
    ImageDrawRectangle(&img, 61, 61, 15, 15, BLUE); // You get the idea
    tex_l298n = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex_l298n, TEXTURE_FILTER_BILINEAR);
  }

  // 4. HC-SR04: The Eyes (Wall detector 3000)
  {
    int w = 90, h = 40;                                   // 4.5x2.0cm
    Image img = GenImageColor(w, h, (Color){0, 0, 0, 0}); // Transparent bg
    // PCB
    ImageDrawRectangle(&img, 0, 10, w, h - 10, (Color){0, 120, 180, 255});
    // Eyes (Ultrasonic speakers actually)
    // Wow that was really cool
    ImageDrawCircle(&img, 25, 20, 16, LIGHTGRAY);
    ImageDrawCircle(&img, 25, 20, 12,
                    (Color){220, 220, 220, 255}); // Mesh grid thing
    ImageDrawCircle(&img, 65, 20, 16, LIGHTGRAY);
    ImageDrawCircle(&img, 65, 20, 12, (Color){220, 220, 220, 255});
    // Pins
    ImageDrawRectangle(&img, 35, 0, 20, 10, (Color){180, 180, 0, 255});
    tex_hcsr04 = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex_hcsr04, TEXTURE_FILTER_BILINEAR);
  }

  // 5. Motor: Yellow gearbox thing everyone uses
  {
    int w = 40, h = 80;
    Image img = GenImageColor(w, h, (Color){0, 0, 0, 0});
    // Yellow Gearbox (Banana yellow)
    ImageDrawRectangle(&img, 5, 5, 30, 40, YELLOW);
    // White Shaft (Spinny bit)
    ImageDrawRectangle(&img, 0, 20, 40, 4, WHITE);
    // DC Motor can
    ImageDrawRectangle(&img, 5, 45, 30, 30, LIGHTGRAY);
    tex_motor = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex_motor, TEXTURE_FILTER_BILINEAR);
  }

  // 6. Wheel: Black rubber circle (ground connector)
  {
    int w = 30, h = 80; // 1.5x4.0cm approx ratio
    Image img = GenImageColor(w, h, (Color){0, 0, 0, 0});
    // Tire
    Color rubber = (Color){40, 40, 45, 255};
    ImageDrawRectangle(&img, 0, 5, w, h - 10, rubber);
    // Treads - so we don't slip (we still slip)
    for (int i = 0; i < 10; i++) {
      ImageDrawLine(&img, 0, 8 + i * 7, w, 8 + i * 7, (Color){20, 20, 20, 100});
    }
    tex_wheel = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex_wheel, TEXTURE_FILTER_BILINEAR);
  }
}

void render_init(int width, int height, const char *title) {
  InitWindow(width, height, title);
  SetTargetFPS(60);

  camera_3d.position = (Vector3){0.0f, 100.0f, 100.0f};
  camera_3d.target = (Vector3){0.0f, 0.0f, 0.0f};
  camera_3d.up = (Vector3){0.0f, 1.0f, 0.0f};
  camera_3d.fovy = 45.0f;
  camera_3d.projection = CAMERA_PERSPECTIVE;

  generate_assets();

  mdl_cube = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
}

void render_cleanup(void) {
  UnloadTexture(tex_arduino);
  UnloadTexture(tex_l298n);
  UnloadTexture(tex_hcsr04);
  UnloadTexture(tex_motor);
  UnloadTexture(tex_wheel);
  UnloadTexture(tex_baseplate);
  UnloadModel(mdl_cube);
  CloseWindow();
}

Vector2 world_to_screen(float x_cm, float y_cm, float scale, float offset_x,
                        float offset_y) {
  Vector2 result;
  result.x = offset_x + x_cm * scale;
  result.y = offset_y + y_cm * scale;
  return result;
}

float get_fit_scale(Maze *maze, int view_width, int view_height) {
  float maze_width_cm = maze->width * maze->cell_size_cm;
  float maze_height_cm = maze->height * maze->cell_size_cm;

  float scale_x = (float)(view_width - 40) / maze_width_cm;
  float scale_y = (float)(view_height - 40) / maze_height_cm;

  return fminf(scale_x, scale_y);
}

void render_2d_view(RobotState *robot, Maze *maze, RenderOptions *opts) {
  int width = GetScreenWidth();
  int height = GetScreenHeight();

  view_scale = get_fit_scale(
      maze, width - (opts->show_minimap ? MINIMAP_SIZE + 20 : 0), height - 80);
  float maze_width_px = maze->width * maze->cell_size_cm * view_scale;
  float maze_height_px = maze->height * maze->cell_size_cm * view_scale;
  view_offset_x = (width - maze_width_px) / 2.0f;
  if (opts->show_minimap)
    view_offset_x -= (MINIMAP_SIZE + 20) / 2.0f;
  view_offset_y = 40 + (height - 80 - maze_height_px) / 2.0f;

  DrawRectangle((int)view_offset_x, (int)view_offset_y, (int)maze_width_px,
                (int)maze_height_px, COLOR_FLOOR_TILE);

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

  Vector2 exit_pos = world_to_screen(maze->exit_x, maze->exit_y, view_scale,
                                     view_offset_x, view_offset_y);
  DrawCircleV(exit_pos, maze->exit_width * view_scale / 2.0f, COLOR_EXIT);

  Vector2 start_pos = world_to_screen(maze->start_x, maze->start_y, view_scale,
                                      view_offset_x, view_offset_y);
  DrawCircleV(start_pos, maze->cell_size_cm * view_scale / 3.0f, COLOR_START);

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

  Vector2 robot_pos = world_to_screen(robot->x, robot->y, view_scale,
                                      view_offset_x, view_offset_y);
  render_robot_viz(robot, robot_pos.x, robot_pos.y, view_scale,
                   opts->show_sensor_rays);
}

static Vector2 rotate_point(Vector2 point, Vector2 pivot, float sin_a,
                            float cos_a) {
  float dx = point.x - pivot.x;
  float dy = point.y - pivot.y;
  return (Vector2){pivot.x + dx * cos_a - dy * sin_a,
                   pivot.y + dx * sin_a + dy * cos_a};
}

static void draw_hcsr04(Vector2 pos, float angle_rad, float scale) {
  float width_cm = 4.5f;
  float height_cm = 2.0f;
  float w = width_cm * scale;
  float h = height_cm * scale;

  Rectangle source = {0.0f, 0.0f, (float)tex_hcsr04.width,
                      (float)tex_hcsr04.height};
  Rectangle dest = {pos.x, pos.y, w, h};
  Vector2 origin = {w / 2.0f, h / 2.0f};

  // Rotate 90 deg because the texture is likely landscape but sensor mounts
  // width-wise? Actually hcsr04 texture is landscape (width > height).
  // Mounting: Front sensor usually faces forward. Texture width is the long
  // side. So standard rotation should be fine.
  DrawTexturePro(tex_hcsr04, source, dest, origin, angle_rad * RAD2DEG, WHITE);
}

void render_robot_viz(RobotState *robot, float screen_x, float screen_y,
                      float scale, bool show_rays) {
  float robot_width_px = robot->body_width_cm * scale;
  float robot_length_px = robot->body_length_cm * scale;
  (void)show_rays;

  float cos_a = cosf(robot->angle);
  float sin_a = sinf(robot->angle);

  float hw = robot_width_px / 2.0f;
  float hl = robot_length_px / 2.0f;

  Vector2 corners[4] = {{-hl, -hw}, {hl, -hw}, {hl, hw}, {-hl, hw}};

  Vector2 pos = {screen_x, screen_y};

  Vector2 rotated[4];
  for (int i = 0; i < 4; i++) {
    rotated[i].x = pos.x + corners[i].x * cos_a - corners[i].y * sin_a;
    rotated[i].y = pos.y + corners[i].x * sin_a + corners[i].y * cos_a;
  }

  // Body (Baseplate)
  float w = robot_width_px;
  float h = robot_length_px;
  Rectangle source = {0.0f, 0.0f, (float)tex_baseplate.width,
                      (float)tex_baseplate.height};
  Rectangle dest = {pos.x, pos.y, w, h};
  Vector2 origin = {w / 2.0f, h / 2.0f};
  // Draw baseplate (plywood)
  DrawTexturePro(tex_baseplate, source, dest, origin,
                 robot->angle * RAD2DEG + 90, WHITE);
  // Added +90 because wood grain usually looks better longitudinal or if
  // texture is rotated. Or maybe plain.

  // Draw Arduino
  // Assume Arduino is 5.3cm x 6.8cm approx.
  float ard_w_cm = 5.3f;
  float ard_h_cm = 6.8f;
  float ard_w = ard_w_cm * scale;
  float ard_h = ard_h_cm * scale;

  Rectangle ard_source = {0.0f, 0.0f, (float)tex_arduino.width,
                          (float)tex_arduino.height};
  // Center it slightly forward
  Vector2 ard_pos = {pos.x + cos_a * (h * 0.15f), pos.y + sin_a * (h * 0.15f)};
  Rectangle ard_dest = {ard_pos.x, ard_pos.y, ard_h,
                        ard_w}; // Swapped w/h for orientation
  Vector2 ard_origin = {ard_h / 2.0f, ard_w / 2.0f};

  // Rotate to match robot
  DrawTexturePro(tex_arduino, ard_source, ard_dest, ard_origin,
                 (robot->angle * RAD2DEG) - 90, WHITE);

  // Draw Battery (Blue LiPo)
  // Placement: Bottom of robot maybe? Or next to L298N?
  // Let's put slightly behind ard, centered or offset?
  // Config has "batteries" array, but for now we hardcode visual if sim struct
  // doesn't have it fully linked in rendering. Actually, let's assume one
  // battery pack, blue. Approx 7x3.6cm
  float bat_w_real = 7.0f;
  float bat_h_real = 3.6f;
  float bat_w = bat_w_real * scale;
  float bat_h = bat_h_real * scale;

  // Create a quick procedural texture or just draw Rect?
  // Drawing rect is easier for variable size, but texture is consistent.
  // Let's just draw a Blue Rectangle with Black border for now as we didn't
  // generate a texture for it in generate_assets yet Or add it to
  // generate_assets? User asked for battery asset. I will draw it procedurally
  // here using primitives for flexibility.
  float bat_off_x = -2.0f; // Centered
  float bat_off_y = 0.0f;
  // Screen pos
  float bat_sx = pos.x + (bat_off_x * cos_a - bat_off_y * sin_a) * scale;
  float bat_sy = pos.y + (bat_off_x * sin_a + bat_off_y * cos_a) * scale;

  Rectangle bat_rect = {bat_sx, bat_sy, bat_w, bat_h};
  Vector2 bat_orig = {bat_w / 2, bat_h / 2};
  DrawRectanglePro(bat_rect, bat_orig, robot->angle * RAD2DEG,
                   (Color){20, 80, 200, 255}); // Blue wrap
  DrawRectangleLinesEx((Rectangle){0, 0, 0, 0}, 1,
                       BLACK); // Can't easily rotate lines with simple call
  // Use texture if we want detail.

  // Draw L298N
  // Approx 4.3cm x 4.3cm
  float l_w = 4.3f * scale;
  float l_h = 4.3f * scale;
  Rectangle l298_source = {0.0f, 0.0f, (float)tex_l298n.width,
                           (float)tex_l298n.height};
  // Place behind (further back than battery?)
  Vector2 l298_pos = {pos.x - cos_a * (h * 0.35f), pos.y - sin_a * (h * 0.35f)};
  Rectangle l298_dest = {l298_pos.x, l298_pos.y, l_w, l_h};
  Vector2 l298_origin = {l_w / 2.0f, l_h / 2.0f};
  DrawTexturePro(tex_l298n, l298_source, l298_dest, l298_origin,
                 robot->angle * RAD2DEG, WHITE);

  // Draw Wheels (Rectangles with tread pattern)
  float wheel_radius_px = robot->left_motor.wheel_radius_cm * scale;
  float wheel_width_px = 1.5f * scale; // Approx 1.5cm width tire
  float wheel_diam_px = wheel_radius_px * 2.0f;

  Color tire_color = (Color){20, 20, 20, 255};

  // Left Wheel Function
  // Calculate center position
  float lw_offset_x = robot->left_motor.x_offset_cm * scale;
  float lw_offset_y = robot->left_motor.y_offset_cm * scale;
  float lw_wx = pos.x + lw_offset_x * cos_a - lw_offset_y * sin_a;
  float lw_wy = pos.y + lw_offset_x * sin_a + lw_offset_y * cos_a;

  Rectangle tire_rect = {lw_wx, lw_wy, wheel_diam_px, wheel_width_px};
  Vector2 tire_origin = {wheel_diam_px / 2.0f, wheel_width_px / 2.0f};
  DrawRectanglePro(tire_rect, tire_origin, robot->angle * RAD2DEG, tire_color);

  // Draw some tread lines
  int treads = 8;
  for (int i = 0; i < treads; i++) {
    float offset = (float)i / treads * wheel_diam_px - wheel_diam_px / 2.0f;
    Vector2 line_center = {lw_wx + cos_a * offset, lw_wy + sin_a * offset};
    // Draw short line perpendicular to wheel direction
    float line_len = wheel_width_px;
    Vector2 p1 = {line_center.x - sin_a * line_len / 2,
                  line_center.y + cos_a * line_len / 2};
    Vector2 p2 = {line_center.x + sin_a * line_len / 2,
                  line_center.y - cos_a * line_len / 2};
    DrawLineEx(p1, p2, 1.0f, DARKGRAY);
  }

  // Right Wheel
  float rw_offset_x = robot->right_motor.x_offset_cm * scale;
  float rw_offset_y = robot->right_motor.y_offset_cm * scale;
  float rw_wx = pos.x + rw_offset_x * cos_a - rw_offset_y * sin_a;
  float rw_wy = pos.y + rw_offset_x * sin_a + rw_offset_y * cos_a;

  Rectangle r_tire_rect = {rw_wx, rw_wy, wheel_diam_px, wheel_width_px};
  DrawRectanglePro(r_tire_rect, tire_origin, robot->angle * RAD2DEG,
                   tire_color);

  for (int i = 0; i < treads; i++) {
    float offset = (float)i / treads * wheel_diam_px - wheel_diam_px / 2.0f;
    Vector2 line_center = {rw_wx + cos_a * offset, rw_wy + sin_a * offset};
    float line_len = wheel_width_px;
    Vector2 p1 = {line_center.x - sin_a * line_len / 2,
                  line_center.y + cos_a * line_len / 2};
    Vector2 p2 = {line_center.x + sin_a * line_len / 2,
                  line_center.y - cos_a * line_len / 2};
    DrawLineEx(p1, p2, 1.0f, DARKGRAY);
  }

  // Caster
  float cw_offset_x = robot->caster_x_offset_cm * scale;
  float cw_offset_y = robot->caster_y_offset_cm * scale;
  float cw_wx = pos.x + cw_offset_x * cos_a - cw_offset_y * sin_a;
  float cw_wy = pos.y + cw_offset_x * sin_a + cw_offset_y * cos_a;
  DrawCircle((int)cw_wx, (int)cw_wy, wheel_radius_px * 0.6f, LIGHTGRAY);
  DrawCircleLines((int)cw_wx, (int)cw_wy, wheel_radius_px * 0.6f, GRAY);

  float fs_offset_x = robot->front_sensor.x_offset_cm * scale;
  float fs_offset_y = robot->front_sensor.y_offset_cm * scale;
  float fs_wx = pos.x + fs_offset_x * cos_a - fs_offset_y * sin_a;
  float fs_wy = pos.y + fs_offset_x * sin_a + fs_offset_y * cos_a;

  // Render front sensor at robot angle + sensor's configured angle
  float fs_angle_rad =
      robot->angle + (robot->front_sensor.angle_deg * 3.14159265f / 180.0f);
  draw_hcsr04((Vector2){fs_wx, fs_wy}, fs_angle_rad, scale);

  float rs_offset_x = robot->right_sensor.x_offset_cm * scale;
  float rs_offset_y = robot->right_sensor.y_offset_cm * scale;
  float rs_wx = pos.x + rs_offset_x * cos_a - rs_offset_y * sin_a;
  float rs_wy = pos.y + rs_offset_x * sin_a + rs_offset_y * cos_a;

  // Render right sensor at robot angle + sensor's configured angle
  float rs_angle_rad =
      robot->angle + (robot->right_sensor.angle_deg * 3.14159265f / 180.0f);
  draw_hcsr04((Vector2){rs_wx, rs_wy}, rs_angle_rad, scale);

  float dir_len_px = robot->body_length_cm * 0.6f * scale;
  Vector2 dir_end = {pos.x + cosf(robot->angle) * dir_len_px,
                     pos.y + sinf(robot->angle) * dir_len_px};
  DrawLineEx(pos, dir_end, 1.0f, DARKGRAY);
}

void render_sensor_rays(SensorVisualization *left_viz,
                        SensorVisualization *right_viz, float scale) {

  if (left_viz) {
    for (int i = 0; i < left_viz->ray_count; i++) {
      SensorRay *ray = &left_viz->rays[i];
      Vector2 start = world_to_screen(ray->start_x, ray->start_y, scale,
                                      view_offset_x, view_offset_y);
      Vector2 end = world_to_screen(ray->end_x, ray->end_y, scale,
                                    view_offset_x, view_offset_y);

      DrawLineEx(start, end, 2.0f, COLOR_SENSOR_RAY);

      if (ray->did_hit) {
        Vector2 hit = world_to_screen(ray->hit_x, ray->hit_y, scale,
                                      view_offset_x, view_offset_y);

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

  if (right_viz) {
    for (int i = 0; i < right_viz->ray_count; i++) {
      SensorRay *ray = &right_viz->rays[i];
      Vector2 start = world_to_screen(ray->start_x, ray->start_y, scale,
                                      view_offset_x, view_offset_y);
      Vector2 end = world_to_screen(ray->end_x, ray->end_y, scale,
                                    view_offset_x, view_offset_y);

      DrawLineEx(start, end, 2.0f, COLOR_SENSOR_RAY);

      if (ray->did_hit) {
        Vector2 hit = world_to_screen(ray->hit_x, ray->hit_y, scale,
                                      view_offset_x, view_offset_y);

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

void render_minimap(RobotState *robot, Maze *maze, int x, int y, int size) {

  DrawRectangle(x - 5, y - 5, size + 10, size + 10, (Color){20, 20, 30, 200});
  DrawRectangleLines(x - 5, y - 5, size + 10, size + 10, WHITE);

  float maze_width_cm = maze->width * maze->cell_size_cm;
  float maze_height_cm = maze->height * maze->cell_size_cm;
  float mini_scale = (float)(size - 10) / fmaxf(maze_width_cm, maze_height_cm);

  float mini_offset_x = x + 5;
  float mini_offset_y = y + 5;

  for (int i = 0; i < maze->wall_count; i++) {
    WallSegment *wall = &maze->walls[i];
    Vector2 start = world_to_screen(wall->x1, wall->y1, mini_scale,
                                    mini_offset_x, mini_offset_y);
    Vector2 end = world_to_screen(wall->x2, wall->y2, mini_scale, mini_offset_x,
                                  mini_offset_y);
    DrawLineV(start, end, (Color){150, 150, 160, 255});
  }

  Vector2 robot_pos = world_to_screen(robot->x, robot->y, mini_scale,
                                      mini_offset_x, mini_offset_y);
  Color body_color =
      (Color){robot->color_r, robot->color_g, robot->color_b, 255};
  DrawCircleV(robot_pos, 4, body_color);

  Vector2 dir = world_to_screen(robot->x + cosf(robot->angle) * 10,
                                robot->y + sinf(robot->angle) * 10, mini_scale,
                                mini_offset_x, mini_offset_y);
  DrawLineEx(robot_pos, dir, 2.0f, WHITE);

  DrawText("MINIMAP", x, y - 20, 12, WHITE);
}

void render_hud(BatteryState *battery, float sim_time, RobotState *robot,
                RenderOptions *opts) {
  int width = GetScreenWidth();

  DrawRectangle(0, 0, width, 35, (Color){20, 20, 30, 230});

  int bat_x = 10;
  int bat_width = 60;
  int bat_height = 20;
  int bat_y = 8;

  DrawRectangleLines(bat_x, bat_y, bat_width, bat_height, WHITE);
  DrawRectangle(bat_x + bat_width, bat_y + 5, 4, 10, WHITE);

  float fill_ratio = battery->soc_percent / 100.0f;
  Color fill_color = GREEN;
  if (fill_ratio < 0.3f)
    fill_color = RED;
  else if (fill_ratio < 0.5f)
    fill_color = ORANGE;

  DrawRectangle(bat_x + 2, bat_y + 2, (int)((bat_width - 4) * fill_ratio),
                bat_height - 4, fill_color);

  char bat_text[32];
  snprintf(bat_text, sizeof(bat_text), "%.1fV %.0f%%", battery->voltage,
           battery->soc_percent);
  DrawText(bat_text, bat_x + bat_width + 15, bat_y + 3, 14, WHITE);

  if (battery->is_brownout) {
    DrawText("BROWNOUT!", bat_x + bat_width + 100, bat_y + 3, 14, RED);
  }

  char time_text[32];
  int minutes = (int)(sim_time / 60.0f);
  float seconds = sim_time - minutes * 60.0f;
  snprintf(time_text, sizeof(time_text), "Time: %02d:%05.2f", minutes, seconds);
  DrawText(time_text, width / 2 - 50, bat_y + 3, 14, WHITE);

  char speed_text[32];
  float speed = sqrtf(robot->vx * robot->vx + robot->vy * robot->vy);
  snprintf(speed_text, sizeof(speed_text), "Speed: %.1f cm/s", speed);
  DrawText(speed_text, width - 150, bat_y + 3, 14, WHITE);

  if (opts->show_debug_info) {
    // Initialize panel positions if needed (vertical stack layout)
    if (!debug_panels_initialized) {
      int base_y = 45;
      debug_panels[0] = (DebugPanel){10, base_y, 200, 145, false, 0, 0};
      debug_panels[1] = (DebugPanel){10, base_y + 155, 200, 145, false, 0, 0};
      debug_panels[2] = (DebugPanel){10, base_y + 310, 200, 100, false, 0, 0};
      debug_panels_initialized = true;
    }

    int panel_padding = 5;
    int header_height = 20;
    Color panel_bg = (Color){25, 25, 35, 220};
    Color header_bg = (Color){40, 45, 60, 240};
    Color header_color = (Color){100, 150, 255, 255};
    Color label_color = (Color){180, 180, 180, 255};
    Color border_color = (Color){60, 60, 80, 255};
    Color drag_indicator = (Color){80, 100, 140, 255};

    Vector2 mouse = GetMousePosition();
    bool mouse_pressed = IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
    bool mouse_down = IsMouseButtonDown(MOUSE_LEFT_BUTTON);
    bool mouse_released = IsMouseButtonReleased(MOUSE_LEFT_BUTTON);

    // Handle dragging for all panels
    for (int i = 0; i < DEBUG_PANEL_COUNT; i++) {
      DebugPanel *p = &debug_panels[i];
      Rectangle header_rect = {p->x, p->y, p->width, header_height};

      // Check if mouse clicked on header (start drag)
      if (mouse_pressed && CheckCollisionPointRec(mouse, header_rect)) {
        p->is_dragging = true;
        p->drag_offset_x = (int)mouse.x - p->x;
        p->drag_offset_y = (int)mouse.y - p->y;
      }

      // Update position while dragging
      if (p->is_dragging && mouse_down) {
        p->x = (int)mouse.x - p->drag_offset_x;
        p->y = (int)mouse.y - p->drag_offset_y;

        // Clamp to screen bounds
        if (p->x < 0)
          p->x = 0;
        if (p->y < 35)
          p->y = 35; // Below top HUD bar
        if (p->x + p->width > width)
          p->x = width - p->width;
        if (p->y + p->height > GetScreenHeight() - 30)
          p->y = GetScreenHeight() - 30 - p->height;
      }

      // Stop dragging on release
      if (mouse_released) {
        p->is_dragging = false;
      }
    }

    // =========================================================================
    // Panel 0: General Info
    // =========================================================================
    {
      DebugPanel *p = &debug_panels[0];
      int px = p->x, py = p->y, pw = p->width, ph = p->height;

      DrawRectangle(px, py, pw, ph, panel_bg);
      DrawRectangle(px, py, pw, header_height,
                    p->is_dragging ? drag_indicator : header_bg);
      DrawRectangleLines(px, py, pw, ph, border_color);

      // Drag handle indicator (dots)
      for (int dot = 0; dot < 3; dot++) {
        DrawCircle(px + pw - 15 + dot * 5, py + header_height / 2, 2,
                   (Color){100, 100, 120, 200});
      }

      DrawText("GENERAL", px + panel_padding, py + 4, 12, header_color);
      int line_y = py + header_height + 5;

      DrawText(TextFormat("Position: (%.1f, %.1f)", robot->x, robot->y),
               px + panel_padding, line_y, 11, label_color);
      line_y += 14;

      DrawText(TextFormat("Angle: %.1f deg", robot->angle * 180.0f / 3.14159f),
               px + panel_padding, line_y, 11, label_color);
      line_y += 14;

      DrawText(TextFormat("Velocity: (%.1f, %.1f) cm/s", robot->vx, robot->vy),
               px + panel_padding, line_y, 11, label_color);
      line_y += 14;

      DrawText(TextFormat("Angular: %.2f rad/s", robot->angular_vel),
               px + panel_padding, line_y, 11, label_color);
      line_y += 14;

      Color stall_color = robot->is_stalled ? RED : (Color){100, 255, 100, 255};
      DrawText(TextFormat("Stalled: %s", robot->is_stalled ? "YES" : "no"),
               px + panel_padding, line_y, 11, stall_color);
      line_y += 14;

      Color collision_color =
          robot->is_colliding ? ORANGE : (Color){100, 255, 100, 255};
      DrawText(TextFormat("Collision: %s", robot->is_colliding ? "YES" : "no"),
               px + panel_padding, line_y, 11, collision_color);
      line_y += 14;

      DrawText(TextFormat("Current: %.0f mA", battery->current_draw_ma),
               px + panel_padding, line_y, 11, label_color);
    }

    // =========================================================================
    // Panel 1: Motors
    // =========================================================================
    {
      DebugPanel *p = &debug_panels[1];
      int px = p->x, py = p->y, pw = p->width, ph = p->height;

      DrawRectangle(px, py, pw, ph, panel_bg);
      DrawRectangle(px, py, pw, header_height,
                    p->is_dragging ? drag_indicator : header_bg);
      DrawRectangleLines(px, py, pw, ph, border_color);

      for (int dot = 0; dot < 3; dot++) {
        DrawCircle(px + pw - 15 + dot * 5, py + header_height / 2, 2,
                   (Color){100, 100, 120, 200});
      }

      DrawText("MOTORS", px + panel_padding, py + 4, 12, header_color);
      int line_y = py + header_height + 5;

      DrawText("Left Motor:", px + panel_padding, line_y, 11,
               (Color){255, 200, 100, 255});
      line_y += 14;

      DrawText(TextFormat("  RPM: %.1f", robot->left_motor.current_rpm),
               px + panel_padding, line_y, 11, label_color);
      line_y += 13;

      DrawText(TextFormat("  Target: %.1f", robot->left_motor.target_rpm),
               px + panel_padding, line_y, 11, label_color);
      line_y += 13;

      DrawText(TextFormat("  Dir: %s",
                          robot->left_motor.direction > 0 ? "FWD" : "REV"),
               px + panel_padding, line_y, 11, label_color);
      line_y += 16;

      DrawText("Right Motor:", px + panel_padding, line_y, 11,
               (Color){255, 200, 100, 255});
      line_y += 14;

      DrawText(TextFormat("  RPM: %.1f", robot->right_motor.current_rpm),
               px + panel_padding, line_y, 11, label_color);
      line_y += 13;

      DrawText(TextFormat("  Target: %.1f", robot->right_motor.target_rpm),
               px + panel_padding, line_y, 11, label_color);
      line_y += 13;

      DrawText(TextFormat("  Dir: %s",
                          robot->right_motor.direction > 0 ? "FWD" : "REV"),
               px + panel_padding, line_y, 11, label_color);
    }

    // =========================================================================
    // Panel 2: Sensors
    // =========================================================================
    {
      DebugPanel *p = &debug_panels[2];
      int px = p->x, py = p->y, pw = p->width, ph = p->height;

      DrawRectangle(px, py, pw, ph, panel_bg);
      DrawRectangle(px, py, pw, header_height,
                    p->is_dragging ? drag_indicator : header_bg);
      DrawRectangleLines(px, py, pw, ph, border_color);

      for (int dot = 0; dot < 3; dot++) {
        DrawCircle(px + pw - 15 + dot * 5, py + header_height / 2, 2,
                   (Color){100, 100, 120, 200});
      }

      DrawText("SENSORS", px + panel_padding, py + 4, 12, header_color);
      int line_y = py + header_height + 5;

      float front_dist = robot->front_sensor.last_distance_cm;
      Color front_color = (front_dist < 10.0f)   ? RED
                          : (front_dist < 20.0f) ? ORANGE
                                                 : label_color;
      DrawText(TextFormat("Front: %.1f cm", front_dist), px + panel_padding,
               line_y, 11, front_color);
      line_y += 14;

      DrawText(TextFormat("  Pins: T=%d E=%d", robot->front_sensor.trig_pin,
                          robot->front_sensor.echo_pin),
               px + panel_padding, line_y, 10, (Color){140, 140, 140, 255});
      line_y += 16;

      float right_dist = robot->right_sensor.last_distance_cm;
      Color right_color = (right_dist < 10.0f)   ? RED
                          : (right_dist < 20.0f) ? ORANGE
                                                 : label_color;
      DrawText(TextFormat("Right: %.1f cm", right_dist), px + panel_padding,
               line_y, 11, right_color);
      line_y += 14;

      DrawText(TextFormat("  Pins: T=%d E=%d", robot->right_sensor.trig_pin,
                          robot->right_sensor.echo_pin),
               px + panel_padding, line_y, 10, (Color){140, 140, 140, 255});
    }
  }

  int help_y = GetScreenHeight() - 25;
  DrawText("[R] Rays  [M] Minimap  [D] Debug  [F] Fog  [SPACE] Pause  [N] New  "
           "[ESC] Quit",
           10, help_y, 12, DARKGRAY);
}

void render_ui_controls(RenderOptions *opts) { (void)opts; }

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

void render_3d_view(RobotState *robot, Maze *maze, RenderOptions *opts) {
  (void)opts;

  float maze_center_x = (maze->width * maze->cell_size_cm) / 2.0f;
  float maze_center_y = (maze->height * maze->cell_size_cm) / 2.0f;
  float maze_size = fmaxf(maze->width, maze->height) * maze->cell_size_cm;

  camera_3d.target = (Vector3){maze_center_x, 0, maze_center_y};
  camera_3d.position = (Vector3){maze_center_x, maze_size * 1.2f,
                                 maze_center_y + maze_size * 0.8f};

  BeginMode3D(camera_3d);

  DrawPlane((Vector3){maze_center_x, 0, maze_center_y},
            (Vector2){maze->width * maze->cell_size_cm,
                      maze->height * maze->cell_size_cm},
            COLOR_FLOOR_TILE);

  float wall_height = 10.0f;
  for (int i = 0; i < maze->wall_count; i++) {
    WallSegment *wall = &maze->walls[i];
    float dx = wall->x2 - wall->x1;
    float dy = wall->y2 - wall->y1;
    float len = sqrtf(dx * dx + dy * dy);
    float cx = (wall->x1 + wall->x2) / 2.0f;
    float cy = (wall->y1 + wall->y2) / 2.0f;
    float angle = atan2f(dy, dx);

    DrawCube((Vector3){cx, wall_height / 2.0f, cy}, len, wall_height,
             maze->wall_thickness_cm, COLOR_WALL);
  }

  // Robot Body
  mdl_cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = tex_baseplate;
  float body_y = 3.0f;
  float body_thickness = 1.0f;
  // Rotation: Raylib 3D uses standard math, but check angle sign.
  // 2D 'angle' increases CCW. Screen Y is down.
  // In 3D (X, Z), if Y->Z, visual matching might need inversion.
  // Trial: -angle * RAD2DEG.
  DrawModelEx(
      mdl_cube, (Vector3){robot->x, body_y, robot->y}, (Vector3){0, 1, 0},
      -robot->angle * RAD2DEG + 90,
      (Vector3){robot->body_width_cm, body_thickness, robot->body_length_cm},
      WHITE);

  float cos_a = cosf(robot->angle);
  float sin_a = sinf(robot->angle);

  // Arduino
  mdl_cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = tex_arduino;
  float ard_offset_cm = robot->body_length_cm * 0.15f;
  Vector3 ard_pos = {robot->x + cos_a * ard_offset_cm,
                     body_y + body_thickness / 2 + 0.1f, // On top
                     robot->y + sin_a * ard_offset_cm};
  float ard_w = 5.3f;
  float ard_h = 6.8f;
  // Rotate: -angle + 90 (to match 2D rotation of +90-90?)
  // 2D was: angle - 90.
  // So -angle + 90 ?
  DrawModelEx(mdl_cube, ard_pos, (Vector3){0, 1, 0},
              -robot->angle * RAD2DEG - 90, (Vector3){ard_h, 0.2f, ard_w},
              WHITE);

  // L298N
  mdl_cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = tex_l298n;
  float l_offset_cm = robot->body_length_cm * 0.2f;
  Vector3 l298_pos = {robot->x - cos_a * l_offset_cm,
                      body_y + body_thickness / 2 + 0.1f,
                      robot->y - sin_a * l_offset_cm};
  float l_sz = 4.3f;
  DrawModelEx(mdl_cube, l298_pos, (Vector3){0, 1, 0}, -robot->angle * RAD2DEG,
              (Vector3){l_sz, 0.2f, l_sz}, WHITE);

  // Wheels (Spheres for now, colored)
  float lx = robot->x + robot->left_motor.x_offset_cm * cos_a -
             robot->left_motor.y_offset_cm * sin_a;
  float ly = robot->y + robot->left_motor.x_offset_cm * sin_a +
             robot->left_motor.y_offset_cm * cos_a;

  float rx = robot->x + robot->right_motor.x_offset_cm * cos_a -
             robot->right_motor.y_offset_cm * sin_a;
  float ry = robot->y + robot->right_motor.x_offset_cm * sin_a +
             robot->right_motor.y_offset_cm * cos_a;

  DrawSphere((Vector3){lx, 2.0f, ly}, robot->left_motor.wheel_radius_cm,
             COLOR_WHEEL_RUBBER);
  DrawSphere((Vector3){rx, 2.0f, ry}, robot->right_motor.wheel_radius_cm,
             COLOR_WHEEL_RUBBER);

  EndMode3D();
}
