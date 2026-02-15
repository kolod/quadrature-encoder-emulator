#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/sync.h"
#include "pico/bootrom.h"
#include "hardware/timer.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h"
#include "embedded_cli.h"
#include "board.h"
#include "encoder_core.h"
#include "encoder_core.h"

// Global CLI instance
EmbeddedCli *cli = NULL;

// Callback when characters are available in USB buffer
void on_chars_available(void *param) {
    while (true) {
        int c = getchar_timeout_us(0); // Non-blocking read
        if (c == PICO_ERROR_TIMEOUT) break; 
        embeddedCliReceiveChar(cli, (char) c);
    }
}

// Function to write a character to the CLI output
void writeChar(EmbeddedCli *embeddedCli, char c) {
    putchar(c);
}

// Simple printf function for CLI
void embeddedCliPrintf(EmbeddedCli *cli, const char *format, ...) {
    char buffer[128];
    va_list args;
    va_start(args, format);
    int len = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    // Check if string fitted in buffer else print error to stderr
    if (len < 0) {
        fprintf(stderr, "Error formatting the string\r\n");
        return;
    }

    // Call embeddedCliPrint with the formatted string
    embeddedCliPrint(cli, buffer);
}

bool stringToInt64(const char *str, int64_t *out) {
    char *endptr;
    int64_t value = strtoll(str, &endptr, 10);

    // Check if conversion was successful
    if (*endptr != '\0') return false; // Conversion failed

    *out = value;
    return true; // Conversion successful
}

void onStatusCommand(EmbeddedCli *cli, char *args, void *context) {
    encoder_mode_t mode = encoder_get_mode();
    int64_t position = encoder_get_position();
    int64_t current_speed = encoder_get_current_speed();
    int64_t target_speed = encoder_get_target_speed();
    int64_t speed_limit = encoder_get_speed_limit();
    motion_state_t motion_state = encoder_get_motion_state();
    int8_t direction = encoder_get_direction();
    bool running = encoder_is_running();
    
    const char* mode_str = (mode == ENCODER_MODE_POSITION) ? "Position" : "Speed";
    const char* motion_str;
    switch(motion_state) {
        case MOTION_STATE_IDLE: motion_str = "Idle"; break;
        case MOTION_STATE_ACCEL: motion_str = "Accelerating"; break;
        case MOTION_STATE_CONST: motion_str = "Constant Speed"; break;
        case MOTION_STATE_DECEL: motion_str = "Decelerating"; break;
        default: motion_str = "Unknown"; break;
    }
    
    embeddedCliPrintf(cli, "=== Encoder Status ===");
    embeddedCliPrintf(cli, "Mode: %s", mode_str);
    embeddedCliPrintf(cli, "Running: %s", running ? "Yes" : "No");
    embeddedCliPrintf(cli, "Position: %lld steps", position);
    embeddedCliPrintf(cli, "Current Speed: %lld pps", current_speed);
    embeddedCliPrintf(cli, "Target Speed: %lld pps", target_speed);
    embeddedCliPrintf(cli, "Speed Limit: %lld pps", speed_limit);
    embeddedCliPrintf(cli, "Motion State: %s", motion_str);
    embeddedCliPrintf(cli, "Direction: %s", (direction > 0) ? "Forward" : (direction < 0) ? "Reverse" : "Stopped");
}

void onResetCommand(EmbeddedCli *cli, char *args, void *context) {
    encoder_reset_position();
    embeddedCliPrintf(cli, "Encoder position reset to zero\n");
}

void onMoveCommand(EmbeddedCli *cli, char *args, void *context) {
    // When tokenizeArgs = true, args is actually an array of token pointers
    char **tokens = (char **)args;
    
    // Check if we have at least 1 token (steps/speed value)
    if (tokens == NULL || tokens[0] == NULL) {
        embeddedCliPrint(cli, "No steps provided. Usage: move <steps>\n");
        return;
    }

    int64_t steps;
    // Validate and convert the first token to an integer
    if (!stringToInt64(tokens[0], &steps)) {
        embeddedCliPrintf(cli, "Invalid number of steps: %s\n", tokens[0]);
        return;
    }

    encoder_mode_t mode = encoder_get_mode();
    if (mode == ENCODER_MODE_POSITION) {
        encoder_move_relative(steps);
        embeddedCliPrintf(cli, "Moving encoder by %lld steps\n", steps);
    } else {
        // In speed mode, treat 'steps' as target speed
        encoder_set_target_speed(steps);
        embeddedCliPrintf(cli, "Setting target speed to %lld pps\n", steps);
    }
}

void onSetCommand(EmbeddedCli *cli, char *args, void *context) {
    // When tokenizeArgs = true, args is actually an array of token pointers
    char **tokens = (char **)args;
    
    // Check if we have at least 2 tokens (parameter and value)
    if (tokens == NULL || tokens[0] == NULL || tokens[1] == NULL) {
        embeddedCliPrint(cli, "Invalid parameters. Usage: set <parameter> <value>\n");
        return;
    }

    // Check if encoder is currently moving - prevent parameter changes during motion
    int64_t current_speed = encoder_get_current_speed();
    if (current_speed != 0) {
        embeddedCliPrint(cli, "Cannot change parameters while encoder is moving. Stop motion first.\n");
        return;
    }

    char *paramName = tokens[0];
    char *paramValue = tokens[1];

    if (strcmp(paramName, "mode") == 0) {
        if (strcmp(paramValue, "position") == 0) {
            encoder_set_mode(ENCODER_MODE_POSITION);
            embeddedCliPrint(cli, "Encoder mode set to position mode\n");
            return;
        } 
        
        if (strcmp(paramValue, "speed") == 0) {
            encoder_set_mode(ENCODER_MODE_SPEED);
            embeddedCliPrint(cli, "Encoder mode set to speed mode\n");
            return;
        } 
        
        // If we reach here, it means the parameter value is invalid
        embeddedCliPrintf(cli, "Unknown mode: %s. Valid modes are 'position' and 'speed'\n", paramValue);
        return;
    }

    if (strcmp(paramName, "speed_limit") == 0) {
        int64_t speedLimit;
        if (!stringToInt64(paramValue, &speedLimit)) {
            embeddedCliPrintf(cli, "Invalid speed limit: %s\n", paramValue);
            return;
        }

        encoder_set_speed_limit(speedLimit);
        embeddedCliPrintf(cli, "Encoder speed limit set to %lld pulses per second\n", speedLimit);
        return;
    }
    
    if (strcmp(paramName, "acceleration") == 0) {
        int64_t acceleration;
        if (!stringToInt64(paramValue, &acceleration)) {
            embeddedCliPrintf(cli, "Invalid acceleration: %s\n", paramValue);
            return;
        }

        encoder_set_acceleration(acceleration);
        embeddedCliPrintf(cli, "Encoder acceleration set to %lld pulses per second squared\n", acceleration);
        return;
    }

    if (strcmp(paramName, "deceleration") == 0) {
        int64_t deceleration;
        if (!stringToInt64(paramValue, &deceleration)) {
            embeddedCliPrintf(cli, "Invalid deceleration: %s\n", paramValue);
            return;
        }

        encoder_set_deceleration(deceleration);
        embeddedCliPrintf(cli, "Encoder deceleration set to %lld pulses per second squared\n", deceleration);
        return;
    }

    // If we reach here, it means the parameter name is invalid
    embeddedCliPrintf(cli, "Unknown parameter: %s\n", paramName);
    return;
}

void onRebootCommand(EmbeddedCli *cli, char *args, void *context) {
    // When tokenizeArgs = true, args is actually an array of token pointers
    char **tokens = (char **)args;
    bool isUF2 = false;

    if (tokens != NULL && tokens[0] != NULL && strcmp(tokens[0], "uf2") == 0) {
        isUF2 = true;
        embeddedCliPrintf(cli, "Rebooting into UF2 mode...\n");
    } else {
        embeddedCliPrintf(cli, "Rebooting system...\n");
    }

    sleep_ms(1000); // Give time for the message to be sent before rebooting

    if (isUF2) {
        reset_usb_boot(0, 0);      // Reboot into UF2 mode
    } else {
        watchdog_reboot(0, 0, 0);  // Normal reboot
    }   
}

// Function to set up the CLI with the specified configuration
static inline void setup_cli() {
    // Set up callback for when characters are available
    stdio_set_chars_available_callback(on_chars_available, NULL);

    // Configure CLI
    EmbeddedCliConfig *config = embeddedCliDefaultConfig();
    config->invitation = "encoder> ";
    config->rxBufferSize = 128;
    config->cmdBufferSize = 128;
    config->historyBufferSize = 1024;
    config->maxBindingCount = 16;
    config->enableAutoComplete = true;

    // Create CLI instance
    cli = embeddedCliNew(config);
    cli->writeChar = writeChar;

    // Add custom command bindings
    embeddedCliAddBinding(cli, (CliCommandBinding){
        .name = "status",
        .help = "Print current status of the encoder",
        .tokenizeArgs = false,
        .context = NULL,
        .binding = onStatusCommand
    });

    embeddedCliAddBinding(cli, (CliCommandBinding){
        .name = "reset",
        .help = "Reset the encoder position to zero",
        .tokenizeArgs = false,
        .context = NULL,
        .binding = onResetCommand
    });

    embeddedCliAddBinding(cli, (CliCommandBinding){
        .name = "move",
        .help = "Move encoder by specified amount of steps. Usage: move <steps>",
        .tokenizeArgs = true,
        .context = NULL,
        .binding = onMoveCommand
    });

    embeddedCliAddBinding(cli, (CliCommandBinding){
        .name = "set",
        .help = "set <parameter> <value> - Set encoder parameter. Usage: set <parameter> <value>",
        .tokenizeArgs = true,
        .context = NULL,
        .binding = onSetCommand
    });

    embeddedCliAddBinding(cli, (CliCommandBinding){
        .name = "reboot",
        .help = "Reboot the system. Usage: reboot [uf2] - if 'uf2' is provided, reboots into UF2 mode",
        .tokenizeArgs = true,
        .context = NULL,
        .binding = onRebootCommand
    });

    embeddedCliPrint(cli, "CLI initialized. Type 'help' for a list of commands.\n");
}

// Entry point of the program
int main() {
    stdio_init_all();

    // Initialize encoder system (handles GPIO setup)
    encoder_init();

    // Wait for 2 seconds to allow the serial connection to establish
    sleep_ms(2000);

    // Set up the CLI
    setup_cli();
    
    // Start the encoder system
    encoder_start();

    // Main loop
    while (true) {
        // Process CLI commands (callback handles receiving characters)
        embeddedCliProcess(cli);
        sleep_us(10);
    }
}