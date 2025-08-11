#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <poll.h>
#include <string.h>
#include <sys/mman.h>

#include "uart_common.h"
#include "uart_socket.h"
#include "ringbuffer.h"

extern volatile int running;

int main() {
    setup_signal_handler();

    int fd = open(UART_FILE_DTE, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        perror("open");
        exit(EXIT_FAILURE);
    }

    if (ftruncate(fd, UART_MEM_SIZE) < 0) {
        perror("ftruncate");
        exit(EXIT_FAILURE);
    }

    UART16550_Registers *uart = mmap(NULL, UART_MEM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (uart == MAP_FAILED) {
        perror("mmap");
        exit(EXIT_FAILURE);
    }

    LOG("[DTE] UART mock started");

    int rx_sock = connect_to_unix_socket(SOCKET_PATH_DTE_RX);
    if (rx_sock < 0) {
        perror("connect_to_unix_socket");
        exit(EXIT_FAILURE);
    }

    int tx_sock = connect_to_unix_socket(SOCKET_PATH_DTE_TX);
    if (tx_sock < 0) {
        perror("connect_to_unix_socket");
        exit(EXIT_FAILURE);
    }

    uint8_t tx_buf[FIFO_CAPACITY], rx_buf[FIFO_CAPACITY];
    Ringbuffer tx_fifo, rx_fifo;
    init_uart_fifos(&tx_fifo, &rx_fifo, tx_buf, rx_buf);

    typedef enum { STATE_IDLE, STATE_RECEIVING, STATE_TX } DTEState;
    DTEState state = STATE_IDLE;
    char pending_data = 0;

    while (running) {
        if (uart->MSR & DSR_BIT) {
            uart->MCR |= DTR_BIT;
        } else {
            uart->MCR &= ~DTR_BIT;
        }        
        uint8_t msr = uart->MSR;

        switch (state) {
            case STATE_IDLE:
                if (msr & DCD_BIT) {
                    state = STATE_RECEIVING;
                    LOG("[DTE] DCD high — ready to receive");
                } else {
                    char ch;
                    int n = read(rx_sock, &ch, 1);
                    if (n > 0) {
                        pending_data = ch;
                        uart->MCR |= RTS_BIT;
                        LOG("[DTE] Socket → '%c', RTS set", ch);
                        state = STATE_TX;
                    } else if (n == 0) {
                        state = STATE_IDLE;
                    }
                }
                break;

            case STATE_RECEIVING:
                if(msr & DCD_BIT) {
                    if(uart->RX_READY){
                        uart->RX_READY = 0;
                        RbPushBack(&rx_fifo, &uart->READ_REG);
                        LOG("[DTE] RX_READY: pushed '%c' to RX FIFO", uart->READ_REG);
                    }
                    if (RbPopFront(&rx_fifo, &pending_data) == 0) {
                        write(tx_sock, &pending_data, 1);
                        LOG("[DTE] TX FIFO → socket '%c'", pending_data);
                    }
                }
                if(!msr & DCD_BIT){
                    state = STATE_IDLE;
                    LOG("[DTE] DCD deasserted, idle");
                }
                break;

            case STATE_TX:
                if (msr & CTS_BIT) {
                    struct pollfd pfd = { .fd = rx_sock, .events = POLLIN };
                    while (pending_data > 0) {
                        RbPushBack(&tx_fifo, &pending_data);
                        if (poll(&pfd, 1, 500) > 0) {
                            char ch;
                            int n = read(rx_sock, &ch, 1);
                            if (n > 0) {
                                pending_data = ch;
                                LOG("[DTE] CTS high — RX socket → '%c'", ch);
                            } else if (n == 0) {
                                LOG("[DTE] RX socket closed");
                                pending_data = 0;
                            }
                        } else {
                            pending_data = 0;
                        }
                    }

                    if (tx_fifo.count > 0) {
                        if (!uart->TX_READY) {
                            RbPopFront(&tx_fifo, &uart->WRITE_REG);
                            uart->TX_READY = 1;
                        }
                    } else {
                        uart->MCR &= ~RTS_BIT;
                        state = STATE_IDLE;
                    }
                }
                break;
        }

        usleep(10000);
    }

    close(tx_sock); close(rx_sock);
    munmap((void *)uart, UART_MEM_SIZE);
    close(fd);
    LOG("[DTE] Exiting cleanly");
    return 0;
}
