#ifndef UART_COMMON_H
#define UART_COMMON_H

#include <stdint.h>

#define UART_MEM_SIZE 128

// UART register bits
#define DTR_BIT 0x01   // MCR bit 0
#define RTS_BIT 0x02   // MCR bit 1
#define DSR_BIT 0x20   // MSR bit 5
#define CTS_BIT 0x10   // MSR bit 4
#define DCD_BIT 0x80   // MSR bit 7

// UART memory-mapped layout
typedef volatile struct {
    uint8_t RBR;     // 0x00
    uint8_t THR;     // 0x01
    uint8_t IER;
    uint8_t IIR;
    uint8_t FCR;
    uint8_t LCR;
    uint8_t MCR;     // 0x06
    uint8_t LSR;
    uint8_t MSR;     // 0x08
    uint8_t SCR;
    uint8_t RCK;
    uint8_t TCK;
    uint8_t XCK;
    uint8_t READ_REG;   // 0x13
    uint8_t WRITE_REG;  // 0x14
    uint8_t TX_READY;   // 0x15
    uint8_t RX_READY;   // 0x16
} UART16550_Registers;

// Shared memory file paths
#define UART_FILE_DCE "/tmp/uart_dce_mem"
#define UART_FILE_DTE "/tmp/uart_dte_mem"

// Socket paths (DTE ↔ DCE)
#define SOCKET_PATH_DCE_TX "/tmp/dce_tx.sock"  // DTE → DCE
#define SOCKET_PATH_DCE_RX "/tmp/dce_rx.sock"  // DCE → DTE
#define SOCKET_PATH_DTE_TX SOCKET_PATH_DCE_RX
#define SOCKET_PATH_DTE_RX SOCKET_PATH_DCE_TX

#endif
