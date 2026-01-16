#include "config_loader.h"
#include "motors.h"
#include "physics.h"
#include "raylib.h"
#include "render.h"

// =============================================================================
// EDITOR STATE
// =============================================================================
typedef enum {
  SELECTION_NONE,
  SELECTION_BODY,
  SELECTION_LEFT_WHEEL,
  SELECTION_RIGHT_WHEEL,
  SELECTION_FRONT_SENSOR,
  SELECTION_RIGHT_SENSOR,
  SELECTION_CASTER
} SelectionType;

typedef struct {
  RobotConfig config;
  RobotState local_robot; // For rendering

  SelectionType selection;
  Vector2 drag_start;
  Vector2 component_start_pos;
  bool is_dragging;

  float view_scale;
  float view_offset_x;
  float view_offset_y;
} EditorState;

static EditorState editor;

// =============================================================================
// UTILS
// =============================================================================
static void update_robot_from_config(void) {
  // Sync local_robot with config for rendering
  editor.local_robot.body_width_cm = editor.config.body_width_cm;
  editor.local_robot.body_length_cm = editor.config.body_length_cm;
  editor.local_robot.angle =
      0; // Always face right/up in editor (0 radians = right)
  editor.local_robot.x = 0;
  editor.local_robot.y = 0;
  editor.local_robot.color_r = editor.config.color_r;
  editor.local_robot.color_g = editor.config.color_g;
  editor.local_robot.color_b = editor.config.color_b;

  // Motors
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

  // Sensors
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

  // Caster
  editor.local_robot.caster_x_offset_cm = editor.config.caster.x_offset_cm;
  editor.local_robot.caster_y_offset_cm = editor.config.caster.y_offset_cm;
}

static Vector2 screen_to_world_offset(Vector2 screen, float center_x,
                                      float center_y, float scale) {
  return (Vector2){
      (screen.x - center_x) / scale,
      (screen.y - center_y) / scale // No Y flip
  };
}

static Vector2 world_offset_to_screen(float x, float y, float center_x,
                                      float center_y, float scale) {
  return (Vector2){
      center_x + x * scale,
      center_y + y * scale // No Y flip
  };
}

// =============================================================================
// MAIN LOOP
// =============================================================================
int main(void) {
  const int screenWidth = 1000;
  const int screenHeight = 800;

  InitWindow(screenWidth, screenHeight, "Robot Editor");
  SetTargetFPS(60);

  // Load config
  if (!config_load_robot("robot_config.json", &editor.config)) {
    config_get_default_robot(&editor.config);
  }

  editor.view_scale = 15.0f; // Pixels per cm
  update_robot_from_config();

  while (!WindowShouldClose()) {
    float center_x = screenWidth / 2.0f;
    float center_y = screenHeight / 2.0f;
    Vector2 mouse = GetMousePosition();

    // Input Handling
    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
      // Check collisions (primitive)
      float click_radius = 15.0f;

      // Check Sensors
      Vector2 fs_pos =
          world_offset_to_screen(editor.config.front_sensor.x_offset_cm,
                                 editor.config.front_sensor.y_offset_cm,
                                 center_x, center_y, editor.view_scale);
      if (CheckCollisionPointCircle(mouse, fs_pos, click_radius)) {
        editor.selection = SELECTION_FRONT_SENSOR;
        editor.is_dragging = true;
        editor.component_start_pos =
            (Vector2){editor.config.front_sensor.x_offset_cm,
                      editor.config.front_sensor.y_offset_cm};
      } else {
        Vector2 rs_pos =
            world_offset_to_screen(editor.config.right_sensor.x_offset_cm,
                                   editor.config.right_sensor.y_offset_cm,
                                   center_x, center_y, editor.view_scale);
        if (CheckCollisionPointCircle(mouse, rs_pos, click_radius)) {
          editor.selection = SELECTION_RIGHT_SENSOR;
          editor.is_dragging = true;
          editor.component_start_pos =
              (Vector2){editor.config.right_sensor.x_offset_cm,
                        editor.config.right_sensor.y_offset_cm};
        } else {
          // Check Wheels
          Vector2 lw_pos =
              world_offset_to_screen(editor.config.left_motor.x_offset_cm,
                                     editor.config.left_motor.y_offset_cm,
                                     center_x, center_y, editor.view_scale);
          if (CheckCollisionPointCircle(mouse, lw_pos, click_radius)) {
            editor.selection = SELECTION_LEFT_WHEEL;
            editor.is_dragging = true;
            editor.component_start_pos =
                (Vector2){editor.config.left_motor.x_offset_cm,
                          editor.config.left_motor.y_offset_cm};
          } else {
            Vector2 rw_pos =
                world_offset_to_screen(editor.config.right_motor.x_offset_cm,
                                       editor.config.right_motor.y_offset_cm,
                                       center_x, center_y, editor.view_scale);
            if (CheckCollisionPointCircle(mouse, rw_pos, click_radius)) {
              editor.selection = SELECTION_RIGHT_WHEEL;
              editor.is_dragging = true;
              editor.component_start_pos =
                  (Vector2){editor.config.right_motor.x_offset_cm,
                            editor.config.right_motor.y_offset_cm};
            } else {
              // Check Caster
              Vector2 c_pos =
                  world_offset_to_screen(editor.config.caster.x_offset_cm,
                                         editor.config.caster.y_offset_cm,
                                         center_x, center_y, editor.view_scale);
              if (CheckCollisionPointCircle(mouse, c_pos, click_radius)) {
                editor.selection = SELECTION_CASTER;
                editor.is_dragging = true;
                editor.component_start_pos =
                    (Vector2){editor.config.caster.x_offset_cm,
                              editor.config.caster.y_offset_cm};
              } else {
                editor.selection = SELECTION_NONE;
              }
            }
          }
        }
      }
      editor.drag_start = mouse;
    }

    if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
      editor.is_dragging = false;
    }

    if (editor.is_dragging && editor.selection != SELECTION_NONE) {
      Vector2 delta_screen = {mouse.x - editor.drag_start.x,
                              mouse.y - editor.drag_start.y};
      Vector2 delta_world = {delta_screen.x / editor.view_scale,
                             delta_screen.y / editor.view_scale}; // No Y flip

      switch (editor.selection) {
      case SELECTION_FRONT_SENSOR:
        editor.config.front_sensor.x_offset_cm =
            editor.component_start_pos.x + delta_world.x;
        editor.config.front_sensor.y_offset_cm =
            editor.component_start_pos.y + delta_world.y;
        break;
      case SELECTION_RIGHT_SENSOR:
        editor.config.right_sensor.x_offset_cm =
            editor.component_start_pos.x + delta_world.x;
        editor.config.right_sensor.y_offset_cm =
            editor.component_start_pos.y + delta_world.y;
        break;
      case SELECTION_LEFT_WHEEL:
        editor.config.left_motor.x_offset_cm =
            editor.component_start_pos.x + delta_world.x;
        editor.config.left_motor.y_offset_cm =
            editor.component_start_pos.y + delta_world.y;
        break;
      case SELECTION_RIGHT_WHEEL:
        editor.config.right_motor.x_offset_cm =
            editor.component_start_pos.x + delta_world.x;
        editor.config.right_motor.y_offset_cm =
            editor.component_start_pos.y + delta_world.y;
        break;
      case SELECTION_CASTER:
        editor.config.caster.x_offset_cm =
            editor.component_start_pos.x + delta_world.x;
        editor.config.caster.y_offset_cm =
            editor.component_start_pos.y + delta_world.y;
        break;
      default:
        break;
      }
      update_robot_from_config();
    }

    // Save
    if (IsKeyPressed(KEY_S)) {
      config_save_robot("robot_config.json", &editor.config);
    }

    // Rotate Selection
    if (IsKeyPressed(KEY_R) && editor.selection != SELECTION_NONE) {
      switch (editor.selection) {
      case SELECTION_FRONT_SENSOR:
        editor.config.front_sensor.angle_deg += 15;
        if (editor.config.front_sensor.angle_deg >= 360)
          editor.config.front_sensor.angle_deg -= 360;
        break;
      case SELECTION_RIGHT_SENSOR:
        editor.config.right_sensor.angle_deg += 15;
        if (editor.config.right_sensor.angle_deg >= 360)
          editor.config.right_sensor.angle_deg -= 360;
        break;
      default:
        break;
      }
      update_robot_from_config();
    }

    BeginDrawing();
    ClearBackground((Color){20, 24, 30, 255}); // Dark background

    // Grid
    DrawLine(center_x, 0, center_x, screenHeight, (Color){60, 64, 70, 255});
    DrawLine(0, center_y, screenWidth, center_y, (Color){60, 64, 70, 255});

    // Render Robot
    render_robot_viz(&editor.local_robot, center_x, center_y, editor.view_scale,
                     true);

    // Highlight Selection
    if (editor.selection != SELECTION_NONE) {
      Vector2 sel_pos = {0, 0};
      switch (editor.selection) {
      case SELECTION_FRONT_SENSOR:
        sel_pos = world_offset_to_screen(editor.config.front_sensor.x_offset_cm,
                                         editor.config.front_sensor.y_offset_cm,
                                         center_x, center_y, editor.view_scale);
        break;
      case SELECTION_RIGHT_SENSOR:
        sel_pos = world_offset_to_screen(editor.config.right_sensor.x_offset_cm,
                                         editor.config.right_sensor.y_offset_cm,
                                         center_x, center_y, editor.view_scale);
        break;
      case SELECTION_LEFT_WHEEL:
        sel_pos = world_offset_to_screen(editor.config.left_motor.x_offset_cm,
                                         editor.config.left_motor.y_offset_cm,
                                         center_x, center_y, editor.view_scale);
        break;
      case SELECTION_RIGHT_WHEEL:
        sel_pos = world_offset_to_screen(editor.config.right_motor.x_offset_cm,
                                         editor.config.right_motor.y_offset_cm,
                                         center_x, center_y, editor.view_scale);
        break;
      case SELECTION_CASTER:
        sel_pos = world_offset_to_screen(editor.config.caster.x_offset_cm,
                                         editor.config.caster.y_offset_cm,
                                         center_x, center_y, editor.view_scale);
        break;
      default:
        break;
      }
      DrawCircleLines((int)sel_pos.x, (int)sel_pos.y, 20.0f, RED);
    }

    DrawText("ROBOT EDITOR", 10, 10, 20, LIGHTGRAY);
    DrawText("Click and Drag to move components", 10, 40, 16, GRAY);
    DrawText("Press [S] to Save to robot_config.json", 10, 60, 16, GRAY);
    DrawText("Press [R] to Rotate Selected 15deg", 10, 80, 16, GRAY);

    if (editor.selection != SELECTION_NONE) {
      const char *sel_name = "Unknown";
      Vector2 pos = {0, 0};
      switch (editor.selection) {
      case SELECTION_FRONT_SENSOR:
        sel_name = "Front Sensor";
        pos = (Vector2){editor.config.front_sensor.x_offset_cm,
                        editor.config.front_sensor.y_offset_cm};
        break;
      case SELECTION_RIGHT_SENSOR:
        sel_name = "Right Sensor";
        pos = (Vector2){editor.config.right_sensor.x_offset_cm,
                        editor.config.right_sensor.y_offset_cm};
        break;
      case SELECTION_LEFT_WHEEL:
        sel_name = "Left Wheel";
        pos = (Vector2){editor.config.left_motor.x_offset_cm,
                        editor.config.left_motor.y_offset_cm};
        break;
      case SELECTION_RIGHT_WHEEL:
        sel_name = "Right Wheel";
        pos = (Vector2){editor.config.right_motor.x_offset_cm,
                        editor.config.right_motor.y_offset_cm};
        break;
      case SELECTION_CASTER:
        sel_name = "Caster Wheel";
        pos = (Vector2){editor.config.caster.x_offset_cm,
                        editor.config.caster.y_offset_cm};
        break;
      default:
        break;
      }
      DrawText(TextFormat("Selected: %s", sel_name), 10, 110, 20, MAROON);
      DrawText(TextFormat("Pos: (%.2f, %.2f) cm", pos.x, pos.y), 10, 135, 20,
               WHITE);
    }

    EndDrawing();
  }

  CloseWindow();
  return 0;
}
