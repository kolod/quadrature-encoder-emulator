#ifndef ENCODER_CORE_H
#define ENCODER_CORE_H

#include <stdint.h>
#include <stdbool.h>
#include "pico/sync.h"

// Encoder operating modes
typedef enum {
    ENCODER_MODE_POSITION = 0,  // Step-by-step positioning
    ENCODER_MODE_SPEED = 1      // Continuous rotation with velocity control
} encoder_mode_t;

// Motion states
typedef enum {
    MOTION_STATE_IDLE = 0,      // Not moving
    MOTION_STATE_ACCEL = 1,     // Accelerating
    MOTION_STATE_CONST = 2,     // Constant speed
    MOTION_STATE_DECEL = 3      // Decelerating
} motion_state_t;

// Encoder configuration parameters
typedef struct {
    // Motion parameters
    int64_t speed_limit;        // Maximum pulses per second
    int64_t acceleration;       // Acceleration rate (pulses/second²)
    int64_t deceleration;       // Deceleration rate (pulses/second²)
    
    // Index pulse configuration
    uint32_t index_pulses_per_rev; // Index pulses per revolution (0 = disabled)
    
    // Operating mode
    encoder_mode_t mode;
} encoder_config_t;

// Real-time encoder state
typedef struct {
    // Position tracking
    int64_t position;           // Current position in pulses
    int64_t target_position;    // Target position (for position mode)
    
    // Speed tracking  
    int64_t current_speed;      // Current speed in pulses/second
    int64_t target_speed;       // Target speed in pulses/second
    
    // Motion state
    motion_state_t motion_state;
    int8_t direction;           // -1 = reverse, 0 = stopped, +1 = forward
    
    // Index tracking
    uint64_t index_counter;     // Index pulse count
    
    // Timing
    uint32_t last_step_time_us; // Last step timestamp
    uint32_t step_interval_us;  // Current step interval in microseconds
    
    // Signal state
    uint8_t phase_state;        // Current quadrature phase (0-3)
    bool index_active;          // Index pulse state
} encoder_state_t;

// Global encoder system state
typedef struct {
    encoder_config_t config;
    encoder_state_t state;
    critical_section_t lock;    // Thread-safe access
    bool running;               // System running flag
} encoder_system_t;

// API Functions

// System initialization and control
void encoder_init(void);
void encoder_start(void);
void encoder_stop(void);
bool encoder_is_running(void);

// Configuration
void encoder_set_mode(encoder_mode_t mode);
encoder_mode_t encoder_get_mode(void);
void encoder_set_speed_limit(int64_t speed_pps);
int64_t encoder_get_speed_limit(void);
void encoder_set_acceleration(int64_t accel_pps2);
int64_t encoder_get_acceleration(void);
void encoder_set_deceleration(int64_t decel_pps2);
int64_t encoder_get_deceleration(void);

// Position control
void encoder_reset_position(void);
int64_t encoder_get_position(void);
void encoder_move_relative(int64_t steps);
void encoder_move_absolute(int64_t position);

// Speed control  
void encoder_set_target_speed(int64_t speed_pps);
int64_t encoder_get_target_speed(void);
int64_t encoder_get_current_speed(void);

// Status and diagnostics
motion_state_t encoder_get_motion_state(void);
int8_t encoder_get_direction(void);
uint64_t encoder_get_index_count(void);
bool encoder_is_moving(void);

// Internal functions (used by interrupt handlers)
void encoder_update_signals(void);
void encoder_calculate_motion(void);

#endif // ENCODER_CORE_H