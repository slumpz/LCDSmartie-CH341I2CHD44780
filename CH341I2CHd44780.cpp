/* CH341_LCD_Standalone.cpp : Self-contained LCD-Smartie DLL Driver for CH341 I2C LCD
 *
 * This driver supports HD44780-based LCD displays connected via I2C using CH341 device
 * Compatible with LCD Smartie 5.6 64bit
 *
 * All dependencies are included and CH341 DLL is loaded dynamically
 */

#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>

// Return result string
static char result[256] = "";

// Driver identification
#define DRIVER_NAME "CH341 I2C LCD Standalone Driver V1.0"
#define USAGE "Usage: I2C_ADDRESS (hex, e.g., 0x27)"

// LCD Constants
#define CMD_CLEARDISPLAY    0x01
#define CMD_RETURNHOME      0x02
#define CMD_ENTRYMODESET    0x04
#define CMD_DISPLAYCONTROL  0x08
#define CMD_CURDISPSHIFT    0x10
#define CMD_FUNCTIONSET     0x20
#define CMD_SETCGRAMADDR    0x40
#define CMD_SETDDRAMADDR    0x80

// Entry mode flags
#define ENTRY_MODE_LEFT2RIGHT 0x02
#define ENTRY_MODE_AUTOSHIFT  0x01

// Display control flags
#define CONTROL_DISPLAYON   0x04
#define CONTROL_CURSORON    0x02
#define CONTROL_BLINKON     0x01

// Function set flags
#define FUNCTION_8BITMODE   0x10
#define FUNCTION_4BITMODE   0x00
#define FUNCTION_2LINE      0x08
#define FUNCTION_1LINE      0x00
#define FUNCTION_5x10DOTS   0x04
#define FUNCTION_5x8DOTS    0x00

// I2C LCD Pin mapping (PCF8574 based)
#define LCD_RS      0x01    // Register select bit
#define LCD_RW      0x02    // Read/Write bit
#define LCD_EN      0x04    // Enable bit
#define LCD_BACKLIGHT 0x08  // Backlight bit
#define LCD_D4      0x10    // Data bit 4
#define LCD_D5      0x20    // Data bit 5
#define LCD_D6      0x40    // Data bit 6
#define LCD_D7      0x80    // Data bit 7

// CH341 Constants
#define mCH341A_CMD_I2C_STREAM	0xAA
#define mCH341A_CMD_I2C_STM_STA	0x74
#define mCH341A_CMD_I2C_STM_STO	0x75
#define mCH341A_CMD_I2C_STM_OUT	0x80
#define mCH341A_CMD_I2C_STM_SET	0x60

// CH341 Function pointer types
typedef HANDLE (WINAPI *pCH341OpenDevice)(ULONG iIndex);
typedef void (WINAPI *pCH341CloseDevice)(ULONG iIndex);
typedef BOOL (WINAPI *pCH341SetStream)(ULONG iIndex, ULONG iMode);
typedef BOOL (WINAPI *pCH341StreamI2C)(ULONG iIndex, ULONG iWriteLength, void* iWriteBuffer, ULONG iReadLength, void* oReadBuffer);
typedef ULONG (WINAPI *pCH341GetVerIC)(ULONG iIndex);

// Global CH341 function pointers
static pCH341OpenDevice CH341OpenDevice = NULL;
static pCH341CloseDevice CH341CloseDevice = NULL;
static pCH341SetStream CH341SetStream = NULL;
static pCH341StreamI2C CH341StreamI2C = NULL;
static pCH341GetVerIC CH341GetVerIC = NULL;

// Global variables
static HMODULE ch341_dll = NULL;
static HANDLE ch341_handle = INVALID_HANDLE_VALUE;
static ULONG device_index = 0;
static uint8_t i2c_address = 0x27;  // Default I2C address
static uint8_t backlight_state = LCD_BACKLIGHT;
static int display_rows = 0;
static int display_cols = 0;
static int current_row = 0;
static int current_col = 0;

// Load CH341 DLL dynamically
static bool load_ch341_dll() {
    if (ch341_dll != NULL) return true;
    
    // Try different possible DLL names
    const char* dll_names[] = {
        "ch341dlla64.dll",
        "ch341dll.dll", 
        "CH341DLL.dll",
        NULL
    };
    
    for (int i = 0; dll_names[i] != NULL; i++) {
        ch341_dll = LoadLibraryA(dll_names[i]);
        if (ch341_dll != NULL) break;
    }
    
    if (ch341_dll == NULL) {
        return false;
    }
    
    // Get function pointers
    CH341OpenDevice = (pCH341OpenDevice)GetProcAddress(ch341_dll, "CH341OpenDevice");
    CH341CloseDevice = (pCH341CloseDevice)GetProcAddress(ch341_dll, "CH341CloseDevice");
    CH341SetStream = (pCH341SetStream)GetProcAddress(ch341_dll, "CH341SetStream");
    CH341StreamI2C = (pCH341StreamI2C)GetProcAddress(ch341_dll, "CH341StreamI2C");
    CH341GetVerIC = (pCH341GetVerIC)GetProcAddress(ch341_dll, "CH341GetVerIC");
    
    if (!CH341OpenDevice || !CH341CloseDevice || !CH341SetStream || !CH341StreamI2C) {
        FreeLibrary(ch341_dll);
        ch341_dll = NULL;
        return false;
    }
    
    return true;
}

static void unload_ch341_dll() {
    if (ch341_dll != NULL) {
        FreeLibrary(ch341_dll);
        ch341_dll = NULL;
    }
    CH341OpenDevice = NULL;
    CH341CloseDevice = NULL;
    CH341SetStream = NULL;
    CH341StreamI2C = NULL;
    CH341GetVerIC = NULL;
}

// I2C communication functions
static int i2c_write_byte(uint8_t data) {
    if (ch341_handle == INVALID_HANDLE_VALUE) return -1;
    
    uint8_t write_buf[3];
    write_buf[0] = (i2c_address << 1);  // I2C address with write bit
    write_buf[1] = data | backlight_state;  // Data with backlight state
    
    BOOL result = CH341StreamI2C(device_index, 2, write_buf, 0, NULL);
    return result ? 0 : -1;
}

static int i2c_write_bytes(const uint8_t* data, int len) {
    if (ch341_handle == INVALID_HANDLE_VALUE || len <= 0) return -1;
    
    uint8_t* write_buf = (uint8_t*)malloc(len + 1);
    if (!write_buf) return -1;
    
    write_buf[0] = (i2c_address << 1);  // I2C address with write bit
    for (int i = 0; i < len; i++) {
        write_buf[i + 1] = data[i] | backlight_state;
    }
    
    BOOL result = CH341StreamI2C(device_index, len + 1, write_buf, 0, NULL);
    free(write_buf);
    return result ? 0 : -1;
}

// LCD control functions
static void lcd_pulse_enable(uint8_t data) {
    i2c_write_byte(data | LCD_EN);
//    Sleep(1);
    i2c_write_byte(data & ~LCD_EN);
//    Sleep(1);
}

static void lcd_write_nibble(uint8_t nibble, bool is_data) {
    uint8_t data = (nibble & 0x0F) << 4;  // Move nibble to upper 4 bits
    
    if (is_data) {
        data |= LCD_RS;  // Set RS for data
    }
    // RW is always 0 for write operations
    
    lcd_pulse_enable(data);
}

static void lcd_write_byte(uint8_t value, bool is_data) {
    lcd_write_nibble((value >> 4) & 0x0F, is_data);  // Upper nibble
    lcd_write_nibble(value & 0x0F, is_data);         // Lower nibble
}

static void lcd_command(uint8_t cmd) {
    lcd_write_byte(cmd, false);
    if (cmd == CMD_CLEARDISPLAY || cmd == CMD_RETURNHOME) {
//        Sleep(2);  // These commands need more time
    } else {
//        Sleep(1);
    }
}

static void lcd_write_data(uint8_t data) {
    lcd_write_byte(data, true);
}

static int lcd_init() {
    if (ch341_handle == INVALID_HANDLE_VALUE) return -1;
    
    // Initial delay
    Sleep(50);
    
    // Initialize in 4-bit mode following HD44780 datasheet
    for (int i = 0; i < 3; i++) {
        lcd_write_nibble(0x03, false);
        Sleep(5);
    }
    
    // Switch to 4-bit mode
    lcd_write_nibble(0x02, false);
    Sleep(1);
    
    // Configure display
    lcd_command(CMD_FUNCTIONSET | FUNCTION_4BITMODE | FUNCTION_2LINE | FUNCTION_5x8DOTS);
    lcd_command(CMD_DISPLAYCONTROL | CONTROL_DISPLAYON);
    lcd_command(CMD_CLEARDISPLAY);
    lcd_command(CMD_ENTRYMODESET | ENTRY_MODE_LEFT2RIGHT);
    
    current_row = 0;
    current_col = 0;
    
    return 0;
}

static void lcd_set_cursor(int col, int row) {
    static const uint8_t row_offsets[] = {0x00, 0x40, 0x14, 0x54};
    
    if (row >= 4) row = 3;
    if (col >= display_cols) col = display_cols - 1;
    
    uint8_t address = row_offsets[row] + col;
    lcd_command(CMD_SETDDRAMADDR | address);
    
    current_row = row;
    current_col = col;
}

static void lcd_clear() {
    lcd_command(CMD_CLEARDISPLAY);
    current_row = 0;
    current_col = 0;
}

static void lcd_home() {
    lcd_command(CMD_RETURNHOME);
    current_row = 0;
    current_col = 0;
}

// Parse I2C address from parameter string
static uint8_t parse_i2c_address(const char* param) {
    if (param == NULL || strlen(param) == 0) {
        return 0x27;  // Default address
    }
    
    uint8_t addr = 0x27;  // Default
    if (strncmp(param, "0x", 2) == 0 || strncmp(param, "0X", 2) == 0) {
        sscanf_s(param + 2, "%hhx", &addr);
    } else {
        int temp = atoi(param);
        if (temp >= 0 && temp <= 127) {
            addr = (uint8_t)temp;
        }
    }
    
    return addr;
}

// Test I2C device presence
static bool test_i2c_device(uint8_t addr) {
    uint8_t test_data = 0x00;
    int result = i2c_write_byte(test_data);
    return (result == 0);
}

// Exported DLL Functions for LCD Smartie
extern "C" {

// Driver name
__declspec(dllexport) const char* __stdcall DISPLAYDLL_DriverName(void) {
    return DRIVER_NAME;
}

// Usage information
__declspec(dllexport) const char* __stdcall DISPLAYDLL_Usage(void) {
    return USAGE;
}

// Initialize display
__declspec(dllexport) char* __stdcall DISPLAYDLL_Init(const BYTE x_size, const BYTE y_size, const unsigned char* startparam, bool* ok) {
    *ok = false;
    
    display_cols = x_size;
    display_rows = y_size;
    
    // Parse I2C address from parameters
    if (startparam != NULL) {
        i2c_address = parse_i2c_address((const char*)startparam);
    }
    
    // Load CH341 DLL
    if (!load_ch341_dll()) {
        strcpy_s(result, sizeof(result), "Failed to load CH341 DLL (ch341dlla64.dll not found)");
        return result;
    }
    
    // Try to open CH341 device
    ch341_handle = CH341OpenDevice(device_index);
    if (ch341_handle == INVALID_HANDLE_VALUE) {
        strcpy_s(result, sizeof(result), "Failed to open CH341 device");
        unload_ch341_dll();
        return result;
    }
    
    // Set I2C mode (100KHz)
    if (!CH341SetStream(device_index, 0x02)) {
        CH341CloseDevice(device_index);
        ch341_handle = INVALID_HANDLE_VALUE;
        strcpy_s(result, sizeof(result), "Failed to set CH341 I2C mode");
        unload_ch341_dll();
        return result;
    }
    
    // Test I2C communication
    if (!test_i2c_device(i2c_address)) {
        CH341CloseDevice(device_index);
        ch341_handle = INVALID_HANDLE_VALUE;
        sprintf_s(result, sizeof(result), "No I2C device found at address 0x%02X", i2c_address);
        unload_ch341_dll();
        return result;
    }
    
    // Initialize LCD
    if (lcd_init() != 0) {
        CH341CloseDevice(device_index);
        ch341_handle = INVALID_HANDLE_VALUE;
        strcpy_s(result, sizeof(result), "Failed to initialize LCD");
        unload_ch341_dll();
        return result;
    }
    
    *ok = true;
    sprintf_s(result, sizeof(result), "CH341 I2C LCD initialized at 0x%02X", i2c_address);
    return result;
}

// Cleanup
__declspec(dllexport) void __stdcall DISPLAYDLL_Done(void) {
    if (ch341_handle != INVALID_HANDLE_VALUE) {
        CH341CloseDevice(device_index);
        ch341_handle = INVALID_HANDLE_VALUE;
    }
    unload_ch341_dll();
}

// Set backlight
__declspec(dllexport) void __stdcall DISPLAYDLL_SetBacklight(const bool on) {
    backlight_state = on ? LCD_BACKLIGHT : 0;
    if (ch341_handle != INVALID_HANDLE_VALUE) {
        i2c_write_byte(0x00);  // Update backlight state
    }
}

// Set contrast (not supported on most I2C LCDs)
__declspec(dllexport) void __stdcall DISPLAYDLL_SetContrast(const BYTE val) {
    // Most I2C LCD modules don't support software contrast control
    // This is a no-op for compatibility
}

// Set brightness (same as backlight for I2C LCDs)
__declspec(dllexport) void __stdcall DISPLAYDLL_SetBrightness(const BYTE val) {
    DISPLAYDLL_SetBacklight(val > 128);
}

// Write string to current position
__declspec(dllexport) void __stdcall DISPLAYDLL_Write(const unsigned char* str) {
    if (ch341_handle == INVALID_HANDLE_VALUE || str == NULL) return;
    
    while (*str && current_col < display_cols) {
        unsigned char c = *str++;
        
        // Handle special characters for custom chars (matching LCD2USB pattern)
        switch (c) {
            case 176: c = 0; break;
            case 158: c = 1; break;
            case 131: c = 2; break;
            case 132: c = 3; break;
            case 133: c = 4; break;
            case 134: c = 5; break;
            case 135: c = 6; break;
            case 136: c = 7; break;
        }
        
        lcd_write_data(c);
        current_col++;
    }
}

// Set cursor position (1-based coordinates)
__declspec(dllexport) void __stdcall DISPLAYDLL_SetPosition(const BYTE x, const BYTE y) {
    if (ch341_handle != INVALID_HANDLE_VALUE) {
        lcd_set_cursor(x - 1, y - 1);  // Convert to 0-based
    }
}

// Define custom character
__declspec(dllexport) void __stdcall DISPLAYDLL_CustomChar(const BYTE ascii, unsigned char* bitmap) {
    if (ch341_handle == INVALID_HANDLE_VALUE || ascii == 0 || ascii > 8) return;
    
    // Set CGRAM address for custom character
    lcd_command(CMD_SETCGRAMADDR | ((ascii - 1) * 8));
    
    // Write 8 bytes of character pattern
    for (int i = 0; i < 8; i++) {
        lcd_write_data(bitmap[i] & 0x1F);  // Only lower 5 bits are used
    }
    
    // Return to DDRAM
    lcd_set_cursor(current_col, current_row);
}

// Additional functions that might be called by LCD Smartie
__declspec(dllexport) void __stdcall DISPLAYDLL_Clear(void) {
    if (ch341_handle != INVALID_HANDLE_VALUE) {
        lcd_clear();
    }
}

__declspec(dllexport) void __stdcall DISPLAYDLL_Home(void) {
    if (ch341_handle != INVALID_HANDLE_VALUE) {
        lcd_home();
    }
}

} // extern "C"