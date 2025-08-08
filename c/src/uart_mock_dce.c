#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <time.h>
#include <string.h>
#include <poll.h>

#include "uart_common.h"
#include "uart_socket.h"
#include "ringbuffer.h"

volatile int running = 1;

void handle_sigterm(int sig) {
    running = 0;
}

typedef enum {
    STATE_IDLE,
    STATE_TX
} DCEState;

#define FIFO_CAPACITY 64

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

    // Initialize ringbuffers
    uint8_t tx_buf[FIFO_CAPACITY];
    uint8_t rx_buf[FIFO_CAPACITY];
    Ringbuffer tx_fifo, rx_fifo;
    RbInit(&tx_fifo, tx_buf, FIFO_CAPACITY, sizeof(uint8_t));
    RbInit(&rx_fifo, rx_buf, FIFO_CAPACITY, sizeof(uint8_t));

    uart->MSR &= ~(DSR_BIT | CTS_BIT);
    DCEState state = STATE_IDLE;
    struct timespec cts_delay = {0, 100 * 1000000}; // 100 ms

    while (running) {
        uint8_t mcr = uart->MCR;

        // DTR → DSR response
        if (mcr & DTR_BIT) {
            uart->MSR |= DSR_BIT;
        } else {
            uart->MSR &= ~DSR_BIT;
        }

        // RX socket → RX FIFO
        // char rx_ch;
        // int n = read(rx_sock, &rx_ch, 1);
        // if (n > 0) {
        //     RbPushBackWrap(&rx_fifo, &rx_ch);
        //     printf("[DCE] Received '%c' from DTE, queued in RX FIFO\n", rx_ch);
        // }
        struct pollfd pfd = { .fd = rx_sock, .events = POLLIN };

        switch (state) {
            case STATE_IDLE:
                if (mcr & RTS_BIT) {
                    printf("[DCE] RTS high — delay, then assert CTS\n");
                    nanosleep(&cts_delay, NULL);
                    uart->MSR |= CTS_BIT;
                    state = STATE_TX;
                }
                break;

            case STATE_TX:
                // TX FIFO → DTE
                uint8_t ch;
                if(mcr & RTS_BIT){
                    if(uart->RX_READY){
                        printf("[DCE] RX_READY set, reading byte from READ_REG %u\n", uart->READ_REG);
                        ch = uart->READ_REG;
                        RbPushBack(&rx_fifo, &ch);
                        uart->RX_READY = 0;
                    }
                }
                if (rx_fifo.count > 0){
                    uint8_t val; 
                    RbPopFront(&rx_fifo, &val);
                    write(tx_sock, &ch, 1);
                    printf("[DCE] TX sending %c via socket to DTE\n", val);
                }

                // When RTS is low, reset CTS and wait again
                if (!(mcr & RTS_BIT)) {
                    uart->MSR &= ~CTS_BIT;
                    printf("[DCE] RTS deasserted, setting CTS low\n");
                    state = STATE_IDLE;
                }
                break;
        }
        usleep(10000); // Polling delay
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