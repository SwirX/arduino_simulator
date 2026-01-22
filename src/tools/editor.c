#include "../core/maze.h"
#include "../core/motors.h"
#include "../core/physics.h"
#include "../sim/render.h"
#include "../utils/config_loader.h"
#include "../utils/json_utils.h"
#include "raylib.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// --- Constants & Enums ---
typedef enum {
  MODE_MENU,
  MODE_ROBOT_EDITOR,
  MODE_MAZE_EDITOR,
  MODE_MAZE_SETUP
} EditorMode;

typedef enum { TOOL_PAN = 0, TOOL_SELECT = 1, TOOL_ROTATE = 2 } RobotEditorTool;

typedef enum {
  MAZE_TOOL_PAN = 0,
  MAZE_TOOL_EDIT = 1,
  MAZE_TOOL_START = 2,
  MAZE_TOOL_END = 3
} MazeEditorTool;

typedef enum {
  SELECTION_NONE,
  SELECTION_BODY,
  SELECTION_LEFT_WHEEL,
  SELECTION_RIGHT_WHEEL,
  SELECTION_FRONT_SENSOR,
  SELECTION_RIGHT_SENSOR,
  SELECTION_CASTER,
  SELECTION_ARDUINO,
  SELECTION_DRIVER,
  SELECTION_BATTERY
} SelectionType;

// Component sizes in cm for accurate hitbox detection
#define ARDUINO_WIDTH_CM 5.3f
#define ARDUINO_HEIGHT_CM 6.8f
#define L298N_SIZE_CM 4.3f
#define BATTERY_WIDTH_CM 7.0f
#define BATTERY_HEIGHT_CM 3.6f
#define SENSOR_WIDTH_CM 4.5f
#define SENSOR_HEIGHT_CM 2.0f

typedef struct {
  RobotConfig config;
  RobotState local_robot;
  Maze maze;

  EditorMode mode;
  RobotEditorTool robot_tool;
  MazeEditorTool maze_tool;
  SelectionType selection;

  Vector2 drag_start;
  Vector2 component_start_pos;
  bool is_dragging;
  bool is_panning;
  float current_angle_deg;

  float view_scale;
  float view_offset_x;
  float view_offset_y;

  // Maze Editor
  char maze_filename[64];
  int maze_filename_len;
  float maze_view_offset_x;
  float maze_view_offset_y;
  float maze_view_scale;

  // Maze Setup
  int setup_cell_size_cm;
  int setup_grid_width;
  int setup_grid_height;
  int setup_active_field; // 0=cell_size, 1=width, 2=height
  char setup_input[16];
  int setup_input_len;
} EditorState;

static EditorState editor;

// --- Helper Functions ---

static Vector2 editor_screen_to_world(Vector2 screen, float center_x,
                                      float center_y, float scale) {
  return (Vector2){(screen.x - center_x) / scale,
                   (screen.y - center_y) / scale};
}

static Vector2 editor_world_to_screen(float x, float y, float center_x,
                                      float center_y, float scale) {
  return (Vector2){center_x + x * scale, center_y + y * scale};
}

static void update_robot_from_config(void) {
  editor.local_robot.body_width_cm = editor.config.body_width_cm;
  editor.local_robot.body_length_cm = editor.config.body_length_cm;
  editor.local_robot.mass_grams = editor.config.mass_grams;
  editor.local_robot.angle = 0;
  editor.local_robot.x = 0;
  editor.local_robot.y = 0;
  editor.local_robot.color_r = editor.config.color_r;
  editor.local_robot.color_g = editor.config.color_g;
  editor.local_robot.color_b = editor.config.color_b;

  editor.local_robot.left_motor.x_offset_cm =
      editor.config.left_motor.x_offset_cm;
  editor.local_robot.left_motor.y_offset_cm =
      editor.config.left_motor.y_offset_cm;
  editor.local_robot.left_motor.wheel_radius_cm =
      editor.config.left_motor.radius_cm;

  editor.local_robot.right_motor.x_offset_cm =
      editor.config.right_motor.x_offset_cm;
  editor.local_robot.right_motor.y_offset_cm =
      editor.config.right_motor.y_offset_cm;
  editor.local_robot.right_motor.wheel_radius_cm =
      editor.config.right_motor.radius_cm;

  editor.local_robot.front_sensor.x_offset_cm =
      editor.config.front_sensor.x_offset_cm;
  editor.local_robot.front_sensor.y_offset_cm =
      editor.config.front_sensor.y_offset_cm;
  editor.local_robot.front_sensor.angle_deg =
      editor.config.front_sensor.angle_deg;

  editor.local_robot.right_sensor.x_offset_cm =
      editor.config.right_sensor.x_offset_cm;
  editor.local_robot.right_sensor.y_offset_cm =
      editor.config.right_sensor.y_offset_cm;
  editor.local_robot.right_sensor.angle_deg =
      editor.config.right_sensor.angle_deg;

  editor.local_robot.caster_x_offset_cm = editor.config.caster.x_offset_cm;
  editor.local_robot.caster_y_offset_cm = editor.config.caster.y_offset_cm;
  editor.local_robot.caster_friction = editor.config.caster.friction;

  editor.local_robot.arduino.x_offset = editor.config.arduino.x_offset_cm;
  editor.local_robot.arduino.y_offset = editor.config.arduino.y_offset_cm;
  editor.local_robot.arduino.angle = editor.config.arduino.angle_deg;

  editor.local_robot.driver.x_offset = editor.config.driver.x_offset_cm;
  editor.local_robot.driver.y_offset = editor.config.driver.y_offset_cm;
  editor.local_robot.driver.angle = editor.config.driver.angle_deg;

  editor.local_robot.battery.x_offset = editor.config.battery.x_offset_cm;
  editor.local_robot.battery.y_offset = editor.config.battery.y_offset_cm;
  editor.local_robot.battery.angle = editor.config.battery.angle_deg;
}

// --- Menu Mode ---
// Update logic handled in main loop or Draw (simple button checks)

static void draw_menu(int screenWidth, int screenHeight) {
  float btn_w = 200;
  float btn_h = 50;
  float center_x = screenWidth / 2.0f;
  float start_y = screenHeight / 2.0f - 80;

  DrawText("SIMULATION EDITOR",
           (int)(center_x - MeasureText("SIMULATION EDITOR", 40) / 2.0f),
           (int)(start_y - 100), 40, WHITE);

  Rectangle btn_robot = {center_x - btn_w / 2, start_y, btn_w, btn_h};
  Rectangle btn_new_maze = {center_x - btn_w / 2, start_y + 70, btn_w, btn_h};
  Rectangle btn_edit_maze = {center_x - btn_w / 2, start_y + 140, btn_w, btn_h};

  Vector2 mouse = GetMousePosition();

  // Robot Editor Button
  Color col_robot =
      CheckCollisionPointRec(mouse, btn_robot) ? SKYBLUE : DARKBLUE;
  if (CheckCollisionPointRec(mouse, btn_robot) &&
      IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
    editor.mode = MODE_ROBOT_EDITOR;
  }
  DrawRectangleRec(btn_robot, col_robot);
  DrawText("Robot Editor", (int)(btn_robot.x + 40), (int)(btn_robot.y + 15), 20,
           WHITE);

  // New Maze Button (goes to setup)
  Color col_new =
      CheckCollisionPointRec(mouse, btn_new_maze) ? ORANGE : DARKBROWN;
  if (CheckCollisionPointRec(mouse, btn_new_maze) &&
      IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
    // Initialize setup defaults
    editor.setup_cell_size_cm = 18;
    editor.setup_grid_width = 8;
    editor.setup_grid_height = 8;
    editor.setup_active_field = 0;
    snprintf(editor.setup_input, sizeof(editor.setup_input), "%d",
             editor.setup_cell_size_cm);
    editor.setup_input_len = strlen(editor.setup_input);
    editor.mode = MODE_MAZE_SETUP;
  }
  DrawRectangleRec(btn_new_maze, col_new);
  DrawText("New Maze", (int)(btn_new_maze.x + 55), (int)(btn_new_maze.y + 15),
           20, WHITE);

  // Edit Existing Maze Button (loads current maze)
  Color col_edit =
      CheckCollisionPointRec(mouse, btn_edit_maze) ? LIME : DARKGREEN;
  if (CheckCollisionPointRec(mouse, btn_edit_maze) &&
      IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
    // Initialize view for existing maze
    editor.maze_view_offset_x = 50.0f;
    editor.maze_view_offset_y = 100.0f;
    editor.maze_view_scale = 30.0f;
    editor.mode = MODE_MAZE_EDITOR;
  }
  DrawRectangleRec(btn_edit_maze, col_edit);
  DrawText("Edit Maze", (int)(btn_edit_maze.x + 50),
           (int)(btn_edit_maze.y + 15), 20, WHITE);
}

// --- Robot Editor Mode ---

static bool check_and_select(Vector2 mouse, float x, float y,
                             SelectionType type, float radius, float center_x,
                             float center_y) {
  Vector2 pos =
      editor_world_to_screen(x, y, center_x, center_y, editor.view_scale);
  if (CheckCollisionPointCircle(mouse, pos, radius)) {
    editor.selection = type;
    editor.is_dragging = true;
    editor.component_start_pos = (Vector2){x, y};
    // Also store initial angle if needed, but we edit angle with keys
    if (type == SELECTION_ARDUINO)
      editor.current_angle_deg = editor.config.arduino.angle_deg;
    if (type == SELECTION_DRIVER)
      editor.current_angle_deg = editor.config.driver.angle_deg;
    if (type == SELECTION_BATTERY)
      editor.current_angle_deg = editor.config.battery.angle_deg;
    if (type == SELECTION_FRONT_SENSOR)
      editor.current_angle_deg = editor.config.front_sensor.angle_deg;
    if (type == SELECTION_RIGHT_SENSOR)
      editor.current_angle_deg = editor.config.right_sensor.angle_deg;
    return true;
  }
  return false;
}

static void update_robot_editor(int screenWidth, int screenHeight) {
  float center_x = screenWidth / 2.0f;
  float center_y = screenHeight / 2.0f;
  Vector2 mouse = GetMousePosition();

  // Toolbar key handlers
  if (IsKeyPressed(KEY_ONE)) {
    editor.robot_tool = TOOL_PAN;
  }
  if (IsKeyPressed(KEY_TWO)) {
    editor.robot_tool = TOOL_SELECT;
  }
  if (IsKeyPressed(KEY_THREE)) {
    editor.robot_tool = TOOL_ROTATE;
  }

  // Pan tool: right-click drag to pan view
  if (editor.robot_tool == TOOL_PAN) {
    if (IsMouseButtonPressed(MOUSE_RIGHT_BUTTON)) {
      editor.is_panning = true;
      editor.drag_start = mouse;
    }
    if (IsMouseButtonReleased(MOUSE_RIGHT_BUTTON)) {
      editor.is_panning = false;
    }
    if (editor.is_panning) {
      Vector2 delta = {mouse.x - editor.drag_start.x,
                       mouse.y - editor.drag_start.y};
      editor.view_offset_x += delta.x;
      editor.view_offset_y += delta.y;
      editor.drag_start = mouse;
    }
  }

  if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
    // Use component-specific hitbox sizes
    bool selected = false;

    // Caster (circular, use radius * scale as click radius)
    float caster_click_rad =
        fmaxf(editor.config.caster.radius_cm * editor.view_scale, 10.0f);
    if (!selected)
      selected =
          check_and_select(mouse, editor.config.caster.x_offset_cm,
                           editor.config.caster.y_offset_cm, SELECTION_CASTER,
                           caster_click_rad, center_x, center_y);

    // Wheels (use wheel radius)
    float wheel_click_rad =
        fmaxf(editor.config.left_motor.radius_cm * editor.view_scale, 10.0f);
    if (!selected)
      selected = check_and_select(mouse, editor.config.left_motor.x_offset_cm,
                                  editor.config.left_motor.y_offset_cm,
                                  SELECTION_LEFT_WHEEL, wheel_click_rad,
                                  center_x, center_y);
    if (!selected)
      selected = check_and_select(mouse, editor.config.right_motor.x_offset_cm,
                                  editor.config.right_motor.y_offset_cm,
                                  SELECTION_RIGHT_WHEEL, wheel_click_rad,
                                  center_x, center_y);

    // Sensors (use sensor dimensions)
    float sensor_click_rad =
        fmaxf(SENSOR_WIDTH_CM / 2.0f * editor.view_scale, 10.0f);
    if (!selected)
      selected = check_and_select(mouse, editor.config.front_sensor.x_offset_cm,
                                  editor.config.front_sensor.y_offset_cm,
                                  SELECTION_FRONT_SENSOR, sensor_click_rad,
                                  center_x, center_y);
    if (!selected)
      selected = check_and_select(mouse, editor.config.right_sensor.x_offset_cm,
                                  editor.config.right_sensor.y_offset_cm,
                                  SELECTION_RIGHT_SENSOR, sensor_click_rad,
                                  center_x, center_y);

    // Arduino
    float arduino_click_rad =
        fmaxf(ARDUINO_WIDTH_CM / 2.0f * editor.view_scale, 10.0f);
    if (!selected)
      selected =
          check_and_select(mouse, editor.config.arduino.x_offset_cm,
                           editor.config.arduino.y_offset_cm, SELECTION_ARDUINO,
                           arduino_click_rad, center_x, center_y);

    // Driver (L298N)
    float driver_click_rad =
        fmaxf(L298N_SIZE_CM / 2.0f * editor.view_scale, 10.0f);
    if (!selected)
      selected =
          check_and_select(mouse, editor.config.driver.x_offset_cm,
                           editor.config.driver.y_offset_cm, SELECTION_DRIVER,
                           driver_click_rad, center_x, center_y);

    // Battery
    float battery_click_rad =
        fmaxf(BATTERY_WIDTH_CM / 2.0f * editor.view_scale, 10.0f);
    if (!selected)
      selected =
          check_and_select(mouse, editor.config.battery.x_offset_cm,
                           editor.config.battery.y_offset_cm, SELECTION_BATTERY,
                           battery_click_rad, center_x, center_y);

    if (!selected)
      editor.selection = SELECTION_NONE;
    editor.drag_start = mouse;
  }

  if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
    editor.is_dragging = false;
  }

  // Dragging logic (only in select tool mode)
  if (editor.robot_tool == TOOL_SELECT && editor.is_dragging &&
      editor.selection != SELECTION_NONE) {
    Vector2 delta_screen = {mouse.x - editor.drag_start.x,
                            mouse.y - editor.drag_start.y};
    Vector2 delta_world = {delta_screen.x / editor.view_scale,
                           delta_screen.y / editor.view_scale};

    float nx = editor.component_start_pos.x + delta_world.x;
    float ny = editor.component_start_pos.y + delta_world.y;

    switch (editor.selection) {
    case SELECTION_CASTER:
      editor.config.caster.x_offset_cm = nx;
      editor.config.caster.y_offset_cm = ny;
      break;
    case SELECTION_LEFT_WHEEL:
      editor.config.left_motor.x_offset_cm = nx;
      editor.config.left_motor.y_offset_cm = ny;
      break;
    case SELECTION_RIGHT_WHEEL:
      editor.config.right_motor.x_offset_cm = nx;
      editor.config.right_motor.y_offset_cm = ny;
      break;
    case SELECTION_FRONT_SENSOR:
      editor.config.front_sensor.x_offset_cm = nx;
      editor.config.front_sensor.y_offset_cm = ny;
      break;
    case SELECTION_RIGHT_SENSOR:
      editor.config.right_sensor.x_offset_cm = nx;
      editor.config.right_sensor.y_offset_cm = ny;
      break;
    case SELECTION_ARDUINO:
      editor.config.arduino.x_offset_cm = nx;
      editor.config.arduino.y_offset_cm = ny;
      break;
    case SELECTION_DRIVER:
      editor.config.driver.x_offset_cm = nx;
      editor.config.driver.y_offset_cm = ny;
      break;
    case SELECTION_BATTERY:
      editor.config.battery.x_offset_cm = nx;
      editor.config.battery.y_offset_cm = ny;
      break;
    default:
      break;
    }
    update_robot_from_config();
  }

  // Rotation (R key or rotate tool with click)
  bool do_rotate =
      IsKeyPressed(KEY_R) || (editor.robot_tool == TOOL_ROTATE &&
                              IsMouseButtonPressed(MOUSE_LEFT_BUTTON));
  if (do_rotate && editor.selection != SELECTION_NONE) {
    float diff = 15.0f;
    if (editor.selection == SELECTION_ARDUINO)
      editor.config.arduino.angle_deg += diff;
    if (editor.selection == SELECTION_DRIVER)
      editor.config.driver.angle_deg += diff;
    if (editor.selection == SELECTION_BATTERY)
      editor.config.battery.angle_deg += diff;
    if (editor.selection == SELECTION_FRONT_SENSOR)
      editor.config.front_sensor.angle_deg += diff;
    if (editor.selection == SELECTION_RIGHT_SENSOR)
      editor.config.right_sensor.angle_deg += diff;
    update_robot_from_config();
  }

  // Save
  if (IsKeyPressed(KEY_S)) {
    config_save_robot("robot_config.json", &editor.config);
  }
}

static void draw_robot_editor(int screenWidth, int screenHeight) {
  float center_x = screenWidth / 2.0f;
  float center_y = screenHeight / 2.0f;

  DrawLine(center_x, 0, center_x, screenHeight, (Color){60, 64, 70, 255});
  DrawLine(0, center_y, screenWidth, center_y, (Color){60, 64, 70, 255});

  render_robot_viz(&editor.local_robot, center_x, center_y, editor.view_scale,
                   true);

  // Draw Selection Arrow/Highlight
  if (editor.selection != SELECTION_NONE) {
    Vector2 pos = {0, 0};
    float rot = 0;
    bool has_rot = false;

    // Fetch pos and rot
    switch (editor.selection) {
    case SELECTION_ARDUINO:
      pos = editor_world_to_screen(editor.config.arduino.x_offset_cm,
                                   editor.config.arduino.y_offset_cm, center_x,
                                   center_y, editor.view_scale);
      rot = editor.config.arduino.angle_deg;
      has_rot = true;
      break;
    case SELECTION_DRIVER:
      pos = editor_world_to_screen(editor.config.driver.x_offset_cm,
                                   editor.config.driver.y_offset_cm, center_x,
                                   center_y, editor.view_scale);
      rot = editor.config.driver.angle_deg;
      has_rot = true;
      break;
    case SELECTION_BATTERY:
      pos = editor_world_to_screen(editor.config.battery.x_offset_cm,
                                   editor.config.battery.y_offset_cm, center_x,
                                   center_y, editor.view_scale);
      rot = editor.config.battery.angle_deg;
      has_rot = true;
      break;
    case SELECTION_FRONT_SENSOR:
      pos = editor_world_to_screen(editor.config.front_sensor.x_offset_cm,
                                   editor.config.front_sensor.y_offset_cm,
                                   center_x, center_y, editor.view_scale);
      rot = editor.config.front_sensor.angle_deg;
      has_rot = true;
      break;
    case SELECTION_RIGHT_SENSOR:
      pos = editor_world_to_screen(editor.config.right_sensor.x_offset_cm,
                                   editor.config.right_sensor.y_offset_cm,
                                   center_x, center_y, editor.view_scale);
      rot = editor.config.right_sensor.angle_deg;
      has_rot = true;
      break;
    case SELECTION_LEFT_WHEEL:
      pos = editor_world_to_screen(editor.config.left_motor.x_offset_cm,
                                   editor.config.left_motor.y_offset_cm,
                                   center_x, center_y, editor.view_scale);
      break;
    case SELECTION_RIGHT_WHEEL:
      pos = editor_world_to_screen(editor.config.right_motor.x_offset_cm,
                                   editor.config.right_motor.y_offset_cm,
                                   center_x, center_y, editor.view_scale);
      break;
    case SELECTION_CASTER:
      pos = editor_world_to_screen(editor.config.caster.x_offset_cm,
                                   editor.config.caster.y_offset_cm, center_x,
                                   center_y, editor.view_scale);
      break;
    default:
      break;
    }

    DrawCircleLines(pos.x, pos.y, 25.0f, RED);
    if (has_rot) {
      // Draw Arrow
      float rad = rot * DEG2RAD;
      Vector2 end = {pos.x + cosf(rad) * 30, pos.y + sinf(rad) * 30};
      DrawLineEx(pos, end, 2.0f, RED);
      DrawCircleV(end, 3.0f, RED);
    }
  }

  // Draw robot front direction arrow (green arrow pointing right = 0 degrees)
  Vector2 robot_center =
      editor_world_to_screen(0, 0, center_x, center_y, editor.view_scale);
  float arrow_len = 50.0f;
  Vector2 front_end = {robot_center.x + arrow_len, robot_center.y};
  DrawLineEx(robot_center, front_end, 3.0f, GREEN);
  DrawTriangle((Vector2){front_end.x + 10, front_end.y},
               (Vector2){front_end.x - 5, front_end.y - 8},
               (Vector2){front_end.x - 5, front_end.y + 8}, GREEN);
  DrawText("FRONT", front_end.x + 15, front_end.y - 8, 14, GREEN);

  // Toolbar UI
  DrawText("ROBOT EDITOR", 10, 10, 20, LIGHTGRAY);

  // Draw toolbar buttons
  const char *tool_names[] = {"[1] Pan", "[2] Select", "[3] Rotate"};
  int tool_x = 10;
  int tool_y = 40;
  for (int i = 0; i < 3; i++) {
    Color bg = (editor.robot_tool == i) ? (Color){100, 100, 255, 255}
                                        : (Color){60, 60, 80, 255};
    DrawRectangle(tool_x, tool_y, 90, 25, bg);
    DrawRectangleLines(tool_x, tool_y, 90, 25, LIGHTGRAY);
    DrawText(tool_names[i], tool_x + 5, tool_y + 5, 14, WHITE);
    tool_x += 100;
  }

  DrawText("[S] Save  [R] Rotate  [Right-Click Pan]  [ESC] Back", 10, 75, 16,
           GRAY);
}

// --- Maze Editor Mode ---

static void update_maze_editor(int screenWidth, int screenHeight, float dt) {
  (void)dt;
  Vector2 mouse = GetMousePosition();

  // Toolbar key handlers
  if (IsKeyPressed(KEY_ONE)) {
    editor.maze_tool = MAZE_TOOL_PAN;
  }
  if (IsKeyPressed(KEY_TWO)) {
    editor.maze_tool = MAZE_TOOL_EDIT;
  }
  if (IsKeyPressed(KEY_THREE)) {
    editor.maze_tool = MAZE_TOOL_START;
  }
  if (IsKeyPressed(KEY_FOUR)) {
    editor.maze_tool = MAZE_TOOL_END;
  }

  // Rotate robot when in start tool mode (R key)
  if (editor.maze_tool == MAZE_TOOL_START && IsKeyPressed(KEY_R)) {
    editor.maze.start_angle += 90.0f;
    if (editor.maze.start_angle >= 360.0f)
      editor.maze.start_angle -= 360.0f;
  }

  // Pan tool: right-click drag to pan view
  if (IsMouseButtonPressed(MOUSE_RIGHT_BUTTON) ||
      (editor.maze_tool == MAZE_TOOL_PAN &&
       IsMouseButtonPressed(MOUSE_LEFT_BUTTON))) {
    editor.is_panning = true;
    editor.drag_start = mouse;
  }
  if (IsMouseButtonReleased(MOUSE_RIGHT_BUTTON) ||
      IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
    editor.is_panning = false;
  }
  if (editor.is_panning) {
    Vector2 delta = {mouse.x - editor.drag_start.x,
                     mouse.y - editor.drag_start.y};
    editor.maze_view_offset_x += delta.x;
    editor.maze_view_offset_y += delta.y;
    editor.drag_start = mouse;
  }

  // Zoom with scroll wheel
  float scroll = GetMouseWheelMove();
  if (scroll != 0) {
    float old_scale = editor.maze_view_scale;
    editor.maze_view_scale *= (1.0f + scroll * 0.1f);
    if (editor.maze_view_scale < 10.0f)
      editor.maze_view_scale = 10.0f;
    if (editor.maze_view_scale > 100.0f)
      editor.maze_view_scale = 100.0f;

    // Zoom towards mouse position
    float scale_ratio = editor.maze_view_scale / old_scale;
    editor.maze_view_offset_x =
        mouse.x - (mouse.x - editor.maze_view_offset_x) * scale_ratio;
    editor.maze_view_offset_y =
        mouse.y - (mouse.y - editor.maze_view_offset_y) * scale_ratio;
  }

  // Input for filename (only when not using tools)
  int key = GetCharPressed();
  while (key > 0) {
    if ((key >= 32) && (key <= 125) && (editor.maze_filename_len < 63)) {
      editor.maze_filename[editor.maze_filename_len] = (char)key;
      editor.maze_filename[editor.maze_filename_len + 1] = '\0';
      editor.maze_filename_len++;
    }
    key = GetCharPressed();
  }
  if (IsKeyPressed(KEY_BACKSPACE)) {
    if (editor.maze_filename_len > 0) {
      editor.maze_filename_len--;
      editor.maze_filename[editor.maze_filename_len] = '\0';
    }
  }

  // Save
  if (IsKeyPressed(KEY_S) && IsKeyDown(KEY_LEFT_CONTROL)) {
    system("mkdir -p maze_presets");
    char path[128];
    snprintf(path, sizeof(path), "maze_presets/%s.json", editor.maze_filename);

    FILE *f = fopen(path, "w");
    if (f) {
      fprintf(
          f,
          "{\n  \"mode\": \"grid\",\n  \"width\": %d,\n  \"height\": %d,\n  "
          "\"cell_size_cm\": %.1f,\n  \"start_pos\": { \"x\": %d, \"y\": "
          "%d },\n  \"start_angle\": %.1f,\n  \"cells\": [\n",
          editor.maze.width, editor.maze.height, editor.maze.cell_size_cm,
          (int)(editor.maze.start_x / editor.maze.cell_size_cm),
          (int)(editor.maze.start_y / editor.maze.cell_size_cm),
          editor.maze.start_angle);
      for (int y = 0; y < editor.maze.height; y++) {
        fprintf(f, "    \"");
        for (int x = 0; x < editor.maze.width; x++) {
          int val = maze_get_cell(&editor.maze, x, y);
          if (val < 10)
            fprintf(f, "%d", val);
          else
            fprintf(f, "%c", 'A' + (val - 10));
        }
        fprintf(f, "\"%s\n", (y < editor.maze.height - 1) ? "," : "");
      }
      fprintf(f, "  ]\n}\n");
      fclose(f);
      printf("Saved maze to %s\n", path);
    }
  }

  // Tool actions with left click (except pan which is handled above)
  if (editor.maze_tool != MAZE_TOOL_PAN &&
      IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
    float offset_x = editor.maze_view_offset_x;
    float offset_y = editor.maze_view_offset_y;
    float scale = editor.maze_view_scale;

    float mx = (mouse.x - offset_x) / scale;
    float my = (mouse.y - offset_y) / scale;

    int cx = (int)floorf(mx);
    int cy = (int)floorf(my);

    if (cx >= 0 && cx < editor.maze.width && cy >= 0 &&
        cy < editor.maze.height) {

      if (editor.maze_tool == MAZE_TOOL_START) {
        // Set start position
        editor.maze.start_x = (cx + 0.5f) * editor.maze.cell_size_cm;
        editor.maze.start_y = (cy + 0.5f) * editor.maze.cell_size_cm;
      } else if (editor.maze_tool == MAZE_TOOL_END) {
        // Set end position
        editor.maze.exit_x = (cx + 0.5f) * editor.maze.cell_size_cm;
        editor.maze.exit_y = (cy + 0.5f) * editor.maze.cell_size_cm;
      } else if (editor.maze_tool == MAZE_TOOL_EDIT) {
        // Toggle walls
        float subx = mx - cx;
        float suby = my - cy;

        int mask = maze_get_cell(&editor.maze, cx, cy);

        bool is_top = (suby < subx) && (suby < 1.0f - subx);
        bool is_bot = (suby > subx) && (suby > 1.0f - subx);
        bool is_left = (suby > subx) && (suby < 1.0f - subx);
        bool is_right = (suby < subx) && (suby > 1.0f - subx);

        if (is_top) {
          mask ^= 0x01;
          if (cy > 0) {
            int nmask = maze_get_cell(&editor.maze, cx, cy - 1);
            nmask ^= 0x04;
            maze_set_cell(&editor.maze, cx, cy - 1, nmask);
          }
        } else if (is_right) {
          mask ^= 0x02;
          if (cx < editor.maze.width - 1) {
            int nmask = maze_get_cell(&editor.maze, cx + 1, cy);
            nmask ^= 0x08;
            maze_set_cell(&editor.maze, cx + 1, cy, nmask);
          }
        } else if (is_bot) {
          mask ^= 0x04;
          if (cy < editor.maze.height - 1) {
            int nmask = maze_get_cell(&editor.maze, cx, cy + 1);
            nmask ^= 0x01;
            maze_set_cell(&editor.maze, cx, cy + 1, nmask);
          }
        } else if (is_left) {
          mask ^= 0x08;
          if (cx > 0) {
            int nmask = maze_get_cell(&editor.maze, cx - 1, cy);
            nmask ^= 0x02;
            maze_set_cell(&editor.maze, cx - 1, cy, nmask);
          }
        } else {
          if (mask == 0)
            mask = 0x0F;
          else
            mask = 0;
        }

        maze_set_cell(&editor.maze, cx, cy, mask);
        maze_build_walls(&editor.maze);
      }
    }
  }
}

static void draw_maze_editor(int screenWidth, int screenHeight) {
  (void)screenHeight;

  // Toolbar UI
  DrawText("MAZE EDITOR", 10, 10, 20, LIGHTGRAY);

  const char *tool_names[] = {"[1] Pan", "[2] Edit", "[3] Start", "[4] End"};
  int tool_x = 10;
  int tool_y = 40;
  for (int i = 0; i < 4; i++) {
    Color bg = (editor.maze_tool == i) ? (Color){100, 100, 255, 255}
                                       : (Color){60, 60, 80, 255};
    DrawRectangle(tool_x, tool_y, 80, 25, bg);
    DrawRectangleLines(tool_x, tool_y, 80, 25, LIGHTGRAY);
    DrawText(tool_names[i], tool_x + 5, tool_y + 5, 14, WHITE);
    tool_x += 90;
  }

  DrawText(TextFormat("File: %s", editor.maze_filename), 400, 45, 16, WHITE);
  DrawText("[Ctrl+S] Save  [R] Rotate Robot  [Scroll] Zoom  [ESC] Back", 10, 75,
           14, GRAY);

  float offset_x = editor.maze_view_offset_x;
  float offset_y = editor.maze_view_offset_y;
  float scale = editor.maze_view_scale;

  // Draw Grid
  for (int y = 0; y < editor.maze.height; y++) {
    for (int x = 0; x < editor.maze.width; x++) {
      float px = offset_x + x * scale;
      float py = offset_y + y * scale;

      // Draw light grid background
      DrawRectangleLines(px, py, scale, scale, Fade(GRAY, 0.2f));

      int mask = maze_get_cell(&editor.maze, x, y);
      // N=1, E=2, S=4, W=8
      if (mask & 0x01)
        DrawLineEx((Vector2){px, py}, (Vector2){px + scale, py}, 2, WHITE);
      if (mask & 0x02)
        DrawLineEx((Vector2){px + scale, py}, (Vector2){px + scale, py + scale},
                   2, WHITE);
      if (mask & 0x04)
        DrawLineEx((Vector2){px, py + scale}, (Vector2){px + scale, py + scale},
                   2, WHITE);
      if (mask & 0x08)
        DrawLineEx((Vector2){px, py}, (Vector2){px, py + scale}, 2, WHITE);
    }
  }

  // Draw End Point marker
  float end_px =
      offset_x + (editor.maze.exit_x / editor.maze.cell_size_cm) * scale;
  float end_py =
      offset_y + (editor.maze.exit_y / editor.maze.cell_size_cm) * scale;
  DrawCircleV((Vector2){end_px, end_py}, scale * 0.3f, Fade(RED, 0.5f));
  DrawText("END", end_px - 12, end_py - 6, 12, RED);

  // Draw Start Point with robot orientation
  float start_px =
      offset_x + (editor.maze.start_x / editor.maze.cell_size_cm) * scale;
  float start_py =
      offset_y + (editor.maze.start_y / editor.maze.cell_size_cm) * scale;

  // Draw robot representation
  float robot_size = scale * 0.4f;
  DrawCircleV((Vector2){start_px, start_py}, robot_size, Fade(GREEN, 0.5f));

  // Draw direction arrow
  float angle_rad = editor.maze.start_angle * DEG2RAD;
  float arrow_len = robot_size * 1.5f;
  Vector2 arrow_end = {start_px + cosf(angle_rad) * arrow_len,
                       start_py + sinf(angle_rad) * arrow_len};
  DrawLineEx((Vector2){start_px, start_py}, arrow_end, 3.0f, GREEN);

  // Arrowhead
  float head_angle = 2.5f;
  float head_len = 8.0f;
  Vector2 head1 = {arrow_end.x - cosf(angle_rad - head_angle) * head_len,
                   arrow_end.y - sinf(angle_rad - head_angle) * head_len};
  Vector2 head2 = {arrow_end.x - cosf(angle_rad + head_angle) * head_len,
                   arrow_end.y - sinf(angle_rad + head_angle) * head_len};
  DrawTriangle(arrow_end, head2, head1, GREEN);

  DrawText("START", start_px - 18, start_py + robot_size + 5, 12, GREEN);

  // Show current tool tip
  const char *tips[] = {"Right-click drag or left-click drag to pan",
                        "Click cell edges to toggle walls",
                        "Click to set start point, R to rotate",
                        "Click to set end point"};
  DrawText(tips[editor.maze_tool], 10, screenHeight - 30, 14, LIGHTGRAY);
}

// --- Maze Setup Dialog ---

static void update_maze_setup(int screenWidth, int screenHeight) {
  (void)screenWidth;
  (void)screenHeight;

  // Handle number input
  int key = GetCharPressed();
  while (key > 0) {
    if ((key >= '0') && (key <= '9') && (editor.setup_input_len < 15)) {
      editor.setup_input[editor.setup_input_len] = (char)key;
      editor.setup_input[editor.setup_input_len + 1] = '\0';
      editor.setup_input_len++;
    }
    key = GetCharPressed();
  }

  if (IsKeyPressed(KEY_BACKSPACE) && editor.setup_input_len > 0) {
    editor.setup_input_len--;
    editor.setup_input[editor.setup_input_len] = '\0';
  }

  // Tab to switch fields
  if (IsKeyPressed(KEY_TAB)) {
    // Save current field value
    int val = atoi(editor.setup_input);
    if (val < 1)
      val = 1;
    if (editor.setup_active_field == 0) {
      editor.setup_cell_size_cm = val;
    } else if (editor.setup_active_field == 1) {
      editor.setup_grid_width = val;
    } else if (editor.setup_active_field == 2) {
      editor.setup_grid_height = val;
    }

    // Move to next field
    editor.setup_active_field = (editor.setup_active_field + 1) % 3;

    // Load current field value
    int current_val = 0;
    if (editor.setup_active_field == 0)
      current_val = editor.setup_cell_size_cm;
    else if (editor.setup_active_field == 1)
      current_val = editor.setup_grid_width;
    else if (editor.setup_active_field == 2)
      current_val = editor.setup_grid_height;

    snprintf(editor.setup_input, sizeof(editor.setup_input), "%d", current_val);
    editor.setup_input_len = strlen(editor.setup_input);
  }

  // Enter to confirm
  if (IsKeyPressed(KEY_ENTER)) {
    // Save last field
    int val = atoi(editor.setup_input);
    if (val < 1)
      val = 1;
    if (editor.setup_active_field == 0)
      editor.setup_cell_size_cm = val;
    else if (editor.setup_active_field == 1)
      editor.setup_grid_width = val;
    else if (editor.setup_active_field == 2)
      editor.setup_grid_height = val;

    // Clamp values
    if (editor.setup_cell_size_cm < 5)
      editor.setup_cell_size_cm = 5;
    if (editor.setup_cell_size_cm > 100)
      editor.setup_cell_size_cm = 100;
    if (editor.setup_grid_width < 2)
      editor.setup_grid_width = 2;
    if (editor.setup_grid_width > 50)
      editor.setup_grid_width = 50;
    if (editor.setup_grid_height < 2)
      editor.setup_grid_height = 2;
    if (editor.setup_grid_height > 50)
      editor.setup_grid_height = 50;

    // Free old maze and create new one
    maze_free(&editor.maze);
    maze_init(&editor.maze, editor.setup_grid_width, editor.setup_grid_height,
              (float)editor.setup_cell_size_cm);

    // Set default start/end
    editor.maze.start_x = editor.maze.cell_size_cm * 0.5f;
    editor.maze.start_y = editor.maze.cell_size_cm * 0.5f;
    editor.maze.start_angle = 0.0f;
    editor.maze.exit_x = (editor.maze.width - 0.5f) * editor.maze.cell_size_cm;
    editor.maze.exit_y = (editor.maze.height - 0.5f) * editor.maze.cell_size_cm;

    // Initialize view
    editor.maze_view_offset_x = 50.0f;
    editor.maze_view_offset_y = 100.0f;
    editor.maze_view_scale = 30.0f;

    // Switch to editor
    editor.mode = MODE_MAZE_EDITOR;
  }
}

static void draw_maze_setup(int screenWidth, int screenHeight) {
  float center_x = screenWidth / 2.0f;
  float center_y = screenHeight / 2.0f;

  DrawText("NEW MAZE SETUP",
           (int)(center_x - MeasureText("NEW MAZE SETUP", 30) / 2.0f),
           (int)(center_y - 150), 30, WHITE);

  const char *labels[] = {"Cell Size (cm):", "Grid Width:", "Grid Height:"};
  int values[] = {editor.setup_cell_size_cm, editor.setup_grid_width,
                  editor.setup_grid_height};

  for (int i = 0; i < 3; i++) {
    float y = center_y - 50 + i * 50;
    Color bg = (editor.setup_active_field == i) ? (Color){60, 80, 120, 255}
                                                : (Color){40, 44, 50, 255};

    DrawText(labels[i], (int)(center_x - 150), (int)y, 20, LIGHTGRAY);

    Rectangle input_box = {center_x + 20, y - 5, 100, 30};
    DrawRectangleRec(input_box, bg);
    DrawRectangleLinesEx(input_box, 2, LIGHTGRAY);

    if (editor.setup_active_field == i) {
      DrawText(editor.setup_input, (int)(input_box.x + 10), (int)(y + 2), 20,
               WHITE);
      // Cursor blink
      if (((int)(GetTime() * 2) % 2) == 0) {
        int text_w = MeasureText(editor.setup_input, 20);
        DrawLine((int)(input_box.x + 10 + text_w), (int)(y + 2),
                 (int)(input_box.x + 10 + text_w), (int)(y + 22), WHITE);
      }
    } else {
      DrawText(TextFormat("%d", values[i]), (int)(input_box.x + 10),
               (int)(y + 2), 20, GRAY);
    }
  }

  DrawText(
      "[TAB] Next Field  [ENTER] Create  [ESC] Back",
      (int)(center_x -
            MeasureText("[TAB] Next Field  [ENTER] Create  [ESC] Back", 16) /
                2.0f),
      (int)(center_y + 120), 16, GRAY);
}

// --- Main ---

int main(void) {
  const int screenWidth = 1000;
  const int screenHeight = 800;

  InitWindow(screenWidth, screenHeight, "Robot & Maze Editor");
  SetTargetFPS(60);

  // Load Configs
  if (!config_load_robot("robot_config.json", &editor.config)) {
    config_get_default_robot(&editor.config);
  }
  maze_load_custom(&editor.maze, "maze_config.json");

  // Init State
  editor.view_scale = 15.0f;
  editor.mode = MODE_MENU;
  update_robot_from_config();
  render_init(screenWidth, screenHeight, "Editor"); // Init assets

  // Default filename
  strcpy(editor.maze_filename, "custom_maze");
  editor.maze_filename_len = strlen(editor.maze_filename);

  while (!WindowShouldClose()) {
    if (IsKeyPressed(KEY_ESCAPE)) {
      if (editor.mode == MODE_MENU)
        break;
      else
        editor.mode = MODE_MENU;
    }

    BeginDrawing();
    ClearBackground((Color){20, 24, 30, 255});

    switch (editor.mode) {
    case MODE_MENU:
      draw_menu(screenWidth, screenHeight);
      break;
    case MODE_ROBOT_EDITOR:
      update_robot_editor(screenWidth, screenHeight);
      draw_robot_editor(screenWidth, screenHeight);
      break;
    case MODE_MAZE_SETUP:
      update_maze_setup(screenWidth, screenHeight);
      draw_maze_setup(screenWidth, screenHeight);
      break;
    case MODE_MAZE_EDITOR:
      update_maze_editor(screenWidth, screenHeight, GetFrameTime());
      draw_maze_editor(screenWidth, screenHeight);
      break;
    }

    EndDrawing();
  }

  maze_free(&editor.maze);
  // render_cleanup(); // Assuming safe to call
  CloseWindow();
  return 0;
}
