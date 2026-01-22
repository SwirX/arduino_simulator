/**
 * physics.cpp - Physics Engine (aka the "why is my robot drifting?" module)
 *
 * C++ implementation because C is for boomers.
 * Features:
 * - WheelPhysics class: simulating tires like a boss
 * - Slip ratio stuff: preventing zero-traction rage quits
 * - Drift: because Fast & Furious Tokyo Drift was a documentary
 * - Ground friction: physics is pain
 * - 3D vectors: z=0 mostly but hey, future proofing?
 */

#include "physics.h"
#include "config.h"
#include "maze.h"

// Undefine min/max macros from arduino_hal.h to avoid conflicts
#undef min
#undef max

#include <cmath>
#include <cstdlib>

// Include HAL after algorithm - the min/max macros will be defined but
// we use std:: prefixed versions in the C++ code above extern "C" block
#include "../hal/arduino_hal.h"

// ============================================================================
// 3D Vector Junk (z is usually 0 unless we flyin')
// ============================================================================

struct Vec3 {
  float x, y, z;

  Vec3() : x(0), y(0), z(0) {}
  Vec3(float x_, float y_, float z_ = 0) : x(x_), y(y_), z(z_) {}

  // Math stuff (I copied this from StackOverflow, don't tell anyone)
  Vec3 operator+(const Vec3 &o) const {
    return Vec3(x + o.x, y + o.y, z + o.z);
  }
  Vec3 operator-(const Vec3 &o) const {
    return Vec3(x - o.x, y - o.y, z - o.z);
  }
  Vec3 operator*(float s) const { return Vec3(x * s, y * s, z * s); }
  Vec3 &operator+=(const Vec3 &o) {
    x += o.x;
    y += o.y;
    z += o.z;
    return *this;
  }
  Vec3 &operator-=(const Vec3 &o) {
    x -= o.x;
    y -= o.y;
    z -= o.z;
    return *this;
  }

  float length() const { return std::sqrt(x * x + y * y + z * z); }
  float length2D() const { return std::sqrt(x * x + y * y); }

  Vec3 normalized() const {
    float len = length();
    if (len < 0.0001f) // avoid div by zero pls
      return Vec3();
    return *this * (1.0f / len);
  }

  float dot(const Vec3 &o) const { return x * o.x + y * o.y + z * o.z; }
};

// ============================================================================
// Wheel Physics - Tries to simulate real rubber without killing CPU
// ============================================================================

class WheelPhysics {
public:
  // State variables (the important shi*)
  float angular_velocity; // How fast the wheel go spinny (rad/s)
  float slip_ratio;       // 0 = grip, 1 = burnout, -1 = locked brakes
  float slip_angle;       // Lateral slip (for drifting later)

  // Properties
  float radius;           // tiny wheels
  float grip_coefficient; // floor stickiness (needs more glue)
  float inertia;          // heavy wheels spin slower (physics go brrr)

  // Tuning constants - messing with these breaks everything
  static constexpr float PEAK_SLIP = 0.15f;     // Sweet spot for traction
  static constexpr float FRICTION_COEFF = 0.8f; // Standard floor
  static constexpr float SLIP_DECAY = 0.95f; // Magic number to calm things down

  WheelPhysics()
      : angular_velocity(0), slip_ratio(0), slip_angle(0), radius(3.25f),
        grip_coefficient(0.85f), inertia(0.01f) {}

  void reset() {
    angular_velocity = 0;
    slip_ratio = 0;
    slip_angle = 0;
  }

  /**
   * Calculate traction using simplified Pacejka "Magic Formula"
   * It's called Magic Formula because I have no idea how it works.
   * Returns: 0.0 (Banana peel) to 1.0 (Super Glue)
   */
  float calculate_traction(float slip) const {
    // Magic Formula: sin(C * atan(B * slip))
    // Tuned by smashing keyboard until it felt right
    float B = 10.0f;
    float C = 1.9f;
    float abs_slip = std::abs(slip);

    // Linear approximation because true physics is for nerds
    float traction;
    if (abs_slip < 0.01f) {
      // Static friction - give it some grip so it can actually move
      traction = 0.9f;
    } else {
      traction = std::abs(std::sin(C * std::atan(B * abs_slip)));
      // Dont let it go to zero or we're fucked
      if (traction < 0.1f)
        traction = 0.1f;
    }

    // Clamp and apply grip coefficient (no infinite grip hacks)
    if (traction > 1.0f)
      traction = 1.0f;
    return traction * grip_coefficient;
  }

  /**
   * Update wheel physics state
   * Updates the wheel... OR DOES IT? (Vsauce music plays)
   * @param drive_rpm target speed (gotta go fast)
   */
  void update(float drive_rpm, float ground_velocity, float dt) {
    // RPM to rad/s because standard units are king
    float target_omega = drive_rpm * 2.0f * 3.14159265f / 60.0f;

    // How fast is the rubber moving?
    float wheel_velocity = angular_velocity * radius;

    // Calculate slip ratio
    // If you divide by zero, the universe implodes. So don't.
    float abs_wheel = std::abs(wheel_velocity);
    float abs_ground = std::abs(ground_velocity);
    float max_vel = (abs_wheel > abs_ground) ? abs_wheel : abs_ground;
    if (max_vel > 0.1f) {
      slip_ratio = (wheel_velocity - ground_velocity) / max_vel;
    } else {
      slip_ratio *= SLIP_DECAY; // Chill out
    }

    // Clamp slip ratio
    if (slip_ratio < -1.0f)
      slip_ratio = -1.0f;
    if (slip_ratio > 1.0f)
      slip_ratio = 1.0f;

    // Physics magic: Grip limits acceleration
    float traction = calculate_traction(slip_ratio);

    // Try to reach target speed, but physics says no
    float omega_diff = target_omega - angular_velocity;
    float max_accel =
        100.0f *
        traction; // Cap acceleration based on grip (no infinite torque pls)
    float accel = omega_diff * 10.0f;
    if (accel < -max_accel)
      accel = -max_accel;
    if (accel > max_accel)
      accel = max_accel;
    angular_velocity += accel * dt;

    // If wheel velocity greatly exceeds ground velocity (spinning/slipping)
    // apply drag to slow the wheel
    if (std::abs(slip_ratio) > PEAK_SLIP) {
      angular_velocity *= (1.0f - 0.1f * dt); // Friction slows spinning wheel
    }
  }

  /**
   * Get effective wheel velocity considering slip
   * This is what actually propels the robot
   */
  float get_effective_velocity() const {
    float wheel_vel = angular_velocity * radius;
    float traction = calculate_traction(slip_ratio);
    // Traction reduces effective transfer of wheel velocity to ground
    return wheel_vel * traction;
  }
};

// ============================================================================
// Drift/Momentum State (DEJA VU)
// ============================================================================

struct MomentumState {
  Vec3 velocity;          // Speed
  float angular_momentum; // Spin
  float lateral_velocity; // Slide

  void reset() {
    velocity = Vec3();
    angular_momentum = 0;
    lateral_velocity = 0;
  }
};

// Globals (I know global variables are bad, shut up nerd)
static WheelPhysics g_left_wheel;
static WheelPhysics g_right_wheel;
static MomentumState g_momentum;

// ============================================================================
// C Interface Implementation (extern "C" for compatibility)
// ============================================================================

extern "C" {

void physics_init(RobotState *robot, float start_x, float start_y,
                  float start_angle) {
  // Reset everything to zero before we break it again
  robot->x = start_x;
  robot->y = start_y;
  robot->angle = start_angle;
  robot->vx = 0.0f;
  robot->vy = 0.0f;
  robot->angular_vel = 0.0f;
  robot->is_stalled = false;
  robot->is_colliding = false;

  robot->mass_grams = ROBOT_MASS_GRAMS;
  robot->body_width_cm = ROBOT_BODY_WIDTH_CM;
  robot->body_length_cm = ROBOT_BODY_LENGTH_CM;

  // Initialize wheel physics (radius set later because ordering is hard)
  g_left_wheel.reset();
  g_right_wheel.reset();

  // Initialize momentum
  g_momentum.reset();
}

void physics_step(RobotState *robot, Maze *maze, BatteryState *battery,
                  float dt) {
  // Ensure wheel physics have correct radius (in case motor_init happened after
  // physics_init, which it totally did at one point)
  if (g_left_wheel.radius < 0.1f || g_right_wheel.radius < 0.1f) {
    g_left_wheel.radius = robot->left_motor.wheel_radius_cm;
    g_right_wheel.radius = robot->right_motor.wheel_radius_cm;
  }

  // ========================================================================
  // 1. HAL Integration (Talking to the hardware... kinda)
  // ========================================================================
  int left_pwm = 0, left_dir_val = 1;
  int right_pwm = 0, right_dir_val = 1;

  // Left Motor - checking if pin exists (safety first, kids)
  VirtualPin *l_pwm_pin = hal_get_pin(robot->left_motor.pwm_pin);
  if (robot->left_motor.driver_type == DRIVER_L298N) {
    VirtualPin *l_in1 = hal_get_pin(robot->left_motor.in1_pin);
    VirtualPin *l_in2 = hal_get_pin(robot->left_motor.in2_pin);
    int in1 = l_in1 ? l_in1->digital_value : 0;
    int in2 = l_in2 ? l_in2->digital_value : 0;

    left_pwm = l_pwm_pin ? l_pwm_pin->analog_value : 0;
    if (in1 == HIGH && in2 == LOW)
      left_dir_val = HIGH; // Forward (TO THE MOON)
    else if (in1 == LOW && in2 == HIGH)
      left_dir_val = LOW; // Backward (Retreat!)
    else
      left_pwm = 0; // Stop
  } else {
    VirtualPin *l_dir_pin = hal_get_pin(robot->left_motor.dir_pin);
    left_pwm = l_pwm_pin ? l_pwm_pin->analog_value : 0;
    left_dir_val = l_dir_pin ? l_dir_pin->digital_value : HIGH;
  }

  // Right Motor - same thing but on the other side
  VirtualPin *r_pwm_pin = hal_get_pin(robot->right_motor.pwm_pin);
  if (robot->right_motor.driver_type == DRIVER_L298N) {
    VirtualPin *r_in1 = hal_get_pin(robot->right_motor.in1_pin);
    VirtualPin *r_in2 = hal_get_pin(robot->right_motor.in2_pin);
    int in1 = r_in1 ? r_in1->digital_value : 0;
    int in2 = r_in2 ? r_in2->digital_value : 0;

    right_pwm = r_pwm_pin ? r_pwm_pin->analog_value : 0;
    if (in1 == HIGH && in2 == LOW)
      right_dir_val = HIGH; // Forward
    else if (in1 == LOW && in2 == HIGH)
      right_dir_val = LOW; // Backward
    else
      right_pwm = 0; // Stop
  } else {
    VirtualPin *r_dir_pin = hal_get_pin(robot->right_motor.dir_pin);
    right_pwm = r_pwm_pin ? r_pwm_pin->analog_value : 0;
    right_dir_val = r_dir_pin ? r_dir_pin->digital_value : HIGH;
  }

  // ========================================================================
  // 2. Battery Drain (Oh boy here we go)
  // ========================================================================
  int effective_max = battery_get_effective_pwm_max(battery);
  left_pwm = (left_pwm * effective_max) / 255;
  right_pwm = (right_pwm * effective_max) / 255;

  float voltage = battery_get_voltage(battery);
  motor_update(&robot->left_motor, left_pwm, left_dir_val, voltage, dt);
  motor_update(&robot->right_motor, right_pwm, right_dir_val, voltage, dt);

  // ========================================================================
  // 3. Ground Velocity (aka "How fast are we actually going?")
  // ========================================================================
  float cos_a = std::cos(robot->angle);
  float sin_a = std::sin(robot->angle);

  // Current forward velocity component
  float forward_vel = robot->vx * cos_a + robot->vy * sin_a;

  // Wheel base for differential calculation
  float wheel_base =
      std::abs(robot->right_motor.x_offset_cm - robot->left_motor.x_offset_cm);
  if (wheel_base < 0.1f)
    wheel_base = robot->body_width_cm;

  // Ground velocity at each wheel (considering rotation)
  float left_ground_vel = forward_vel - robot->angular_vel * wheel_base / 2.0f;
  float right_ground_vel = forward_vel + robot->angular_vel * wheel_base / 2.0f;

  // ========================================================================
  // 4. Update wheel physics (THE GOOD STUFF)
  // ========================================================================
  float left_rpm = robot->left_motor.current_rpm * robot->left_motor.direction;
  float right_rpm =
      robot->right_motor.current_rpm * robot->right_motor.direction;

  // NOTE: Skipping complex wheel physics (slip ratios, traction curves)
  // For a small Arduino robot, direct motor control is more accurate
  // The tire slip model was causing oscillation/bounce behavior
  // g_left_wheel.update(left_rpm, left_ground_vel, dt);
  // g_right_wheel.update(right_rpm, right_ground_vel, dt);

  // ========================================================================
  // 5. Calculate drive forces (Tire push ground -> ground push car)
  // ========================================================================
  // Use motor wheel velocity directly - no complex tire physics
  float left_vel = motor_get_wheel_velocity(&robot->left_motor);
  float right_vel = motor_get_wheel_velocity(&robot->right_motor);

  // Differential drive kinematics (finally got this shi* right I think)
  // Forward velocity = average of both wheels (simple af)
  float v_forward = (left_vel + right_vel) / 2.0f;
  // Omega = (right - left) / wheelbase
  // We flipped direction signs in motor_update so this is backwards from
  // the textbook formula. Don't ask me why, I've been staring at this
  // for 3 hours and my brain is now mashed potatoes
  float omega = (right_vel - left_vel) / wheel_base;

  // DEBUG: Commented out - now displayed in GUI debug panel
  // static int debug_counter = 0;
  // if (++debug_counter >= 100) {
  //   debug_counter = 0;
  //   printf("[PHY] PWM L=%d R=%d | RPM L=%.1f R=%.1f | dir L=%d R=%d | vel "
  //          "L=%.2f R=%.2f | v_fwd=%.2f omega=%.3f\n",
  //          left_pwm, right_pwm, robot->left_motor.current_rpm,
  //          robot->right_motor.current_rpm, robot->left_motor.direction,
  //          robot->right_motor.direction, left_vel, right_vel, v_forward,
  //          omega);
  // }

  // ========================================================================
  // 6. Drift Physics (Initial D Eurobeat Intensifies) [DISABLED]
  // ========================================================================
  // Check for rapid direction change (causes drift)
  // The drift simulation was causing unrealistic lateral movement.
  // Small robots on smooth floors don't drift like race cars.
  // Keeping the code commented out in case we want it for larger robots later.
  /*
  float old_forward = robot->vx * cos_a + robot->vy * sin_a;
  float direction_change = std::abs(v_forward - old_forward);

  // If rapid direction change, add lateral drift
  if (direction_change > 5.0f && std::abs(old_forward) > 2.0f) {
    // Momentum causes sideways drift
    float drift_raw = direction_change * 0.02f;
    float drift_factor = (drift_raw < 0.3f) ? drift_raw : 0.3f;
    g_momentum.lateral_velocity += old_forward * drift_factor;
  }

  // Decay lateral velocity (friction brings car back in line)
  g_momentum.lateral_velocity *= 0.92f;
  */

  //   // Calculate final velocity
  // float new_vx = v_forward * cos_a - g_momentum.lateral_velocity * sin_a;
  // float new_vy = v_forward * sin_a + g_momentum.lateral_velocity * cos_a;

  // Calculate final velocity - simple differential drive, no drift
  float new_vx = v_forward * cos_a;
  float new_vy = v_forward * sin_a;
  float new_omega = omega;

  // ========================================================================
  // 7. Ground Drag (Friction is why we can't have nice things)
  // ========================================================================
  float speed = std::sqrt(new_vx * new_vx + new_vy * new_vy);
  if (speed > 0.01f) {
    float drag_force = robot->caster_friction * speed;
    float drag_x = -new_vx / speed * drag_force;
    float drag_y = -new_vy / speed * drag_force;
    new_vx += drag_x * dt;
    new_vy += drag_y * dt;
  }

  // Rotational resistance
  if (std::abs(new_omega) > 0.01f) {
    float resist = robot->caster_rotation_resistance;
    if (new_omega > 0) {
      new_omega -= resist * dt;
      if (new_omega < 0)
        new_omega = 0;
    } else {
      new_omega += resist * dt;
      if (new_omega > 0)
        new_omega = 0;
    }
  }

  // ========================================================================
  // 8. Integrate Position (Actually moving the damn thing)
  // ========================================================================
  float old_x = robot->x;
  float old_y = robot->y;

  robot->vx = new_vx;
  robot->vy = new_vy;
  robot->angular_vel = new_omega;

  robot->x += robot->vx * dt;
  robot->y += robot->vy * dt;
  robot->angle += robot->angular_vel * dt;

  // Normalize angle
  while (robot->angle < 0)
    robot->angle += 2.0f * 3.14159265f;
  while (robot->angle >= 2.0f * 3.14159265f)
    robot->angle -= 2.0f * 3.14159265f;

  // ========================================================================
  // 9. Bonk Detection (Unity Particle System missing)
  // ========================================================================
  float robot_radius =
      ((robot->body_width_cm > robot->body_length_cm) ? robot->body_width_cm
                                                      : robot->body_length_cm) /
      2.0f;
  if (maze_check_collision(maze, robot->x, robot->y, robot_radius)) {
    robot->x = old_x;
    robot->y = old_y;
    robot->vx = 0;
    robot->vy = 0;
    robot->is_colliding = true;

    // Reset wheel slip state on collision
    g_left_wheel.slip_ratio *= 0.5f;
    g_right_wheel.slip_ratio *= 0.5f;
    g_momentum.lateral_velocity = 0;
  } else {
    robot->is_colliding = false;
  }

  robot->is_stalled = physics_check_stalled(robot);

  battery_step(battery, dt, left_pwm, right_pwm, robot->is_stalled);
}

float physics_get_speed(RobotState *robot) {
  return std::sqrt(robot->vx * robot->vx + robot->vy * robot->vy);
}

bool physics_check_stalled(RobotState *robot) {
  VirtualPin *left_pwm_pin = hal_get_pin(robot->left_motor.pwm_pin);
  VirtualPin *right_pwm_pin = hal_get_pin(robot->right_motor.pwm_pin);

  int left_pwm = left_pwm_pin ? left_pwm_pin->analog_value : 0;
  int right_pwm = right_pwm_pin ? right_pwm_pin->analog_value : 0;

  bool motors_active =
      (left_pwm > MOTOR_DEADZONE_PWM) || (right_pwm > MOTOR_DEADZONE_PWM);
  float speed = physics_get_speed(robot);

  return motors_active && (speed < 0.5f) && robot->is_colliding;
}

void physics_resolve_collision(RobotState *robot, Maze *maze) {
  float robot_radius =
      ((robot->body_width_cm > robot->body_length_cm) ? robot->body_width_cm
                                                      : robot->body_length_cm) /
      2.0f;

  float directions[8][2] = {{1, 0},
                            {-1, 0},
                            {0, 1},
                            {0, -1},
                            {0.707f, 0.707f},
                            {-0.707f, 0.707f},
                            {0.707f, -0.707f},
                            {-0.707f, -0.707f}};

  for (int i = 0; i < 8; i++) {
    float test_x = robot->x + directions[i][0] * 0.5f;
    float test_y = robot->y + directions[i][1] * 0.5f;

    if (!maze_check_collision(maze, test_x, test_y, robot_radius)) {
      robot->x = test_x;
      robot->y = test_y;
      return;
    }
  }
}

void physics_differential_drive(RobotState *robot, float left_vel,
                                float right_vel, float dt, float *out_vx,
                                float *out_vy, float *out_omega) {
  float wheel_base =
      std::abs(robot->right_motor.x_offset_cm - robot->left_motor.x_offset_cm);

  if (wheel_base < 0.1f)
    wheel_base = robot->body_width_cm;

  float v = (left_vel + right_vel) / 2.0f;
  float omega = (right_vel - left_vel) / wheel_base;

  *out_vx = v * std::cos(robot->angle);
  *out_vy = v * std::sin(robot->angle);
  *out_omega = omega;
}

} // extern "C"
