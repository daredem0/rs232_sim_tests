#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <signal.h>
#include <time.h>

#include "uart_common.h"

#define UART_MEM_SIZE 128
#define RTS_BIT 0x02   // MCR bit 1
#define DTR_BIT 0x01   // MCR bit 0
#define DSR_BIT 0x20   // MSR bit 5
#define CTS_BIT 0x10   // MSR bit 4
#define DCD_BIT 0x80   // MSR bit 7 (IN)

#define TX_SOCKET "/tmp/dce_tx.sock" // DTE → DCE
#define RX_SOCKET "/tmp/dce_rx.sock" // DCE → DTE
#define UART_FILE "/tmp/uart_dce_mem"

volatile int running = 1;

void handle_sigterm(int sig) {
    running = 0;
}

// UART16550 register layout (partial)
typedef volatile struct {
    uint8_t RBR;     // 0x00 - Receive Buffer Register
    uint8_t THR;     // 0x01 - Transmit Holding Register
    uint8_t IER;     // 0x02
    uint8_t IIR;     // 0x03
    uint8_t FCR;     // 0x04
    uint8_t LCR;     // 0x05
    uint8_t MCR;     // 0x06 - DTR/RTS (IN)
    uint8_t LSR;     // 0x07
    uint8_t MSR;     // 0x08 - DSR/CTS (OUT)
    uint8_t SCR;     // 0x09
    uint8_t RCK;     // 0x0A
    uint8_t TCK;     // 0x0B
    uint8_t XCK;     // 0x0C
} UART16550_Registers;

typedef enum {
    STATE_WAIT_RTS,
    STATE_WAIT_CTS_DELAY,
    STATE_READY,
} DCEState;

int create_socket_and_accept(const char *path) {
    int sock = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return -1;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, path, sizeof(addr.sun_path) - 1);

    unlink(path); // clean up old socket file

    if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(sock);
        return -1;
    }

    if (listen(sock, 1) < 0) {
        perror("listen");
        close(sock);
        return -1;
    }

    printf("[DCE] Waiting for connection on %s...\n", path);
    int client = accept(sock, NULL, NULL);
    if (client < 0) {
        perror("accept");
        close(sock);
        return -1;
    }

    close(sock); // only need one connection
    printf("[DCE] Connected on %s\n", path);
    return client;
}

int main() {
    signal(SIGTERM, handle_sigterm);

    // Map UART memory
    int fd = open(UART_FILE, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        perror("open uart file");
        return 1;
    }

    ftruncate(fd, UART_MEM_SIZE);
    UART16550_Registers *uart = (UART16550_Registers *)mmap(
        NULL, UART_MEM_SIZE, PROT_READ | PROT_WRITE,
        MAP_SHARED, fd, 0);

    if (uart == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    printf("[DCE] UART mock started.\n");

    // Create server sockets and accept connections
    int tx_sock = create_socket_and_accept(TX_SOCKET); // receive data from DTE
    int rx_sock = create_socket_and_accept(RX_SOCKET); // send data to DTE

    if (tx_sock < 0 || rx_sock < 0) {
        fprintf(stderr, "[DCE] Failed to set up sockets.\n");
        goto cleanup;
    }

    DCEState state = STATE_WAIT_RTS;
    struct timespec cts_delay = {0, 100 * 1000000}; // 500ms
    uart->MSR &= ~DSR_BIT;
    uart->MCR &= ~DTR_BIT;
    uart->MCR &= ~RTS_BIT;
    uart->MSR &= ~CTS_BIT;

    while (running) {
        uint8_t mcr = uart->MCR;
        if (mcr & DTR_BIT){          
            uart->MSR |= DSR_BIT;
        }
        else{
            uart->MSR &= ~DSR_BIT;
        }

        switch (state) {
            case STATE_WAIT_RTS:
                if (mcr & RTS_BIT) {
                    printf("[DCE] RTS high, delaying CTS...\n");
                    nanosleep(&cts_delay, NULL);
                    uart->MSR |= CTS_BIT;
                    state = STATE_READY;
                    printf("[DCE] CTS high, ready.\n");
                }
                break;

            case STATE_READY:
                // Receive data from DTE via THR
                if (uart->THR != 0) {
                    char ch = uart->THR;
                    write(tx_sock, &ch, 1);
                    printf("[DCE] TX ← '%c'\n", ch);
                    uart->THR = 0;
                }
                if(!(mcr & RTS_BIT)){
                    state = STATE_READY;
                    printf("[DCE] RTS deasserted, release CTS.\n");
                    uart->MSR &= ~CTS_BIT;
                    state = STATE_WAIT_RTS;
                }
                break;
        }

        usleep(1000); // 10ms polling
    }

cleanup:
    if (tx_sock >= 0) close(tx_sock);
    if (rx_sock >= 0) close(rx_sock);
    munmap((void *)uart, UART_MEM_SIZE);
    close(fd);

    unlink(TX_SOCKET);
    unlink(RX_SOCKET);

    printf("[DCE] Exiting cleanly.\n");
    return 0;
}
