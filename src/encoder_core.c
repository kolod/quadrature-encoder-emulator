#include "encoder_core.h"
#include "board.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/timer.h"
#include "hardware/gpio.h"
#include "hardware/clocks.h"
#include <stdio.h>

// Global encoder system instance
static encoder_system_t g_encoder_system;

// Timer callback ID
static alarm_id_t g_timer_alarm = 0;

// Quadrature lookup table: [phase_state][direction] -> phase_a, phase_b
// Phase states: 0=00, 1=01, 2=11, 3=10 (Gray code sequence)
// Direction: 0=reverse, 1=forward  
static const uint8_t QUADRATURE_TABLE[4][2][2] = {
    // State 0 (00)
    {{0, 0}, {0, 0}}, // reverse: 00, forward: 00
    // State 1 (01)  
    {{1, 0}, {0, 1}}, // reverse: 10, forward: 01
    // State 2 (11)
    {{1, 1}, {1, 1}}, // reverse: 11, forward: 11  
    // State 3 (10)
    {{0, 1}, {1, 0}}  // reverse: 01, forward: 10
};

// Default configuration
static const encoder_config_t DEFAULT_CONFIG = {
    .speed_limit = 1000,        // 1000 pulses/second
    .acceleration = 500,        // 500 pulses/second²  
    .deceleration = 500,        // 500 pulses/second²
    .index_pulses_per_rev = 0,  // Index disabled
    .mode = ENCODER_MODE_POSITION
};

// Timer interrupt handler for signal generation
static int64_t encoder_timer_callback(alarm_id_t id, void *user_data) {
    encoder_update_signals();
    encoder_calculate_motion();
    
    // Reschedule next interrupt based on current speed
    critical_section_enter_blocking(&g_encoder_system.lock);
    uint32_t next_interval = g_encoder_system.state.step_interval_us;
    bool running = g_encoder_system.running && (g_encoder_system.state.current_speed != 0);
    critical_section_exit(&g_encoder_system.lock);
    
    if (running && next_interval > 0) {
        return next_interval; // Return interval for next alarm
    }
    
    return 0; // Stop timer
}

// Initialize encoder system
void encoder_init(void) {
    // Initialize critical section
    critical_section_init(&g_encoder_system.lock);
    
    // Set default configuration
    g_encoder_system.config = DEFAULT_CONFIG;
    
    // Initialize state
    encoder_state_t *state = &g_encoder_system.state;
    state->position = 0;
    state->target_position = 0;
    state->current_speed = 0;
    state->target_speed = 0;
    state->motion_state = MOTION_STATE_IDLE;
    state->direction = 0;
    state->index_counter = 0;
    state->last_step_time_us = 0;
    state->step_interval_us = 1000000; // 1 second default
    state->phase_state = 0;
    state->index_active = false;
    
    g_encoder_system.running = false;
    
    // Initialize GPIO pins as outputs
    gpio_init(ENCODER_NORMAL_PHASE_A_PIN);
    gpio_init(ENCODER_NORMAL_PHASE_B_PIN);
    gpio_init(ENCODER_NORMAL_INDEX_PIN);
    gpio_init(ENCODER_INVERTED_PHASE_A_PIN);
    gpio_init(ENCODER_INVERTED_PHASE_B_PIN);
    gpio_init(ENCODER_INVERTED_INDEX_PIN);
    
    gpio_set_dir(ENCODER_NORMAL_PHASE_A_PIN, GPIO_OUT);
    gpio_set_dir(ENCODER_NORMAL_PHASE_B_PIN, GPIO_OUT);
    gpio_set_dir(ENCODER_NORMAL_INDEX_PIN, GPIO_OUT);
    gpio_set_dir(ENCODER_INVERTED_PHASE_A_PIN, GPIO_OUT);
    gpio_set_dir(ENCODER_INVERTED_PHASE_B_PIN, GPIO_OUT);
    gpio_set_dir(ENCODER_INVERTED_INDEX_PIN, GPIO_OUT);
    
    // Set initial signal states to low
    encoder_update_signals();
    
    printf("Encoder system initialized\r\n");
}

// Start encoder system
void encoder_start(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    g_encoder_system.running = true;
    critical_section_exit(&g_encoder_system.lock);
    
    printf("Encoder system started\r\n");
}

// Stop encoder system
void encoder_stop(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    g_encoder_system.running = false;
    g_encoder_system.state.current_speed = 0;
    g_encoder_system.state.target_speed = 0;
    g_encoder_system.state.motion_state = MOTION_STATE_IDLE;
    g_encoder_system.state.direction = 0;
    critical_section_exit(&g_encoder_system.lock);
    
    // Cancel any active timer
    if (g_timer_alarm > 0) {
        cancel_alarm(g_timer_alarm);
        g_timer_alarm = 0;
    }
    
    // Set all outputs low
    gpio_put(ENCODER_NORMAL_PHASE_A_PIN, 0);
    gpio_put(ENCODER_NORMAL_PHASE_B_PIN, 0);
    gpio_put(ENCODER_NORMAL_INDEX_PIN, 0);
    gpio_put(ENCODER_INVERTED_PHASE_A_PIN, 1);
    gpio_put(ENCODER_INVERTED_PHASE_B_PIN, 1);
    gpio_put(ENCODER_INVERTED_INDEX_PIN, 1);
    
    printf("Encoder system stopped\r\n");
}

// Check if encoder system is running
bool encoder_is_running(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    bool running = g_encoder_system.running;
    critical_section_exit(&g_encoder_system.lock);
    return running;
}

// Update quadrature signals on GPIO pins
void encoder_update_signals(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    
    encoder_state_t *state = &g_encoder_system.state;
    
    // Determine direction index (0=reverse, 1=forward)
    int dir_idx = (state->direction >= 0) ? 1 : 0;
    
    // Get quadrature signals from lookup table
    uint8_t phase_a = QUADRATURE_TABLE[state->phase_state][dir_idx][0];
    uint8_t phase_b = QUADRATURE_TABLE[state->phase_state][dir_idx][1];
    
    // Update normal outputs
    gpio_put(ENCODER_NORMAL_PHASE_A_PIN, phase_a);
    gpio_put(ENCODER_NORMAL_PHASE_B_PIN, phase_b);
    gpio_put(ENCODER_NORMAL_INDEX_PIN, state->index_active ? 1 : 0);
    
    // Update inverted outputs  
    gpio_put(ENCODER_INVERTED_PHASE_A_PIN, phase_a ? 0 : 1);
    gpio_put(ENCODER_INVERTED_PHASE_B_PIN, phase_b ? 0 : 1);
    gpio_put(ENCODER_INVERTED_INDEX_PIN, state->index_active ? 0 : 1);
    
    critical_section_exit(&g_encoder_system.lock);
}

// Calculate motion parameters and update state
void encoder_calculate_motion(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    
    encoder_state_t *state = &g_encoder_system.state;
    encoder_config_t *config = &g_encoder_system.config;
    
    if (!g_encoder_system.running) {
        critical_section_exit(&g_encoder_system.lock);
        return;
    }
    
    uint32_t now = time_us_32();
    
    // Update position based on current step
    if (state->current_speed != 0) {
        state->position += state->direction;
        
        // Update phase state for next step
        if (state->direction > 0) {
            state->phase_state = (state->phase_state + 1) & 0x03;
        } else {
            state->phase_state = (state->phase_state - 1) & 0x03;
        }
        
        // Handle index pulse generation
        if (config->index_pulses_per_rev > 0) {
            uint64_t steps_per_index = 4 * config->index_pulses_per_rev; // 4 quadrature states per pulse
            if ((state->position % steps_per_index) == 0) {
                state->index_active = true;
                state->index_counter++;
            } else if ((state->position % steps_per_index) == 2) {
                state->index_active = false;
            }
        }
    }
    
    // Motion profile calculation based on mode
    if (config->mode == ENCODER_MODE_POSITION) {
        // Position mode: move to target with acceleration profile
        int64_t remaining = state->target_position - state->position;
        
        if (remaining == 0) {
            // At target position
            state->current_speed = 0;
            state->target_speed = 0;
            state->direction = 0;
            state->motion_state = MOTION_STATE_IDLE;
        } else {
            // Calculate required direction
            state->direction = (remaining > 0) ? 1 : -1;
            int64_t abs_remaining = (remaining > 0) ? remaining : -remaining;
            int64_t max_speed = config->speed_limit;
            int64_t abs_current_speed = (state->current_speed > 0) ? state->current_speed : -state->current_speed;
            
            // Calculate deceleration distance needed to stop from current speed
            int64_t decel_distance = 0;
            if (abs_current_speed > 0) {
                // Simple deceleration distance = speed / deceleration_rate 
                decel_distance = (abs_current_speed * abs_current_speed) / (2 * config->deceleration);
                if (decel_distance < abs_current_speed / 10) {
                    decel_distance = abs_current_speed / 10; // Minimum deceleration distance
                }
            }
            
            if (abs_remaining <= decel_distance) {
                // Start decelerating
                state->motion_state = MOTION_STATE_DECEL;
                state->target_speed = 0;
            } else if (abs_current_speed < max_speed) {
                // Accelerate towards maximum speed
                state->motion_state = MOTION_STATE_ACCEL;
                state->target_speed = max_speed * state->direction;
            } else {
                // Maintain maximum speed
                state->motion_state = MOTION_STATE_CONST;
                state->target_speed = max_speed * state->direction;
            }
        }
    } else {
        // Speed mode: maintain target speed
        // Target speed and direction set by user commands
        if (state->target_speed == 0) {
            state->motion_state = MOTION_STATE_IDLE;
            state->direction = 0;
        } else {
            state->direction = (state->target_speed > 0) ? 1 : -1;
            if (state->current_speed != state->target_speed) {
                state->motion_state = (state->current_speed < state->target_speed) ? 
                                    MOTION_STATE_ACCEL : MOTION_STATE_DECEL;
            } else {
                state->motion_state = MOTION_STATE_CONST;
            }
        }
    }
    
    // Update current speed based on motion state
    int64_t speed_diff = state->target_speed - state->current_speed;
    if (speed_diff != 0) {
        int64_t accel_rate = (state->motion_state == MOTION_STATE_DECEL) ? 
                            config->deceleration : config->acceleration;
        
        // Simple step-based acceleration with minimum speed handling
        int64_t speed_step = accel_rate / 100; // 1/100th of acceleration per step
        if (speed_step < 1) speed_step = 1; // Minimum step
        
        if (speed_diff > 0) {
            // Accelerating or speeding up
            state->current_speed += speed_step;
            if (state->current_speed > state->target_speed) {
                state->current_speed = state->target_speed;
            }
            
            // Ensure minimum speed during acceleration for consistent timing
            if (state->current_speed > 0 && state->current_speed < 10) {
                state->current_speed = 10;
            }
        } else {
            // Decelerating or slowing down
            state->current_speed -= speed_step;
            if (state->current_speed < state->target_speed) {
                state->current_speed = state->target_speed;
            }
            
            // Handle minimum speed during deceleration
            if (state->current_speed > 0 && state->current_speed < 10) {
                state->current_speed = 0; // Stop completely when very slow
            }
        }
        
        // Ensure we don't exceed speed limits
        int64_t abs_current = (state->current_speed > 0) ? state->current_speed : -state->current_speed;
        if (abs_current > config->speed_limit) {
            state->current_speed = (state->current_speed > 0) ? config->speed_limit : -config->speed_limit;
        }
    }
    
    // Calculate step interval based on current speed with consistent timing
    if (state->current_speed != 0) {
        int64_t abs_speed = (state->current_speed > 0) ? state->current_speed : -state->current_speed;
        
        // Ensure minimum speed for consistent timing - avoid very long intervals
        if (abs_speed < 10) abs_speed = 10; // Minimum 10 pps for reasonable timing
        
        state->step_interval_us = 1000000 / abs_speed; // Convert to microseconds
        if (state->step_interval_us < 100) state->step_interval_us = 100; // Minimum 100us interval
        if (state->step_interval_us > 100000) state->step_interval_us = 100000; // Maximum 100ms interval (10 pps)
    } else {
        state->step_interval_us = 100000; // 100ms when stopped (10 pps equivalent)
    }
    
    state->last_step_time_us = now;
    
    critical_section_exit(&g_encoder_system.lock);
    
    // Schedule next timer interrupt if moving
    if (state->current_speed != 0 && g_encoder_system.running) {
        if (g_timer_alarm > 0) {
            cancel_alarm(g_timer_alarm);
        }
        g_timer_alarm = add_alarm_in_us(state->step_interval_us, encoder_timer_callback, NULL, false);
    } else {
        // Stop timer when not moving
        if (g_timer_alarm > 0) {
            cancel_alarm(g_timer_alarm);
            g_timer_alarm = 0;
        }
    }
}

// Configuration functions
void encoder_set_mode(encoder_mode_t mode) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    g_encoder_system.config.mode = mode;
    // Reset motion when changing modes
    g_encoder_system.state.current_speed = 0;
    g_encoder_system.state.target_speed = 0;
    g_encoder_system.state.motion_state = MOTION_STATE_IDLE;
    critical_section_exit(&g_encoder_system.lock);
}

encoder_mode_t encoder_get_mode(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    encoder_mode_t mode = g_encoder_system.config.mode;
    critical_section_exit(&g_encoder_system.lock);
    return mode;
}

void encoder_set_speed_limit(int64_t speed_pps) {
    if (speed_pps < 0) speed_pps = 0;
    if (speed_pps > 100000) speed_pps = 100000; // Maximum 100kHz
    
    critical_section_enter_blocking(&g_encoder_system.lock);
    g_encoder_system.config.speed_limit = speed_pps;
    critical_section_exit(&g_encoder_system.lock);
}

int64_t encoder_get_speed_limit(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    int64_t speed = g_encoder_system.config.speed_limit;
    critical_section_exit(&g_encoder_system.lock);
    return speed;
}

void encoder_set_acceleration(int64_t accel_pps2) {
    if (accel_pps2 < 1) accel_pps2 = 1;
    
    critical_section_enter_blocking(&g_encoder_system.lock);
    g_encoder_system.config.acceleration = accel_pps2;
    critical_section_exit(&g_encoder_system.lock);
}

int64_t encoder_get_acceleration(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    int64_t accel = g_encoder_system.config.acceleration;
    critical_section_exit(&g_encoder_system.lock);
    return accel;
}

void encoder_set_deceleration(int64_t decel_pps2) {
    if (decel_pps2 < 1) decel_pps2 = 1;
    
    critical_section_enter_blocking(&g_encoder_system.lock);
    g_encoder_system.config.deceleration = decel_pps2;
    critical_section_exit(&g_encoder_system.lock);
}

int64_t encoder_get_deceleration(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    int64_t decel = g_encoder_system.config.deceleration;
    critical_section_exit(&g_encoder_system.lock);
    return decel;
}

// Position control functions  
void encoder_reset_position(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    g_encoder_system.state.position = 0;
    g_encoder_system.state.target_position = 0;
    g_encoder_system.state.index_counter = 0;
    critical_section_exit(&g_encoder_system.lock);
}

int64_t encoder_get_position(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    int64_t pos = g_encoder_system.state.position;
    critical_section_exit(&g_encoder_system.lock);
    return pos;
}

void encoder_move_relative(int64_t steps) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    g_encoder_system.state.target_position = g_encoder_system.state.position + steps;
    critical_section_exit(&g_encoder_system.lock);
    
    // Ensure motion starts with reasonable timing
    if (g_encoder_system.state.current_speed == 0) {
        // Start with initial timing for first step
        if (g_timer_alarm > 0) cancel_alarm(g_timer_alarm);
        g_timer_alarm = add_alarm_in_us(10000, encoder_timer_callback, NULL, false); // 10ms initial
    }
    
    // Start motion calculation
    encoder_calculate_motion();
}

void encoder_move_absolute(int64_t position) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    g_encoder_system.state.target_position = position;
    critical_section_exit(&g_encoder_system.lock);
    
    // Ensure motion starts with reasonable timing
    if (g_encoder_system.state.current_speed == 0) {
        // Start with initial timing for first step
        if (g_timer_alarm > 0) cancel_alarm(g_timer_alarm);
        g_timer_alarm = add_alarm_in_us(10000, encoder_timer_callback, NULL, false); // 10ms initial
    }
    
    // Start motion calculation  
    encoder_calculate_motion();
}

// Speed control functions
void encoder_set_target_speed(int64_t speed_pps) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    g_encoder_system.state.target_speed = speed_pps;
    critical_section_exit(&g_encoder_system.lock);
    
    // Ensure motion starts with reasonable timing
    if (g_encoder_system.state.current_speed == 0 && speed_pps != 0) {
        // Start with initial timing for first step
        if (g_timer_alarm > 0) cancel_alarm(g_timer_alarm);
        g_timer_alarm = add_alarm_in_us(10000, encoder_timer_callback, NULL, false); // 10ms initial
    }
    
    // Start motion calculation
    encoder_calculate_motion();
}

int64_t encoder_get_target_speed(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    int64_t speed = g_encoder_system.state.target_speed;
    critical_section_exit(&g_encoder_system.lock);
    return speed;
}

int64_t encoder_get_current_speed(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    int64_t speed = g_encoder_system.state.current_speed;
    critical_section_exit(&g_encoder_system.lock);
    return speed;
}

// Status functions
motion_state_t encoder_get_motion_state(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    motion_state_t state = g_encoder_system.state.motion_state;
    critical_section_exit(&g_encoder_system.lock);
    return state;
}

int8_t encoder_get_direction(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    int8_t dir = g_encoder_system.state.direction;
    critical_section_exit(&g_encoder_system.lock);
    return dir;
}

uint64_t encoder_get_index_count(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    uint64_t count = g_encoder_system.state.index_counter;
    critical_section_exit(&g_encoder_system.lock);
    return count;
}

bool encoder_is_moving(void) {
    critical_section_enter_blocking(&g_encoder_system.lock);
    bool moving = (g_encoder_system.state.current_speed != 0);
    critical_section_exit(&g_encoder_system.lock);
    return moving;
}