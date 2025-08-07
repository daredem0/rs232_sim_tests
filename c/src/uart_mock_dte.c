#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <poll.h>
#include <string.h>
#include <stdbool.h>

#include "uart_common.h"
#include "uart_socket.h"
#include "ringbuffer.h"

volatile int running = 1;

void handle_sigterm(int sig) {
    running = 0;
}

typedef enum {
    STATE_IDLE,
    STATE_RECEIVING,
    STATE_WAIT_CTS
} DTEState;

// FIFO size
#define FIFO_CAPACITY 64

int main() {
    signal(SIGTERM, handle_sigterm);

    int fd = open(UART_FILE_DTE, O_RDWR | O_CREAT, 0666);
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

    printf("[DTE] UART mock started\n");

    int rx_sock = connect_to_unix_socket(SOCKET_PATH_DTE_RX);
    int tx_sock = connect_to_unix_socket(SOCKET_PATH_DTE_TX);
    if (rx_sock < 0 || tx_sock < 0) {
        fprintf(stderr, "[DTE] Failed to connect to sockets\n");
        goto cleanup;
    }

    // === Initialize Ringbuffers ===
    uint8_t tx_buf[FIFO_CAPACITY];  // what we transmit
    uint8_t rx_buf[FIFO_CAPACITY];  // what we receive
    Ringbuffer tx_fifo, rx_fifo;
    RbInit(&tx_fifo, tx_buf, FIFO_CAPACITY, sizeof(uint8_t));
    RbInit(&rx_fifo, rx_buf, FIFO_CAPACITY, sizeof(uint8_t));

    DTEState state = STATE_IDLE;
    char pending_data = 0;

    while (running) {
        uint8_t msr = uart->MSR;

        // DSR → DTR logic
        if (msr & DSR_BIT) {
            uart->MCR |= DTR_BIT;
        } else {
            uart->MCR &= ~DTR_BIT;
        }

        switch (state) {
            case STATE_IDLE:
                if (msr & DCD_BIT) {
                    state = STATE_RECEIVING;
                    printf("[DTE] DCD high — ready to receive\n");
                } else {
                    char ch;
                    int n = read(rx_sock, &ch, 1);
                    if (n > 0) {
                        pending_data = ch;
                        uart->MCR |= RTS_BIT;
                        printf("[DTE] RX socket → '%c', setting RTS\n", ch);
                        state = STATE_WAIT_CTS;
                    }
                }
                break;

            case STATE_RECEIVING:
                // Poll FIFO instead of THR
                if (RbPopFront(&tx_fifo, &pending_data) == 0) {
                    printf("[DTE] TX FIFO → '%c'\n", pending_data);
                    write(tx_sock, &pending_data, 1);
                }
                break;

            case STATE_WAIT_CTS:
                if (msr & CTS_BIT) {
                    struct pollfd pfd = { .fd = rx_sock, .events = POLLIN };
                    while(pending_data > 0){
                        RbPushBack(&rx_fifo, &pending_data);
                        int poll_result = poll(&pfd, 1, 500);
                        if (poll_result > 0 && (pfd.revents & POLLIN)) {
                            char ch;
                            int n = read(rx_sock, &ch, 1);
                            if (n > 0) {
                                printf("[DTE] CTS high — queued '%c' to RX FIFO\n", pending_data);
                                pending_data = ch;
                            } else {
                                pending_data = 0;
                            }
                        } else {
                            pending_data = 0;
                        }
                    }
                    if (rx_fifo.count > 0){
                        printf("rx_fifo.count: %zu", rx_fifo.count);
                        if(!uart->TX_READY){
                            RbPopFront(&rx_fifo, &uart->WRITE_REG);
                            uart->TX_READY = 0x01;
                        }
                    }
                    else{
                        uart->MCR &= ~RTS_BIT;
                        state = STATE_IDLE;
                    }
                }
                break;
        }

        usleep(10000);
    }

cleanup:
    close(tx_sock);
    close(rx_sock);
    munmap((void *)uart, UART_MEM_SIZE);
    close(fd);
    printf("[DTE] Exiting cleanly\n");
    return 0;
}
