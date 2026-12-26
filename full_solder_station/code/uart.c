// UART initialization only. The station firmware currently does not use
// the UART data-transfer helpers, so they are omitted to save program flash.
#include "uart.h"

void UART_Init(void)
{
    BAUD1CONbits.BRG16 = 1;
    TX1STAbits.BRGH = 1;
    TX1STAbits.SYNC = 0;

    // 9600 baud at Fosc = 32 MHz, BRGH=1, BRG16=1.
    SP1BRGL = 0x40;
    SP1BRGH = 0x03;

    TX1STAbits.TX9 = 0;
    RC1STAbits.RX9 = 0;
    RC1STAbits.CREN = 1;
    TX1STAbits.TXEN = 1;
    RC1STAbits.SPEN = 1;
}
