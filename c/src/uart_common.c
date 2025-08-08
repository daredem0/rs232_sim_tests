#include "uart_common.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

volatile int running = 1;

void handle_sigterm(int sig) {
    running = 0;
}

void setup_signal_handler() {
    signal(SIGTERM, handle_sigterm);
}

void update_dsr(UART16550_Registers *uart) {
    if (uart->MCR & DTR_BIT) {
        uart->MSR |= DSR_BIT;
    } else {
        uart->MSR &= ~DSR_BIT;
    }
}

void init_uart_fifos(Ringbuffer *tx, Ringbuffer *rx, uint8_t *tx_buf, uint8_t *rx_buf) {
    RbInit(tx, tx_buf, FIFO_CAPACITY, sizeof(uint8_t));
    RbInit(rx, rx_buf, FIFO_CAPACITY, sizeof(uint8_t));
}
