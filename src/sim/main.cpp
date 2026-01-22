/**
 * main.cpp - The Game Manager (Wow that was really cool)
 *
 * Orchestrates the chaos:
 * - Physics: 1000Hz (Calculated by drinking milk)
 * - Brain: 50Hz (Small brain time)
 * - Render: 60Hz (If you have a potato PC, sorry)
 *
 * Cool stuff:
 * - Hot-reloading: change code without restarting (magic)
 * - Cross-platform: Works on Windows (ew) and Linux (yay)
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "../core/battery.h"
#include "../core/config.h"
#include "../core/maze.h"
#include "../core/motors.h"
#include "../core/physics.h"
#include "../core/sensors.h"
#include "../firmware/brain.h"
#include "../firmware/brain_plugin.h"
#include "../hal/arduino_hal.h"
#include "../utils/config_loader.h"
#include "render.h"

// ============================================================================
// Simulation State (aka "The Global Blob of variables")
// ============================================================================

struct SimulationState {
  RobotState robot;
  Maze maze;
  BatteryState battery;
  RenderOptions render_opts;
  SensorVisualization front_sensor_viz;
  SensorVisualization right_sensor_viz;

  RobotConfig robot_config;
  BrainPlugin brain_plugin;

  float sim_time;
  float physics_accumulator;
  float brain_accumulator;
  bool paused;
  bool running;
  bool use_plugin;

  // Source file path for hot-reload
  char brain_source_path[512];
};

static SimulationState sim;

// ============================================================================
// Forward Declarations
// ============================================================================

static void init_robot(const RobotConfig *cfg);
static void init_simulation(bool use_plugin);
static void reset_simulation(void);
static void update_sensors(void);
static void physics_loop(float dt);
static void brain_loop(void);
static void handle_hot_reload(void);

// ============================================================================
// Sensor Measurement Callback
// ============================================================================
// This callback is invoked by pulseIn() to get FRESH sensor readings.
// Without this, brain.c's blocking while loops would freeze the sim because
// sensors only update in physics_loop which can't run while brain is blocked.
//
// The magic: We also run physics steps for any accumulated delay time.
// When brain.c calls delay(50), it sets brain_blocked and block_remaining_us.
// Before measuring sensors, we "fast-forward" physics by that amount.
// This means the robot actually MOVES during the delay, just like real life.

static uint32_t sensor_measure_callback(int echo_pin, void *context) {
  (void)context; // We use global sim state, fight me

  // If there's pending delay time, run physics to advance the simulation
  // This is what makes the robot actually move during brain.c's while loops
  uint32_t block_time = hal_get_block_time_us();
  if (block_time > 0) {
    float dt = block_time / 1000000.0f; // Convert to seconds

    // Run physics in small steps (1ms each) for stability
    while (dt > 0) {
      float step = (dt > PHYSICS_DT) ? PHYSICS_DT : dt;
      hal_update_time(step);
      physics_step(&sim.robot, &sim.maze, &sim.battery, step);
      sim.sim_time += step;
      dt -= step;
    }

    // Clear the block since we just simulated all that time
    hal_advance_block_time(block_time / 1000000.0f);
  }

  // Now measure sensor distance with the updated robot position
  if (echo_pin == sim.robot.front_sensor.echo_pin) {
    float distance = sensor_measure_distance(
        &sim.robot.front_sensor, &sim.robot, &sim.maze, &sim.front_sensor_viz);
    return sensor_distance_to_echo_us(distance);
  } else if (echo_pin == sim.robot.right_sensor.echo_pin) {
    float distance = sensor_measure_distance(
        &sim.robot.right_sensor, &sim.robot, &sim.maze, &sim.right_sensor_viz);
    return sensor_distance_to_echo_us(distance);
  }

  // Unknown pin, return 0 (timeout)
  return 0;
}

static void init_robot(const RobotConfig *cfg) {
  physics_init(&sim.robot, sim.maze.start_x, sim.maze.start_y,
               sim.maze.start_angle);

  sim.robot.mass_grams = cfg->mass_grams;
  sim.robot.body_width_cm = cfg->body_width_cm;
  sim.robot.body_length_cm = cfg->body_length_cm;
  sim.robot.color_r = cfg->color_r;
  sim.robot.color_g = cfg->color_g;
  sim.robot.color_b = cfg->color_b;

  motor_init(&sim.robot.left_motor, &cfg->left_motor);
  motor_init(&sim.robot.right_motor, &cfg->right_motor);

  sensor_init(&sim.robot.front_sensor, cfg->front_sensor.x_offset_cm,
              cfg->front_sensor.y_offset_cm, cfg->front_sensor.angle_deg,
              cfg->front_sensor.trig_pin, cfg->front_sensor.echo_pin);

  sensor_init(&sim.robot.right_sensor, cfg->right_sensor.x_offset_cm,
              cfg->right_sensor.y_offset_cm, cfg->right_sensor.angle_deg,
              cfg->right_sensor.trig_pin, cfg->right_sensor.echo_pin);

  sim.robot.caster_x_offset_cm = cfg->caster.x_offset_cm;
  sim.robot.caster_y_offset_cm = cfg->caster.y_offset_cm;
  sim.robot.caster_friction = cfg->caster.friction;
  sim.robot.caster_rotation_resistance = CASTER_ROTATION_RESIST;

  printf("Motor efficiencies: Left=%.2f%%, Right=%.2f%%\n",
         sim.robot.left_motor.efficiency * 100.0f,
         sim.robot.right_motor.efficiency * 100.0f);
}

// ============================================================================
// Sim Setup (Loading screen...)
// ============================================================================

static void init_simulation(bool use_plugin) {
  sim.use_plugin = use_plugin;

  // Set brain source path
  std::strncpy(sim.brain_source_path, "src/firmware/brain.c",
               sizeof(sim.brain_source_path) - 1);

  // Load robot configuration
  if (!config_load_robot("robot_config.json", &sim.robot_config)) {
    printf("Failed to load robot_config.json, using defaults.\n");
    config_get_default_robot(&sim.robot_config);
  }

  // Initialize HAL
  hal_init();

  // Register sensor callback so pulseIn() can get fresh readings
  // This makes brain.c's blocking while loops work properly
  hal_register_sensor_callback(sensor_measure_callback, nullptr);

  // Map motor pins based on driver type
  if (sim.robot_config.left_motor.driver_type == DRIVER_L298N) {
    hal_map_pin(sim.robot_config.left_motor.pwm_pin, COMPONENT_MOTOR_PWM, 0);
    hal_map_pin(sim.robot_config.left_motor.in1_pin, COMPONENT_MOTOR_IN1, 0);
    hal_map_pin(sim.robot_config.left_motor.in2_pin, COMPONENT_MOTOR_IN2, 0);
    printf("Left motor: L298N mode (ENA=%d, IN1=%d, IN2=%d)\n",
           sim.robot_config.left_motor.pwm_pin,
           sim.robot_config.left_motor.in1_pin,
           sim.robot_config.left_motor.in2_pin);
  } else {
    hal_map_pin(sim.robot_config.left_motor.pwm_pin, COMPONENT_MOTOR_PWM, 0);
    hal_map_pin(sim.robot_config.left_motor.dir_pin, COMPONENT_MOTOR_DIR, 0);
  }

  if (sim.robot_config.right_motor.driver_type == DRIVER_L298N) {
    hal_map_pin(sim.robot_config.right_motor.pwm_pin, COMPONENT_MOTOR_PWM, 1);
    hal_map_pin(sim.robot_config.right_motor.in1_pin, COMPONENT_MOTOR_IN1, 1);
    hal_map_pin(sim.robot_config.right_motor.in2_pin, COMPONENT_MOTOR_IN2, 1);
    printf("Right motor: L298N mode (ENB=%d, IN3=%d, IN4=%d)\n",
           sim.robot_config.right_motor.pwm_pin,
           sim.robot_config.right_motor.in1_pin,
           sim.robot_config.right_motor.in2_pin);
  } else {
    hal_map_pin(sim.robot_config.right_motor.pwm_pin, COMPONENT_MOTOR_PWM, 1);
    hal_map_pin(sim.robot_config.right_motor.dir_pin, COMPONENT_MOTOR_DIR, 1);
  }

  // Map sensor pins
  hal_map_pin(sim.robot_config.front_sensor.trig_pin, COMPONENT_SENSOR_TRIG, 0);
  hal_map_pin(sim.robot_config.front_sensor.echo_pin, COMPONENT_SENSOR_ECHO, 0);
  hal_map_pin(sim.robot_config.right_sensor.trig_pin, COMPONENT_SENSOR_TRIG, 1);
  hal_map_pin(sim.robot_config.right_sensor.echo_pin, COMPONENT_SENSOR_ECHO, 1);

  // Initialize maze
  maze_init(&sim.maze, 16, 16, 18.0f);
  maze_load_custom(&sim.maze, "maze_config.json");

  // Initialize battery
  battery_init(&sim.battery, BATTERY_CAPACITY_MAH, BATTERY_VOLTAGE_FULL);

  // Initialize robot
  init_robot(&sim.robot_config);

  // Initialize render options
  sim.render_opts.show_sensor_rays = true;
  sim.render_opts.show_minimap = true;
  sim.render_opts.show_debug_info = true;
  sim.render_opts.show_3d_view = false;
  sim.render_opts.show_wall_hits = true;
  sim.render_opts.show_full_map = false;

  // Initialize timing
  sim.sim_time = 0.0f;
  sim.physics_accumulator = 0.0f;
  sim.brain_accumulator = 0.0f;
  sim.paused = false;
  sim.running = true;

  // Initialize brain plugin system
  brain_plugin_init(&sim.brain_plugin);

  if (use_plugin) {
    printf("\n=== Plugin Mode ===\n");
    printf("Compiling brain from: %s\n", sim.brain_source_path);

    if (brain_plugin_hot_reload(&sim.brain_plugin, sim.brain_source_path)) {
      printf("Brain plugin loaded successfully!\n");
      brain_plugin_call_setup(&sim.brain_plugin);
    } else {
      printf("Failed to load brain plugin: %s\n", brain_plugin_get_error());
      printf("Falling back to built-in brain.\n");
      sim.use_plugin = false;
      setup();
    }
  } else {
    // Use built-in brain (statically linked)
    setup();
  }
}

// ============================================================================
// Simulation Reset
// ============================================================================

static void reset_simulation(void) {
  maze_free(&sim.maze);
  maze_init(&sim.maze, 8, 8, 18.0f);
  maze_generate_random(&sim.maze, 0);

  battery_reset(&sim.battery);

  hal_init();
  hal_register_sensor_callback(sensor_measure_callback, nullptr);

  // Re-map pins based on current config
  if (sim.robot_config.left_motor.driver_type == DRIVER_L298N) {
    hal_map_pin(sim.robot_config.left_motor.pwm_pin, COMPONENT_MOTOR_PWM, 0);
    hal_map_pin(sim.robot_config.left_motor.in1_pin, COMPONENT_MOTOR_IN1, 0);
    hal_map_pin(sim.robot_config.left_motor.in2_pin, COMPONENT_MOTOR_IN2, 0);
  } else {
    hal_map_pin(sim.robot_config.left_motor.pwm_pin, COMPONENT_MOTOR_PWM, 0);
    hal_map_pin(sim.robot_config.left_motor.dir_pin, COMPONENT_MOTOR_DIR, 0);
  }

  if (sim.robot_config.right_motor.driver_type == DRIVER_L298N) {
    hal_map_pin(sim.robot_config.right_motor.pwm_pin, COMPONENT_MOTOR_PWM, 1);
    hal_map_pin(sim.robot_config.right_motor.in1_pin, COMPONENT_MOTOR_IN1, 1);
    hal_map_pin(sim.robot_config.right_motor.in2_pin, COMPONENT_MOTOR_IN2, 1);
  } else {
    hal_map_pin(sim.robot_config.right_motor.pwm_pin, COMPONENT_MOTOR_PWM, 1);
    hal_map_pin(sim.robot_config.right_motor.dir_pin, COMPONENT_MOTOR_DIR, 1);
  }

  hal_map_pin(sim.robot_config.front_sensor.trig_pin, COMPONENT_SENSOR_TRIG, 0);
  hal_map_pin(sim.robot_config.front_sensor.echo_pin, COMPONENT_SENSOR_ECHO, 0);
  hal_map_pin(sim.robot_config.right_sensor.trig_pin, COMPONENT_SENSOR_TRIG, 1);
  hal_map_pin(sim.robot_config.right_sensor.echo_pin, COMPONENT_SENSOR_ECHO, 1);

  init_robot(&sim.robot_config);

  sim.sim_time = 0.0f;
  sim.physics_accumulator = 0.0f;
  sim.brain_accumulator = 0.0f;
  sim.paused = false;

  if (sim.use_plugin) {
    brain_plugin_call_setup(&sim.brain_plugin);
  } else {
    setup();
  }

  printf("Simulation reset!\n");
}

// ============================================================================
// Hot Reload Handler (Coding live? You brave soul.)
// ============================================================================

static void handle_hot_reload(void) {
  if (!sim.use_plugin) {
    printf("Hot reload not available in built-in mode.\n");
    printf("Restart with --plugin flag to enable hot reload.\n");
    return;
  }

  printf("\n=== Hot Reload Triggered ===\n");

  // Reset robot position before reload
  physics_init(&sim.robot, sim.maze.start_x, sim.maze.start_y,
               sim.maze.start_angle);
  hal_init();
  hal_register_sensor_callback(sensor_measure_callback, nullptr);

  // Re-map pins
  if (sim.robot_config.left_motor.driver_type == DRIVER_L298N) {
    hal_map_pin(sim.robot_config.left_motor.pwm_pin, COMPONENT_MOTOR_PWM, 0);
    hal_map_pin(sim.robot_config.left_motor.in1_pin, COMPONENT_MOTOR_IN1, 0);
    hal_map_pin(sim.robot_config.left_motor.in2_pin, COMPONENT_MOTOR_IN2, 0);
  } else {
    hal_map_pin(sim.robot_config.left_motor.pwm_pin, COMPONENT_MOTOR_PWM, 0);
    hal_map_pin(sim.robot_config.left_motor.dir_pin, COMPONENT_MOTOR_DIR, 0);
  }

  if (sim.robot_config.right_motor.driver_type == DRIVER_L298N) {
    hal_map_pin(sim.robot_config.right_motor.pwm_pin, COMPONENT_MOTOR_PWM, 1);
    hal_map_pin(sim.robot_config.right_motor.in1_pin, COMPONENT_MOTOR_IN1, 1);
    hal_map_pin(sim.robot_config.right_motor.in2_pin, COMPONENT_MOTOR_IN2, 1);
  } else {
    hal_map_pin(sim.robot_config.right_motor.pwm_pin, COMPONENT_MOTOR_PWM, 1);
    hal_map_pin(sim.robot_config.right_motor.dir_pin, COMPONENT_MOTOR_DIR, 1);
  }

  hal_map_pin(sim.robot_config.front_sensor.trig_pin, COMPONENT_SENSOR_TRIG, 0);
  hal_map_pin(sim.robot_config.front_sensor.echo_pin, COMPONENT_SENSOR_ECHO, 0);
  hal_map_pin(sim.robot_config.right_sensor.trig_pin, COMPONENT_SENSOR_TRIG, 1);
  hal_map_pin(sim.robot_config.right_sensor.echo_pin, COMPONENT_SENSOR_ECHO, 1);

  sim.sim_time = 0.0f;
  sim.physics_accumulator = 0.0f;
  sim.brain_accumulator = 0.0f;

  if (brain_plugin_hot_reload(&sim.brain_plugin, sim.brain_source_path)) {
    brain_plugin_call_setup(&sim.brain_plugin);
    printf("Hot reload successful!\n");
  } else {
    printf("Hot reload failed: %s\n", brain_plugin_get_error());
  }
}

// ============================================================================
// Sensor Update (Reading the eyeballs)
// ============================================================================

static void update_sensors(void) {
  int front_trig_pin = sim.robot.front_sensor.trig_pin;
  int front_echo_pin = sim.robot.front_sensor.echo_pin;
  int right_trig_pin = sim.robot.right_sensor.trig_pin;
  int right_echo_pin = sim.robot.right_sensor.echo_pin;

  // Always update sensor readings continuously
  // This ensures pulseIn always has valid data, regardless of trigger timing

  // Front sensor - always measure and update echo
  float front_distance = sensor_measure_distance(
      &sim.robot.front_sensor, &sim.robot, &sim.maze, &sim.front_sensor_viz);
  uint32_t front_echo_us = sensor_distance_to_echo_us(front_distance);
  hal_set_sensor_echo(front_echo_pin, front_echo_us);

  // Right sensor - always measure and update echo
  float right_distance = sensor_measure_distance(
      &sim.robot.right_sensor, &sim.robot, &sim.maze, &sim.right_sensor_viz);
  uint32_t right_echo_us = sensor_distance_to_echo_us(right_distance);
  hal_set_sensor_echo(right_echo_pin, right_echo_us);

  // Clear trigger flags (they've been handled)
  VirtualPin *front_trig = hal_get_pin(front_trig_pin);
  if (front_trig && front_trig->was_triggered) {
    front_trig->was_triggered = false;
    front_trig->digital_value = LOW;
  }

  VirtualPin *right_trig = hal_get_pin(right_trig_pin);
  if (right_trig && right_trig->was_triggered) {
    right_trig->was_triggered = false;
    right_trig->digital_value = LOW;
  }
}

// ============================================================================
// Physics Loop (The Math Zone - 1ms steps)
// ============================================================================

static void physics_loop(float dt) {
  hal_update_time(dt);
  hal_advance_block_time(dt);
  update_sensors();

  physics_step(&sim.robot, &sim.maze, &sim.battery, dt);

  if (battery_is_brownout(&sim.battery)) {
    printf("BROWNOUT! Battery voltage too low. Resetting...\n");
    reset_simulation();
  }

  float robot_radius = sim.robot.body_width_cm / 2.0f;
  if (maze_at_exit(&sim.maze, sim.robot.x, sim.robot.y, robot_radius)) {
    printf("MAZE SOLVED in %.2f seconds!\n", sim.sim_time);
    sim.paused = true;
  }
}

// ============================================================================
// Brain Loop (Smooth brain calculating...)
// ============================================================================

static void brain_loop(void) {
  if (hal_is_brain_blocked()) {
    return;
  }

  if (sim.use_plugin) {
    brain_plugin_call_loop(&sim.brain_plugin);
  } else {
    loop();
  }
}

// ============================================================================
// Main Entry Point (Smash start)
// ============================================================================

int main(int argc, char *argv[]) {
  // Parse command line arguments
  bool use_plugin = false;
  for (int i = 1; i < argc; i++) {
    if (std::strcmp(argv[i], "--plugin") == 0 ||
        std::strcmp(argv[i], "-p") == 0) {
      use_plugin = true;
    }
    if (std::strcmp(argv[i], "--help") == 0 ||
        std::strcmp(argv[i], "-h") == 0) {
      printf("Usage: %s [options]\n", argv[0]);
      printf("Options:\n");
      printf("  --plugin, -p    Enable dynamic brain plugin (hot-reload)\n");
      printf("  --help, -h      Show this help\n");
      return 0;
    }
  }

  std::srand(static_cast<unsigned int>(std::time(nullptr)));

  render_init(SCREEN_WIDTH, SCREEN_HEIGHT, "Maze Robot Simulator");

  init_simulation(use_plugin);

  printf("\n=== Maze Robot Simulator ===\n");
  printf("Controls:\n");
  printf("  R - Toggle sensor rays\n");
  printf("  M - Toggle minimap\n");
  printf("  D - Toggle debug info\n");
  printf("  F - Toggle full map (fog-of-war)\n");
  printf("  SPACE - Pause/Resume\n");
  printf("  N - Generate new maze\n");
  printf("  H - Hot reload brain (plugin mode only)\n");
  printf("  ESC - Quit\n");
  if (use_plugin) {
    printf("\n[Plugin Mode ENABLED - Press H to hot-reload brain.c]\n");
  }
  printf("============================\n\n");

  while (!WindowShouldClose() && sim.running) {
    float frame_time = GetFrameTime();

    bool reset_requested = false;
    bool pause_toggle = false;
    render_process_input(&sim.render_opts, &reset_requested, &pause_toggle);

    // Check for hot reload key (H)
    if (IsKeyPressed(KEY_H)) {
      handle_hot_reload();
    }

    if (reset_requested) {
      reset_simulation();
    }
    if (pause_toggle) {
      sim.paused = !sim.paused;
      printf("%s\n", sim.paused ? "Paused" : "Resumed");
    }

    if (!sim.paused) {
      sim.physics_accumulator += frame_time;
      while (sim.physics_accumulator >= PHYSICS_DT) {
        physics_loop(PHYSICS_DT);
        sim.physics_accumulator -= PHYSICS_DT;
        sim.sim_time += PHYSICS_DT;
      }

      sim.brain_accumulator += frame_time;
      while (sim.brain_accumulator >= BRAIN_DT) {
        brain_loop();
        sim.brain_accumulator -= BRAIN_DT;
      }
    }

    BeginDrawing();
    ClearBackground((Color){20, 24, 30, 255});

    if (sim.render_opts.show_3d_view) {
      render_3d_view(&sim.robot, &sim.maze, &sim.render_opts);
    } else {
      render_2d_view(&sim.robot, &sim.maze, &sim.render_opts);
    }

    if (sim.render_opts.show_sensor_rays) {
      float scale = get_fit_scale(
          &sim.maze,
          GetScreenWidth() -
              (sim.render_opts.show_minimap ? MINIMAP_SIZE + 20 : 0),
          GetScreenHeight() - 80);
      render_sensor_rays(&sim.front_sensor_viz, &sim.right_sensor_viz, scale);
    }

    if (sim.render_opts.show_minimap) {
      render_minimap(&sim.robot, &sim.maze,
                     GetScreenWidth() - MINIMAP_SIZE - MINIMAP_MARGIN,
                     MINIMAP_MARGIN + 40, MINIMAP_SIZE);
    }

    render_hud(&sim.battery, sim.sim_time, &sim.robot, &sim.render_opts);

    if (sim.paused) {
      DrawText("PAUSED", GetScreenWidth() / 2 - 50, GetScreenHeight() / 2, 30,
               YELLOW);
    }

    // Show plugin status in corner
    if (sim.use_plugin) {
      DrawText("PLUGIN MODE", 10, GetScreenHeight() - 25, 16, GREEN);
    }

    EndDrawing();
  }

  // Cleanup
  brain_plugin_unload(&sim.brain_plugin);
  maze_free(&sim.maze);
  render_cleanup();

  return 0;
}
