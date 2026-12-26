#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include <stdbool.h>

// HD44780 16x2 LCD with PCF8574 I2C backpack (7-bit address).
#define LCD_I2C_ADDR 0x27u
#define LCD_COLS 16u
#define LCD_ROWS 2u

// Call after I2C1_Init().
void display_init(void);
bool display_clear(void);
bool display_set_cursor(uint8_t col, uint8_t row);
bool display_write_char(char c);
bool display_write_string(const char *str);
bool display_backlight(bool on);
bool display_display_on(bool on);
bool display_write_number3(uint16_t value);

// Update the iron field only; setpoint=true displays '*' at column 8.
bool display_iron_temp(uint16_t iron_temp, bool setpoint);
// Full station UI: temperatures 0..999, fan speed 0..100 percent.
bool display_update(uint16_t iron_temp, uint16_t air_temp, uint8_t fan_speed);

#endif
