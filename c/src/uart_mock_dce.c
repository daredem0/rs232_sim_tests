#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <string.h>
#include <poll.h>
#include <time.h>

#include "uart_common.h"
#include "uart_socket.h"
#include "ringbuffer.h"

extern volatile int running;


int main() {
    setup_signal_handler();

    int fd = open(UART_FILE_DCE, O_RDWR | O_CREAT, 0666);
    ftruncate(fd, UART_MEM_SIZE);
    UART16550_Registers *uart = mmap(NULL, UART_MEM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    LOG("[DCE] UART mock started");

    int tx_server = create_unix_server_socket(SOCKET_PATH_DCE_TX);
    int rx_server = create_unix_server_socket(SOCKET_PATH_DCE_RX);
    int tx_sock = accept_unix_socket(tx_server);
    int rx_sock = accept_unix_socket(rx_server);
    close(tx_server); close(rx_server);

    uint8_t tx_buf[FIFO_CAPACITY], rx_buf[FIFO_CAPACITY];
    Ringbuffer tx_fifo, rx_fifo;
    init_uart_fifos(&tx_fifo, &rx_fifo, tx_buf, rx_buf);

    uart->MSR &= ~(DSR_BIT | CTS_BIT);
    struct timespec cts_delay = {0, 100 * 1000000}; // 100ms

    typedef enum { STATE_IDLE, STATE_TX, STATE_RX } DCEState;
    DCEState state = STATE_IDLE;

    while (running) {
        if (uart->MCR & DTR_BIT) {
            uart->MSR |= DSR_BIT;
        } else {
            uart->MSR &= ~DSR_BIT;
        }
        uint8_t mcr = uart->MCR;

        struct pollfd pfd = { .fd = rx_sock, .events = POLLIN };

        switch (state) {
            case STATE_IDLE:
                if (mcr & RTS_BIT) {
                    LOG("[DCE] RTS high — delaying CTS");
                    nanosleep(&cts_delay, NULL);
                    uart->MSR |= CTS_BIT;
                    state = STATE_TX;
                } else if (poll(&pfd, 1, 50) > 0) {
                    state = STATE_RX;
                }
                break;

            case STATE_RX: {
                char ch;
                int n;
                while (poll(&pfd, 1, 50) > 0) {
                    n = read(rx_sock, &ch, 1);
                    RbPushBack(&tx_fifo, &ch);
                    LOG("[DCE] RX socket → queued '%c' to TX FIFO", ch);
                }
                if (tx_fifo.count > 0) {
                    uart->MSR |= DCD_BIT;
                    if (!uart->TX_READY) {
                        RbPopFront(&tx_fifo, &uart->WRITE_REG);
                        uart->TX_READY = 1;
                    }
                } else {
                    uart->MSR &= ~DCD_BIT;
                    state = STATE_IDLE;
                }
                break;
            }

            case STATE_TX:
                if (mcr & RTS_BIT) {
                    if (uart->RX_READY) {
                        RbPushBack(&rx_fifo, &uart->READ_REG);
                        uart->RX_READY = 0;
                        LOG("[DCE] RX_READY: pushed '%c' to RX FIFO", uart->READ_REG);
                    }

                    if (rx_fifo.count > 0) {
                        char out;
                        RbPopFront(&rx_fifo, &out);
                        write(tx_sock, &out, 1);
                        LOG("[DCE] TX FIFO → socket '%c'", out);
                    }
                }

                if (!(mcr & RTS_BIT)) {
                    uart->MSR &= ~CTS_BIT;
                    LOG("[DCE] RTS deasserted, CTS cleared");
                    state = STATE_IDLE;
                }
                break;
        }

        usleep(10000);
    }

    close(tx_sock); close(rx_sock);
    unlink(SOCKET_PATH_DCE_TX); unlink(SOCKET_PATH_DCE_RX);
    munmap((void *)uart, UART_MEM_SIZE);
    close(fd);
    LOG("[DCE] Exiting cleanly");
    return 0;
}
