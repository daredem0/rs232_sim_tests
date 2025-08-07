#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <time.h>

#include "uart_common.h"
#include "uart_socket.h"

volatile int running = 1;

void handle_sigterm(int sig) {
    running = 0;
}

typedef enum {
    STATE_WAIT_RTS,
    STATE_READY
} DCEState;

int main() {
    signal(SIGTERM, handle_sigterm);

    int fd = open(UART_FILE_DCE, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        perror("open uart file");
        return 1;
    }

    ftruncate(fd, UART_MEM_SIZE);
    UART16550_Registers *uart = (UART16550_Registers *)mmap(NULL, UART_MEM_SIZE,
        PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (uart == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    printf("[DCE] UART mock started\n");

    int tx_server = create_unix_server_socket(SOCKET_PATH_DCE_TX);
    int rx_server = create_unix_server_socket(SOCKET_PATH_DCE_RX);
    if (tx_server < 0 || rx_server < 0) {
        fprintf(stderr, "[DCE] Failed to create sockets\n");
        goto cleanup;
    }

    int tx_sock = accept_unix_socket(tx_server);
    int rx_sock = accept_unix_socket(rx_server);
    if (tx_sock < 0 || rx_sock < 0) {
        fprintf(stderr, "[DCE] Failed to accept sockets\n");
        goto cleanup;
    }

    close(tx_server);
    close(rx_server);

    uart->MSR &= ~(DSR_BIT | CTS_BIT);
    DCEState state = STATE_WAIT_RTS;
    struct timespec cts_delay = {0, 100 * 1000000}; // 100 ms

    while (running) {
        uint8_t mcr = uart->MCR;

        // DTR → DSR response
        if (mcr & DTR_BIT) {
            uart->MSR |= DSR_BIT;
        } else {
            uart->MSR &= ~DSR_BIT;
        }

        switch (state) {
            case STATE_WAIT_RTS:
                if (mcr & RTS_BIT) {
                    printf("[DCE] RTS high — delay, then assert CTS\n");
                    nanosleep(&cts_delay, NULL);
                    uart->MSR |= CTS_BIT;
                    state = STATE_READY;
                }
                break;

            case STATE_READY:
                if (uart->THR != 0) {
                    char ch = uart->THR;
                    write(tx_sock, &ch, 1);
                    printf("[DCE] TX ← '%c'\n", ch);
                    uart->THR = 0;
                }
                if (!(mcr & RTS_BIT)) {
                    uart->MSR &= ~CTS_BIT;
                    printf("[DCE] RTS deasserted, CTS low\n");
                    state = STATE_WAIT_RTS;
                }
                break;
        }

        usleep(1000);
    }

cleanup:
    if (tx_sock >= 0) close(tx_sock);
    if (rx_sock >= 0) close(rx_sock);
    unlink(SOCKET_PATH_DCE_TX);
    unlink(SOCKET_PATH_DCE_RX);
    munmap((void *)uart, UART_MEM_SIZE);
    close(fd);
    printf("[DCE] Exiting cleanly\n");
    return 0;
}
