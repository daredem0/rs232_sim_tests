#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#define UART_MEM_FILE "/tmp/uart_dce_mem"
#define UART_MEM_SIZE 128

typedef volatile struct {
    uint8_t RBR;     // 0x00
    uint8_t THR;     // 0x01
    uint8_t IER;     // 0x02
    uint8_t IIR;     // 0x03
    uint8_t FCR;     // 0x04
    uint8_t LCR;     // 0x05
    uint8_t MCR;     // 0x06
    uint8_t LSR;     // 0x07
    uint8_t MSR;     // 0x08
    uint8_t SCR;     // 0x09

    uint8_t RCK;     // 0x0A
    uint8_t TCK;     // 0x0B
    uint8_t XCK;     // 0x0C
} UART16550_Registers;

int main() {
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

    printf("UART mock DCE started. Waiting for data...\n");

    uint8_t prev_thr = 0;

    while (1) {
        // Detect write to THR (by the Python DTE)
        if (uart->THR != prev_thr) {
            printf("DCE received: 0x%02X (%c)\n", uart->THR, uart->THR);
            uart->RBR = uart->THR; // Echo back
            prev_thr = uart->THR;
        }

        usleep(100000); // 100 ms
    }

    return 0;
}
