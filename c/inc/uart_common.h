#ifndef UART_COMMON_H
#define UART_COMMON_H

#include <stdint.h>
#include <signal.h>
#include "ringbuffer.h"

#define UART_MEM_SIZE 128

#define DTR_BIT 0x01   // MCR
#define RTS_BIT 0x02   // MCR
#define CTS_BIT 0x10   // MSR
#define DSR_BIT 0x20   // MSR
#define DCD_BIT 0x80   // MSR

#define UART_FILE_DTE "/tmp/uart_dte_mem"
#define UART_FILE_DCE "/tmp/uart_dce_mem"

// Socket paths (DTE ↔ DCE)
#define SOCKET_PATH_DCE_TX "/tmp/dce_tx.sock"  // DTE → DCE
#define SOCKET_PATH_DCE_RX "/tmp/dce_rx.sock"  // DCE → DTE
#define SOCKET_PATH_DTE_TX SOCKET_PATH_DCE_RX
#define SOCKET_PATH_DTE_RX SOCKET_PATH_DCE_TX

#define FIFO_CAPACITY 64

#define LOG(fmt, ...) fprintf(stdout, fmt "\n", ##__VA_ARGS__)

typedef volatile struct {
    uint8_t RBR;
    uint8_t THR;
    uint8_t IER;
    uint8_t IIR;
    uint8_t FCR;
    uint8_t LCR;
    uint8_t MCR;
    uint8_t LSR;
    uint8_t MSR;
    uint8_t SCR;
    uint8_t RCK;
    uint8_t TCK;
    uint8_t XCK;
    uint8_t READ_REG;
    uint8_t WRITE_REG;
    uint8_t TX_READY;
    uint8_t RX_READY;
} UART16550_Registers;

void setup_signal_handler();
void update_dsr(UART16550_Registers *uart);
void init_uart_fifos(Ringbuffer *tx, Ringbuffer *rx, uint8_t *tx_buf, uint8_t *rx_buf);

#endif
