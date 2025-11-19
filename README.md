# CH341 I2C LCD Driver

Windows DLL driver for controlling HD44780-based LCD displays via I2C using CH341 USB-to-I2C adapter chips. Implements the LCD-Smartie DLL interface for displaying information on I2C LCD modules (typically PCF8574-based expanders).

## Features

- Dynamic CH341 DLL loading (no static linking required)
- Supports standard HD44780 commands in 4-bit mode
- I2C address configurable (default: 0x27)
- Backlight control
- Custom character support
- Compatible with LCD-Smartie 5.6 64-bit

## Compilation

### Prerequisites

Install MSYS2 from https://www.msys2.org/

### Setup MSYS2 Environment

1. Open **UCRT64** terminal from MSYS2 (not MSYS2 or MINGW64)

2. Install the GCC toolchain:
```bash
pacman -S mingw-w64-ucrt-x86_64-gcc
```

### Build the Driver

**Option 1: Using Makefile (recommended)**
```bash
make
```

**Option 2: Direct compilation**
```bash
g++ -shared -o CH341I2CHd44780.dll CH341I2CHd44780.cpp -luser32
```

### Clean Build Artifacts
```bash
make clean
```

## Installation

1. Copy the compiled `CH341I2CHd44780.dll` to your LCD-Smartie installation directory
2. Ensure `ch341dlla64.dll` (CH341 driver) is installed on your system
3. Configure LCD-Smartie to use this driver

## Usage

### Driver Parameters

When initializing the driver in LCD-Smartie, you can specify the I2C address:

- **Hexadecimal format**: `0x27` (default for most PCF8574A modules)
- **Decimal format**: `39`
- **Common addresses**: `0x27`, `0x3F`, `0x20`, `0x38`

### Supported Display Sizes

- 16x2, 20x2 (2-row displays)
- 16x4, 20x4 (4-row displays)

## Hardware Requirements

- CH341A or CH341 USB-to-I2C adapter
- HD44780-based LCD with I2C backpack (PCF8574 or PCF8574A)
- CH341 Windows driver installed (ch341dlla64.dll)

## Pinout

The driver expects standard PCF8574 to HD44780 wiring:

| PCF8574 Pin | HD44780 Pin | Function |
|-------------|-------------|----------|
| P0          | RS          | Register Select |
| P1          | RW          | Read/Write |
| P2          | EN          | Enable |
| P3          | Backlight   | Backlight Control |
| P4          | D4          | Data 4 |
| P5          | D5          | Data 5 |
| P6          | D6          | Data 6 |
| P7          | D7          | Data 7 |

## Troubleshooting

**"Failed to load CH341 DLL"**
- Install the CH341 driver from WinChipHead
- Ensure `ch341dlla64.dll` is in your system PATH or application directory

**"No I2C device found at address 0x27"**
- Check I2C address with an I2C scanner
- Common alternative addresses: 0x3F, 0x20, 0x38
- Verify hardware connections

**Display shows garbage**
- Check that your LCD is HD44780-compatible
- Verify correct I2C address
- Ensure proper power supply to LCD

