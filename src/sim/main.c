/**
 * main.c - Maze Solving Robot Simulator
 *
 * Main entry point that orchestrates the triple-loop architecture:
 * - Physics Loop: 1000Hz (1ms timestep)
 * - Brain Loop: 50Hz (20ms timestep)
 * - Render Loop: 60Hz (VSync)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "arduino_hal.h"
#include "battery.h"
#include "brain.h"
#include "config.h"
#include "config_loader.h"
#include "maze.h"
#include "motors.h"
#include "physics.h"
#include "raylib.h"
#include "render.h"
#include "sensors.h"

// =============================================================================
// SIMULATION STATE
// =============================================================================
typedef struct {
  RobotState robot;
  Maze maze;
  BatteryState battery;
  RenderOptions render_opts;
  SensorVisualization front_sensor_viz;
  SensorVisualization right_sensor_viz;

  RobotConfig robot_config;

  float sim_time;
  float physics_accumulator;
  float brain_accumulator;
  bool paused;
  bool running;
} SimulationState;

static SimulationState sim;

// =============================================================================
// INITIALIZATION
// =============================================================================
static void init_robot(const RobotConfig *cfg) {
  // Initialize robot position at maze start
  physics_init(&sim.robot, sim.maze.start_x, sim.maze.start_y,
               sim.maze.start_angle);

  // Set robot physical parameters
  sim.robot.mass_grams = cfg->mass_grams;
  sim.robot.body_width_cm = cfg->body_width_cm;
  sim.robot.body_length_cm = cfg->body_length_cm;
  sim.robot.color_r = cfg->color_r;
  sim.robot.color_g = cfg->color_g;
  sim.robot.color_b = cfg->color_b;

  // Initialize motors
  motor_init(
      &sim.robot.left_motor, cfg->left_motor.pwm_pin, cfg->left_motor.dir_pin,
      cfg->left_motor.radius_cm, cfg->left_motor.x_offset_cm,
      cfg->left_motor.y_offset_cm,
      cfg->left_motor.efficiency); // Load efficiency from JSON or generate?
  // If JSON has efficiency, use it. If strictly 1.0 (default), maybe generate?
  // For now use JSON value.

  motor_init(&sim.robot.right_motor, cfg->right_motor.pwm_pin,
             cfg->right_motor.dir_pin, cfg->right_motor.radius_cm,
             cfg->right_motor.x_offset_cm, cfg->right_motor.y_offset_cm,
             cfg->right_motor.efficiency);

  // Initialize sensors - FRONT
  sensor_init(&sim.robot.front_sensor, cfg->front_sensor.x_offset_cm,
              cfg->front_sensor.y_offset_cm, cfg->front_sensor.angle_deg,
              cfg->front_sensor.trig_pin, cfg->front_sensor.echo_pin);

  // RIGHT sensor
  sensor_init(&sim.robot.right_sensor, cfg->right_sensor.x_offset_cm,
              cfg->right_sensor.y_offset_cm, cfg->right_sensor.angle_deg,
              cfg->right_sensor.trig_pin, cfg->right_sensor.echo_pin);

  // Caster wheel parameters
  sim.robot.caster_x_offset_cm = cfg->caster.x_offset_cm;
  sim.robot.caster_y_offset_cm = cfg->caster.y_offset_cm;
  sim.robot.caster_friction = cfg->caster.friction;
  sim.robot.caster_rotation_resistance =
      CASTER_ROTATION_RESIST; // Not in config yet

  // Print motor efficiencies for debugging
  printf("Motor efficiencies: Left=%.2f%%, Right=%.2f%%\n",
         sim.robot.left_motor.efficiency * 100.0f,
         sim.robot.right_motor.efficiency * 100.0f);
}

static void init_simulation(void) {
  // Load Robot Config
  if (!config_load_robot("robot_config.json", &sim.robot_config)) {
    printf("Failed to load robot_config.json, using defaults.\n");
    config_get_default_robot(&sim.robot_config);
  }

  // Initialize HAL (reset pins)
  hal_init();

  // Map pins to components (using Config)
  hal_map_pin(sim.robot_config.left_motor.pwm_pin, COMPONENT_MOTOR_PWM, 0);
  hal_map_pin(sim.robot_config.left_motor.dir_pin, COMPONENT_MOTOR_DIR, 0);
  hal_map_pin(sim.robot_config.right_motor.pwm_pin, COMPONENT_MOTOR_PWM, 1);
  hal_map_pin(sim.robot_config.right_motor.dir_pin, COMPONENT_MOTOR_DIR, 1);
  hal_map_pin(sim.robot_config.front_sensor.trig_pin, COMPONENT_SENSOR_TRIG, 0);
  hal_map_pin(sim.robot_config.front_sensor.echo_pin, COMPONENT_SENSOR_ECHO, 0);
  hal_map_pin(sim.robot_config.right_sensor.trig_pin, COMPONENT_SENSOR_TRIG, 1);
  hal_map_pin(sim.robot_config.right_sensor.echo_pin, COMPONENT_SENSOR_ECHO, 1);

  // Initialize maze
  maze_init(&sim.maze, 8, 8, 18.0f);  // 8x8 maze, 18cm cells
  maze_generate_random(&sim.maze, 0); // Random seed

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
  sim.render_opts.show_full_map = false; // Fog-of-war by default

  // Reset timing
  sim.sim_time = 0.0f;
  sim.physics_accumulator = 0.0f;
  sim.brain_accumulator = 0.0f;
  sim.paused = false;
  sim.running = true;

  // Call Arduino setup()
  setup();
}

static void reset_simulation(void) {
  // Regenerate maze
  maze_free(&sim.maze);
  maze_init(&sim.maze, 8, 8, 18.0f);
  maze_generate_random(&sim.maze, 0);

  // Reset battery
  battery_reset(&sim.battery);

  // Reinitialize HAL
  hal_init();
  hal_map_pin(DEFAULT_LEFT_MOTOR_PWM, COMPONENT_MOTOR_PWM, 0);
  hal_map_pin(DEFAULT_LEFT_MOTOR_DIR, COMPONENT_MOTOR_DIR, 0);
  hal_map_pin(DEFAULT_RIGHT_MOTOR_PWM, COMPONENT_MOTOR_PWM, 1);
  hal_map_pin(DEFAULT_RIGHT_MOTOR_DIR, COMPONENT_MOTOR_DIR, 1);
  hal_map_pin(DEFAULT_FRONT_TRIG, COMPONENT_SENSOR_TRIG, 0);
  hal_map_pin(DEFAULT_FRONT_ECHO, COMPONENT_SENSOR_ECHO, 0);
  hal_map_pin(DEFAULT_RIGHT_TRIG, COMPONENT_SENSOR_TRIG, 1);
  hal_map_pin(DEFAULT_RIGHT_ECHO, COMPONENT_SENSOR_ECHO, 1);

  // Reset robot
  // Reset robot
  init_robot(&sim.robot_config);

  // Reset timing
  sim.sim_time = 0.0f;
  sim.physics_accumulator = 0.0f;
  sim.brain_accumulator = 0.0f;
  sim.paused = false;

  // Call Arduino setup()
  setup();

  printf("Simulation reset!\n");
}

// =============================================================================
// SIMULATION LOOPS
// =============================================================================
static void update_sensors(void) {
  // Check if brain triggered front sensor
  VirtualPin *front_trig = hal_get_pin(DEFAULT_FRONT_TRIG);
  if (front_trig && front_trig->was_triggered) {
    front_trig->was_triggered = false; // Clear latch

    // Measure distance
    float distance = sensor_measure_distance(
        &sim.robot.front_sensor, &sim.robot, &sim.maze, &sim.front_sensor_viz);

    // Set echo duration for pulseIn
    uint32_t echo_us = sensor_distance_to_echo_us(distance);
    hal_set_sensor_echo(DEFAULT_FRONT_ECHO, echo_us);

    // Reset trigger
    front_trig->digital_value = LOW;
  }

  // Check if brain triggered right sensor
  VirtualPin *right_trig = hal_get_pin(DEFAULT_RIGHT_TRIG);
  if (right_trig && right_trig->was_triggered) {
    right_trig->was_triggered = false; // Clear latch

    float distance = sensor_measure_distance(
        &sim.robot.right_sensor, &sim.robot, &sim.maze, &sim.right_sensor_viz);

    uint32_t echo_us = sensor_distance_to_echo_us(distance);
    hal_set_sensor_echo(DEFAULT_RIGHT_ECHO, echo_us);

    right_trig->digital_value = LOW;
  }
}

static void physics_loop(float dt) {
  // Update HAL time
  hal_update_time(dt);

  // Advance any brain blocking time
  hal_advance_block_time(dt);

  // Update sensors (check for trigger)
  update_sensors();

  // Step physics
  physics_step(&sim.robot, &sim.maze, &sim.battery, dt);

  // Check for brownout
  if (battery_is_brownout(&sim.battery)) {
    printf("BROWNOUT! Battery voltage too low. Resetting...\n");
    reset_simulation();
  }

  // Check if robot reached exit
  float robot_radius = sim.robot.body_width_cm / 2.0f;
  if (maze_at_exit(&sim.maze, sim.robot.x, sim.robot.y, robot_radius)) {
    printf("MAZE SOLVED in %.2f seconds!\n", sim.sim_time);
    sim.paused = true;
  }
}

static void brain_loop(void) {
  // Don't run if brain is blocked (waiting for sensor)
  if (hal_is_brain_blocked()) {
    return;
  }

  // Call Arduino loop()
  loop();
}

// =============================================================================
// MAIN ENTRY POINT
// =============================================================================
int main(int argc, char *argv[]) {
  // Seed random number generator
  srand((unsigned int)time(NULL));

  // Initialize rendering
  render_init(SCREEN_WIDTH, SCREEN_HEIGHT, "Maze Robot Simulator");

  // Initialize simulation
  init_simulation();

  printf("=== Maze Robot Simulator ===\n");
  printf("Controls:\n");
  printf("  R - Toggle sensor rays\n");
  printf("  M - Toggle minimap\n");
  printf("  D - Toggle debug info\n");
  printf("  F - Toggle full map (fog-of-war)\n");
  printf("  SPACE - Pause/Resume\n");
  printf("  N - Generate new maze\n");
  printf("  ESC - Quit\n");
  printf("============================\n\n");

  // Main loop
  while (!WindowShouldClose() && sim.running) {
    float frame_time = GetFrameTime();

    // Process input
    bool reset_requested = false;
    bool pause_toggle = false;
    render_process_input(&sim.render_opts, &reset_requested, &pause_toggle);

    if (reset_requested) {
      reset_simulation();
    }
    if (pause_toggle) {
      sim.paused = !sim.paused;
      printf("%s\n", sim.paused ? "Paused" : "Resumed");
    }

    if (!sim.paused) {
      // Physics loop: 1000Hz
      sim.physics_accumulator += frame_time;
      while (sim.physics_accumulator >= PHYSICS_DT) {
        physics_loop(PHYSICS_DT);
        sim.physics_accumulator -= PHYSICS_DT;
        sim.sim_time += PHYSICS_DT;
      }

      // Brain loop: 50Hz
      sim.brain_accumulator += frame_time;
      while (sim.brain_accumulator >= BRAIN_DT) {
        brain_loop();
        sim.brain_accumulator -= BRAIN_DT;
      }
    }

    // Render
    BeginDrawing();
    ClearBackground((Color){20, 24, 30, 255});

    if (sim.render_opts.show_3d_view) {
      render_3d_view(&sim.robot, &sim.maze, &sim.render_opts);
    } else {
      render_2d_view(&sim.robot, &sim.maze, &sim.render_opts);
    }

    // Sensor rays
    if (sim.render_opts.show_sensor_rays) {
      float scale = get_fit_scale(
          &sim.maze,
          GetScreenWidth() -
              (sim.render_opts.show_minimap ? MINIMAP_SIZE + 20 : 0),
          GetScreenHeight() - 80);
      render_sensor_rays(&sim.front_sensor_viz, &sim.right_sensor_viz, scale);
    }

    // Minimap
    if (sim.render_opts.show_minimap) {
      render_minimap(&sim.robot, &sim.maze,
                     GetScreenWidth() - MINIMAP_SIZE - MINIMAP_MARGIN,
                     MINIMAP_MARGIN + 40, MINIMAP_SIZE);
    }

    // HUD
    render_hud(&sim.battery, sim.sim_time, &sim.robot, &sim.render_opts);

    // Pause indicator
    if (sim.paused) {
      DrawText("PAUSED", GetScreenWidth() / 2 - 50, GetScreenHeight() / 2, 30,
               YELLOW);
    }

    EndDrawing();
  }

  // Cleanup
  maze_free(&sim.maze);
  render_cleanup();

  return 0;
}
