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
    // Here you would implement the logic to get the current status of the encoder
    embeddedCliPrintf(cli, "Current encoder status: [placeholder]\r\n");
}

void onResetCommand(EmbeddedCli *cli, char *args, void *context) {
    // Here you would implement the logic to reset the encoder position
    embeddedCliPrintf(cli, "Encoder position reset to zero\r\n");
}

void onMoveCommand(EmbeddedCli *cli, char *args, void *context) {
    int64_t steps;

    // Validate and convert the argument to an integer
    if (!stringToInt64(args, &steps)) {
        embeddedCliPrintf(cli, "Invalid number of steps: %s\r\n", args);
        return;
    }

    // Here you would implement the logic to move the encoder by 'steps'
    embeddedCliPrintf(cli, "Moving encoder by %lld steps\r\n", steps);
}

void onSetCommand(EmbeddedCli *cli, char *args, void *context) {
    if (args == NULL) {
        embeddedCliPrint(cli, "No parameters provided. Usage: set <parameter> <value>\r\n");
        return;
    }

    // Get args[0] as parameter name and args[1] as value
    char *paramName = strtok(args, " ");
    char *paramValue = strtok(NULL, " ");

    if (paramName == NULL || paramValue == NULL) {
        embeddedCliPrint(cli, "Invalid parameters. Usage: set <parameter> <value>\r\n");
        return;
    }

    if (strcmp(paramName, "mode") == 0) {
        if (strcmp(paramValue, "position") == 0) {
            // placeholder for setting encoder to position mode
            embeddedCliPrint(cli, "Encoder mode set to position mode\r\n");
            return;
        } 
        
        if (strcmp(paramValue, "speed") == 0) {
            // placeholder for setting encoder to speed mode
            embeddedCliPrint(cli, "Encoder mode set to speed mode\r\n");
            return;
        } 
        
        // If we reach here, it means the parameter value is invalid
        embeddedCliPrintf(cli, "Unknown mode: %s. Valid modes are 'position' and 'speed'\r\n", paramValue);
    }

    if (strcmp(paramName, "speed_limit") == 0) {
        int64_t speedLimit;
        if (!stringToInt64(paramValue, &speedLimit)) {
            embeddedCliPrintf(cli, "Invalid speed limit: %s\r\n", paramValue);
            return;
        }

        // placeholder for setting encoder speed limit
        embeddedCliPrintf(cli, "Encoder speed limit set to %lld pulses per second\r\n", speedLimit);
        return;
    }
    
    if (strcmp(paramName, "acceleration") == 0) {
        int64_t acceleration;
        if (!stringToInt64(paramValue, &acceleration)) {
            embeddedCliPrintf(cli, "Invalid acceleration: %s\r\n", paramValue);
            return;
        }

        // placeholder for setting encoder acceleration
        embeddedCliPrintf(cli, "Encoder acceleration set to %lld pulses per second squared\r\n", acceleration);
        return;
    }

    if (strcmp(paramName, "deceleration") == 0) {
        int64_t deceleration;
        if (!stringToInt64(paramValue, &deceleration)) {
            embeddedCliPrintf(cli, "Invalid deceleration: %s\r\n", paramValue);
            return;
        }

        // placeholder for setting encoder deceleration
        embeddedCliPrintf(cli, "Encoder deceleration set to %lld pulses per second squared\r\n", deceleration);
        return;
    }

    // If we reach here, it means the parameter name is invalid
    embeddedCliPrintf(cli, "Unknown parameter: %s\r\n", paramName);
}

void onRebootCommand(EmbeddedCli *cli, char *args, void *context) {
    bool isUF2 = false;

    if (args != NULL && strcmp(args, "uf2") == 0) {
        isUF2 = true;
        embeddedCliPrintf(cli, "Rebooting into UF2 mode...\r\n");
    } else {
        embeddedCliPrintf(cli, "Rebooting system...\r\n");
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

    embeddedCliPrint(cli, "CLI initialized. Type 'help' for a list of commands.\r\n");
}

// Entry point of the program
int main() {
    stdio_init_all();

    // Configure encoder output pins
    gpio_init(ENCODER_NORMAL_PHASE_A_PIN);
    gpio_set_dir(ENCODER_NORMAL_PHASE_A_PIN, GPIO_OUT);
    gpio_init(ENCODER_NORMAL_PHASE_B_PIN);
    gpio_set_dir(ENCODER_NORMAL_PHASE_B_PIN, GPIO_OUT);
    gpio_init(ENCODER_NORMAL_INDEX_PIN);
    gpio_set_dir(ENCODER_NORMAL_INDEX_PIN, GPIO_OUT);
    gpio_init(ENCODER_INVERTED_PHASE_A_PIN);
    gpio_set_dir(ENCODER_INVERTED_PHASE_A_PIN, GPIO_OUT);
    gpio_init(ENCODER_INVERTED_PHASE_B_PIN);
    gpio_set_dir(ENCODER_INVERTED_PHASE_B_PIN, GPIO_OUT);
    gpio_init(ENCODER_INVERTED_INDEX_PIN);
    gpio_set_dir(ENCODER_INVERTED_INDEX_PIN, GPIO_OUT);

    // Wait for 2 seconds to allow the serial connection to establish
    sleep_ms(2000);

    // Set up the CLI
    setup_cli();

    // Main loop
    while (true) {
        // Process CLI commands (callback handles receiving characters)
        embeddedCliProcess(cli);
        sleep_us(10);
    }
}