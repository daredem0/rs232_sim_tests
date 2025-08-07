#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <inttypes.h>

#define UART_MEM_FILE "/tmp/uart_dte_mem"
#define UART_MEM_SIZE 128

// Mocked register layout based on AXI UART16550 + extensions
typedef volatile struct {
    uint8_t RBR;     // 0x00 - Receiver Buffer Register (read)
    uint8_t THR;     // 0x00 - Transmitter Holding Register (write)
    uint8_t IER;     // 0x01 - Interrupt Enable Register
    uint8_t IIR;     // 0x02 - Interrupt Identification Register (read)
    uint8_t FCR;     // 0x02 - FIFO Control Register (write)
    uint8_t LCR;     // 0x03 - Line Control Register
    uint8_t MCR;     // 0x04 - Modem Control Register
    uint8_t LSR;     // 0x05 - Line Status Register
    uint8_t MSR;     // 0x06 - Modem Status Register
    uint8_t SCR;     // 0x07 - Scratch Register

    // Custom signal lines (mocked for serial extensions)
    uint8_t RCK;     // 0x08
    uint8_t TCK;     // 0x09
    uint8_t XCK;     // 0x0A
} UART16550_Registers;

int main() {
    // Open or create shared memory file
    int fd = open(UART_MEM_FILE, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        perror("open");
        exit(1);
    }

    if (ftruncate(fd, UART_MEM_SIZE) != 0) {
        perror("ftruncate");
        exit(1);
    }

    UART16550_Registers *uart = (UART16550_Registers *) mmap(
        NULL,
        UART_MEM_SIZE,
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        0
    );

    if (uart == MAP_FAILED) {
        perror("mmap");
        exit(1);
    }

    printf("UART mock DTE started. Waiting for data...\n");

    uint8_t prev_cts = 0;
    uint8_t prev_thr = 0;

    while (1) {
        // CTS bit is usually in MSR bit 4 (0x10)
        uint8_t cts = uart->MSR & 0x10;
        if (cts != prev_cts) {
            printf("CTS changed: %s\n", cts ? "ON" : "OFF");
            prev_cts = cts;
        }

        if (uart->THR != prev_thr) {
            printf("Received data: 0x%02X (%c)\n", uart->RBR, uart->RBR);
            prev_thr = uart->THR;

            // Echo it back
            uart->RBR = uart->THR;
        }

        usleep(100000); // 100 ms polling
    }

    return 0;
}
