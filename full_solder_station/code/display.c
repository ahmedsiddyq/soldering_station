#include "display.h"
#include "i2c1.h"
#include <xc.h>

// PCF8574 backpack pin mapping
#define LCD_RS          0x01u
#define LCD_RW          0x02u
#define LCD_EN          0x04u
#define LCD_BL          0x08u

// P4..P7 -> LCD D4..D7
#define LCD_CMD_CLEAR       0x01u
#define LCD_CMD_HOME        0x02u
#define LCD_CMD_ENTRY       0x06u
#define LCD_CMD_DISPLAY     0x08u
#define LCD_CMD_FUNCTION    0x28u
#define LCD_CMD_DDRAM       0x80u

#define LCD_DISPLAY_ON      0x04u

static uint8_t s_backlight = LCD_BL;
static uint8_t s_display_ctrl = LCD_DISPLAY_ON;

static bool lcd_expander_write(uint8_t data)
{
    return I2C1_WriteByte(
        LCD_I2C_ADDR,
        (uint8_t)(data | s_backlight)
    );
}

// Send upper 4 bits through the PCF8574
static bool lcd_write_nibble(uint8_t data)
{
    if (!lcd_expander_write(data | LCD_EN))
        return false;

    __delay_us(1);

    if (!lcd_expander_write(data & (uint8_t)~LCD_EN))
        return false;

    __delay_us(50);

    return true;
}

// Send one byte in two 4-bit transfers
static bool lcd_send(uint8_t data, bool is_data)
{
    uint8_t mode = is_data ? LCD_RS : 0u;

    uint8_t high = (data & 0xF0u) | mode;
    uint8_t low  = ((data << 4) & 0xF0u) | mode;

    if (!lcd_write_nibble(high))
        return false;

    return lcd_write_nibble(low);
}

static bool lcd_command(uint8_t cmd)
{
    if (!lcd_send(cmd, false))
        return false;

    if (cmd == LCD_CMD_CLEAR || cmd == LCD_CMD_HOME)
    {
        __delay_ms(2);
    }

    return true;
}

// --------------------------------------------------
// Initialization
// --------------------------------------------------

void display_init(void)
{
    s_backlight = LCD_BL;
    s_display_ctrl = LCD_DISPLAY_ON;

    __delay_ms(50);

    lcd_expander_write(0x00u);

    // HD44780 initialization sequence
    lcd_write_nibble(0x30u);
    __delay_ms(5);

    lcd_write_nibble(0x30u);
    __delay_us(150);

    lcd_write_nibble(0x30u);
    __delay_us(150);

    // Switch to 4-bit mode
    lcd_write_nibble(0x20u);

    // 4-bit, 2 lines, 5x8 font
    lcd_command(LCD_CMD_FUNCTION);

    // Display off
    lcd_command(LCD_CMD_DISPLAY);

    lcd_command(LCD_CMD_CLEAR);

    // Increment cursor, no display shift
    lcd_command(LCD_CMD_ENTRY);

    // Display on, cursor off
    lcd_command(LCD_CMD_DISPLAY | s_display_ctrl);
}

// --------------------------------------------------
// Basic functions
// --------------------------------------------------

bool display_clear(void)
{
    return lcd_command(LCD_CMD_CLEAR);
}

bool display_set_cursor(uint8_t col, uint8_t row)
{
    if (col >= LCD_COLS || row >= LCD_ROWS)
        return false;

    uint8_t addr = (row == 0u) ? 0x00u : 0x40u;

    return lcd_command(
        LCD_CMD_DDRAM | (addr + col)
    );
}

bool display_write_char(char c)
{
    return lcd_send((uint8_t)c, true);
}

bool display_write_string(const char *str)
{
    if (!str)
        return false;

    while (*str)
    {
        if (!display_write_char(*str++))
            return false;
    }

    return true;
}

bool display_display_on(bool on)
{
    if (on)
        s_display_ctrl |= LCD_DISPLAY_ON;
    else
        s_display_ctrl &= (uint8_t)~LCD_DISPLAY_ON;

    return lcd_command(
        LCD_CMD_DISPLAY | s_display_ctrl
    );
}

bool display_backlight(bool on)
{
    s_backlight = on ? LCD_BL : 0u;

    return lcd_expander_write(0x00u);
}

// --------------------------------------------------
// Number functions
// --------------------------------------------------

// Always writes exactly 3 digits: 005, 025, 350
bool display_write_number3(uint16_t value)
{
    if (value > 999u)
        return false;

    uint8_t hundreds = 0;
    uint8_t tens = 0;

    while (value >= 100u) {
        value -= 100u;
        hundreds++;
    }
    while (value >= 10u) {
        value -= 10u;
        tens++;
    }

    char h = (char)('0' + hundreds);
    char t = (char)('0' + tens);
    char u = (char)('0' + value);

    if (!display_write_char(h))
        return false;

    if (!display_write_char(t))
        return false;

    return display_write_char(u);
}

// Variable-length number, without leading zeros
bool display_write_number(uint16_t value)
{
    char buf[5];
    uint8_t i = sizeof(buf);

    do
    {
        buf[--i] = '0' + (value % 10u);
        value /= 10u;

    } while (value && i);

    while (i < sizeof(buf))
    {
        if (!display_write_char(buf[i++]))
            return false;
    }

    return true;
}

// --------------------------------------------------
// Soldering station display
// --------------------------------------------------

bool display_iron_temp(uint16_t iron_temp, bool show_setpoint)
{
    bool ok = true;

    if (iron_temp > 999u)
        iron_temp = 999u;

    ok = display_set_cursor(5, 0) && ok;
    ok = display_write_number3(iron_temp) && ok;

    // Column 8 separates IRON from AIR; mark setpoint display there.
    ok = display_set_cursor(8, 0) && ok;
    ok = display_write_char(show_setpoint ? '*' : ' ') && ok;

    return ok;
}


bool display_update(uint16_t iron_temp,
                    uint16_t air_temp,
                    uint8_t fan_speed)
{
    bool ok = true;

    if (iron_temp > 999u)
        iron_temp = 999u;

    if (air_temp > 999u)
        air_temp = 999u;

    if (fan_speed > 100u)
        fan_speed = 100u;

    // Row 0: IRON:250 AIR:350
    ok = display_set_cursor(0, 0) && ok;
    ok = display_write_string("IRON:") && ok;
    ok = display_write_number3(iron_temp) && ok;

    ok = display_set_cursor(9, 0) && ok;
    ok = display_write_string("AIR:") && ok;
    ok = display_write_number3(air_temp) && ok;

    // Row 1: FAN:075% aligned under AIR on the right
    ok = display_set_cursor(9, 1) && ok;
    ok = display_write_string("FAN:") && ok;
    ok = display_write_number3(fan_speed) && ok;

    return ok;
}