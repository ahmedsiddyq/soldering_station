#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include <stdbool.h>

#define LCD_I2C_ADDR     0x27u
#define LCD_COLS         16u
#define LCD_ROWS         2u

void display_init(void);

bool display_clear(void);
bool display_set_cursor(uint8_t col, uint8_t row);
bool display_write_char(char c);
bool display_write_string(const char *str);

bool display_display_on(bool on);
bool display_backlight(bool on);

bool display_write_number(uint16_t value);
bool display_write_number3(uint16_t value);

bool display_iron_temp(uint16_t iron_temp, bool show_setpoint);\n\nbool display_update(uint16_t iron_temp,
                    uint16_t air_temp,
                    uint8_t fan_speed);

#endif