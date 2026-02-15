# Quadrature Encoder Emulator

A sophisticated quadrature encoder emulator built for the Raspberry Pi Pico (Waveshare RP2040-Zero). This project provides precise quadrature encoder signal generation with configurable parameters, making it ideal for testing encoder interfaces, motor control systems, and position feedback mechanisms.

## Features

- **Dual Output Channels**: Normal and inverted quadrature encoder signals
- **USB Serial Interface**: Interactive CLI for real-time control and monitoring
- **Multiple Operating Modes**: Position and speed-based encoder emulation  
- **Configurable Parameters**: Speed limits, acceleration, and deceleration control
- **Precise Signal Generation**: Hardware-timed outputs for accurate encoder simulation
- **Auto-Flash Support**: Automatic UF2 deployment to connected Pico boards in BOOTSEL mode

## Hardware Requirements

- **Waveshare RP2040-Zero** (or compatible RP2040 board)
- **USB Cable** for programming and serial communication
- **Target System** with quadrature encoder inputs for testing

### Pin Configuration

| Function         | Pin     | Description                  |
|------------------|---------|------------------------------|
| Normal Phase A   | GPIO 2  | Standard quadrature A signal |
| Normal Phase B   | GPIO 3  | Standard quadrature B signal |
| Normal Index     | GPIO 4  | Index pulse output           |
| Inverted Phase A | GPIO 5  | Inverted quadrature A signal |
| Inverted Phase B | GPIO 6  | Inverted quadrature B signal |
| Inverted Index   | GPIO 7  | Inverted index pulse         |
| Status LED       | GPIO 16 | WS2812 onboard LED           |

## Getting Started

### Prerequisites

- **Raspberry Pi Pico SDK** (v2.2.0)
- **CMake** (v3.13 or higher)
- **Ninja Build System**
- **ARM GCC Toolchain** (14.2 Rel1)

### Building the Project

1. **Clone the repository**:
   ```bash
   git clone https://github.com/kolod/quadrature-encoder-emulator.git
   cd quadrature-encoder-emulator
   ```

2. **Configure the build**:
   ```bash
   mkdir build && cd build
   cmake -G Ninja -DCMAKE_BUILD_TYPE=Release ..
   ```

3. **Build the project**:
   ```bash
   ninja
   ```
   
   The build system will automatically:
   - Compile the project
   - Generate `quadrature-encoder-emulator.uf2` 
   - Auto-copy to any connected Pico in BOOTSEL mode

### Flashing to Pico

#### Automatic Method (Recommended)
1. Hold **BOOTSEL** button while connecting Pico to USB
2. Run `ninja` in the build directory
3. The UF2 file will be automatically copied to the Pico

#### Manual Method
1. Hold **BOOTSEL** button while connecting Pico to USB
2. Copy `build/quadrature-encoder-emulator.uf2` to the **RPI-RP2** drive

## Usage

### CLI Interface

Connect to the Pico via USB serial (115200 baud) using your preferred terminal:

```bash
# Linux/macOS
screen /dev/ttyACM0 115200

# Windows (PowerShell)
[System.IO.Ports.SerialPort]::getportnames()
# Then connect using PuTTY or similar
```

### Available Commands

| Command | Description | Example |
|---------|-------------|---------|
| `help` | Show all available commands | `help` |
| `status` | Display current encoder status | `status` |
| `reset` | Reset encoder position to zero | `reset` |
| `move <steps>` | Move encoder by specified steps | `move 1000` |
| `set <param> <value>` | Configure encoder parameters | `set mode speed` |
| `reboot [uf2]` | Restart system (optionally to UF2) | `reboot uf2` |

### Configuration Parameters

#### Operating Modes
- **Position Mode**: `set mode position` - Step-by-step positioning
- **Speed Mode**: `set mode speed` - Continuous rotation with velocity control

#### Motion Parameters
- **Speed Limit**: `set speed_limit <pps>` - Maximum pulses per second
- **Acceleration**: `set acceleration <pps²>` - Acceleration rate 
- **Deceleration**: `set deceleration <pps²>` - Deceleration rate

### Example Usage Session

```
CLI initialized. Type 'help' for a list of commands.
> status
Encoder Status: Position Mode, Current Position: 0, Speed Limit: 1000 pps
> set mode speed
Encoder mode set to speed mode
> set speed_limit 5000
Encoder speed limit set to 5000 pulses per second
> move 2500
Moving encoder by 2500 steps
> reset
Encoder position reset to zero
```

## Project Structure

```
quadrature-encoder-emulator/
├── CMakeLists.txt              # Main build configuration
├── README.md                   # This file
├── LICENSE                     # MIT license
├── cmake/                      # Build utilities
│   ├── copy_uf2.cmake          # Auto-copy UF2 function
│   ├── copy_uf2_script.cmake   # Build-time copy script
│   └── pico_sdk_import.cmake   # SDK integration
├── include/                    # Header files
│   ├── board.h                 # Pin definitions
│   └── embedded_cli.h          # CLI library interface
├── src/                        # Source code
│   ├── main.c                  # Main application logic
│   └── embedded_cli.c          # CLI implementation
├── .vscode/                    # VS Code configuration
│   └── tasks.json              # Build tasks
└── build/                      # Build outputs (generated)
    ├── quadrature-encoder-emulator.elf
    ├── quadrature-encoder-emulator.hex
    └── quadrature-encoder-emulator.uf2
```

## Development

### Custom CMake Features

This project includes a custom CMake function that automatically detects Pico boards in BOOTSEL mode and copies the UF2 file for seamless development:

```cmake
# Enable automatic UF2 copy to connected Pico in BOOTSEL mode
copy_uf2_to_pico(quadrature-encoder-emulator)
```

### VS Code Integration

Pre-configured VS Code tasks are included:
- **Build + Copy UF2**: Compile and auto-flash in one step
- **Compile Project**: Build only  
- **Run Project**: Load via picotool
- **Flash**: Deploy via OpenOCD

## Contributing

1. Fork the repository
2. Create a feature branch (`git checkout -b feature/amazing-feature`)
3. Commit your changes (`git commit -m 'Add amazing feature'`)
4. Push to the branch (`git push origin feature/amazing-feature`)
5. Open a Pull Request

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

## Author

**Oleksandr Kolodkin** - *Initial work* - 2026

---

### Troubleshooting

**Build Issues:**
- Ensure Pico SDK is properly installed and `PICO_SDK_PATH` is set
- Verify CMake version is 3.13 or higher
- Check that Ninja build system is installed

**Serial Connection Problems:**
- Verify correct COM port/device path
- Ensure 115200 baud rate is set
- Try different terminal applications if needed

**Auto-Flash Not Working:**
- Confirm Pico is in BOOTSEL mode (hold button while connecting)
- Check that the device appears as "RPI-RP2" drive
- Manually copy UF2 file if automatic method fails

For additional support, please open an issue on the project repository.