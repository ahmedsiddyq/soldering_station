#include "display.h"
#include "i2c1.h"

// Typical PCF8574 backpack: P0=RS, P1=RW, P2=EN, P3=BL,
// P4..P7=D4..D7. RW is always held low.
#define LCD_RS 0x01u
#define LCD_EN 0x04u
#define LCD_BL 0x08u

static uint8_t s_backlight = LCD_BL;
static uint8_t s_display_on = 1u;

static bool expander_write(uint8_t value)
{
    return I2C1_WriteByte(LCD_I2C_ADDR, (uint8_t)(value | s_backlight));
}

static bool lcd_nibble(uint8_t value)
{
    if (!expander_write(value & (uint8_t)~LCD_EN)) return false;
    if (!expander_write(value | LCD_EN)) return false;
    __delay_us(1);
    if (!expander_write(value & (uint8_t)~LCD_EN)) return false;
    __delay_us(50);
    return true;
}

static bool lcd_send(uint8_t value, bool data)
{
    uint8_t mode = data ? LCD_RS : 0u;
    if (!lcd_nibble((value & 0xF0u) | mode)) return false;
    return lcd_nibble(((value << 4) & 0xF0u) | mode);
}

static bool lcd_command(uint8_t cmd)
{
    if (!lcd_send(cmd, false)) return false;
    if (cmd == 0x01u || cmd == 0x02u) __delay_ms(2);
    return true;
}

bool display_clear(void)
{
    return lcd_command(0x01u);
}

bool display_set_cursor(uint8_t col, uint8_t row)
{
    if (col >= LCD_COLS || row >= LCD_ROWS) return false;
    return lcd_command((uint8_t)(0x80u | ((row ? 0x40u : 0u) + col)));
}

bool display_write_char(char c)
{
    return lcd_send((uint8_t)c, true);
}

bool display_write_string(const char *str)
{
    if (!str) return false;
    while (*str) {
        if (!display_write_char(*str++)) return false;
    }
    return true;
}

bool display_backlight(bool on)
{
    s_backlight = on ? LCD_BL : 0u;
    return expander_write(0u);
}

bool display_display_on(bool on)
{
    s_display_on = on ? 1u : 0u;
    return lcd_command((uint8_t)(0x08u | (s_display_on ? 0x04u : 0u)));
}

bool display_write_number3(uint16_t value)
{
    if (value > 999u) return false;
    if (!display_write_char((char)('0' + value / 100u))) return false;
    if (!display_write_char((char)('0' + (value / 10u) % 10u))) return false;
    return display_write_char((char)('0' + value % 10u));
}

bool display_iron_temp(uint16_t iron_temp, bool setpoint)
{
    if (iron_temp > 999u) iron_temp = 999u;
    if (!display_set_cursor(5u, 0u)) return false;
    if (!display_write_number3(iron_temp)) return false;
    return display_write_char(setpoint ? '*' : ' ');
}

bool display_update(uint16_t iron_temp, uint16_t air_temp, uint8_t fan_speed)
{
    if (air_temp > 999u) air_temp = 999u;
    if (fan_speed > 100u) fan_speed = 100u;
    if (!display_iron_temp(iron_temp, false)) return false;
    if (!display_set_cursor(13u, 0u)) return false;
    if (!display_write_number3(air_temp)) return false;
    if (!display_set_cursor(13u, 1u)) return false;
    return display_write_number3(fan_speed);
}

void display_init(void)
{
    s_backlight = LCD_BL;
    s_display_on = 1u;
    __delay_ms(50);
    expander_write(0u);
    lcd_nibble(0x30u);
    __delay_ms(5);
    lcd_nibble(0x30u);
    __delay_us(150);
    lcd_nibble(0x30u);
    __delay_us(150);
    lcd_nibble(0x20u);
    lcd_command(0x28u); // 4-bit, two lines
    lcd_command(0x08u); // display off
    display_clear();
    lcd_command(0x06u); // increment, no shift
    display_display_on(true);

    // Fixed labels. Dashes indicate channels not yet connected.
    display_set_cursor(0u, 0u);
    display_write_string("IRON:--- AIR:---");
    display_set_cursor(0u, 1u);
    display_write_string("         FAN:---");
}
