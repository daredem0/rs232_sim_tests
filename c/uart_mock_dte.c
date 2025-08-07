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
#include <poll.h>

#include "uart_common.h"

#define UART_MEM_SIZE 128
#define DTR_BIT 0x01   // MCR bit 0 (OUT)
#define RTS_BIT 0x02   // MCR bit 1 (OUT)
#define DSR_BIT 0x20   // MSR bit 5 (IN)
#define CTS_BIT 0x10   // MSR bit 4 (IN)
#define DCD_BIT 0x80   // MSR bit 7 (IN)

#define TX_SOCKET "/tmp/dce_rx.sock"  // DTE → DCE
#define RX_SOCKET "/tmp/dce_tx.sock"  // DTE ← DCE
#define UART_FILE "/tmp/uart_dte_mem"

volatile int running = 1;

void handle_sigterm(int sig) {
    running = 0;
}

// UART16550 register layout
typedef volatile struct {
    uint8_t RBR;     // 0x00
    uint8_t THR;     // 0x01
    uint8_t IER;
    uint8_t IIR;
    uint8_t FCR;
    uint8_t LCR;
    uint8_t MCR;     // 0x06 - DTR/RTS (OUT)
    uint8_t LSR;
    uint8_t MSR;     // 0x08 - DSR/DCD/CTS (IN)
    uint8_t SCR;
    uint8_t RCK;
    uint8_t TCK;
    uint8_t XCK;
} UART16550_Registers;

typedef enum {
    STATE_IDLE,
    STATE_WAIT_DCD,
    STATE_RECEIVING,
    STATE_WAIT_CTS,
    STATE_SENDING
} DTEState;

int connect_to_socket(const char *path) {
    int sock = socket(AF_UNIX, SOCK_STREAM | O_NONBLOCK, 0);
    if (sock < 0) {
        perror("socket");
        return -1;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, path, sizeof(addr.sun_path) - 1);

    while (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        if (errno == ENOENT || errno == ECONNREFUSED) {
            usleep(100000); // Wait and retry
            printf("Waiting for connect to socket: %s\n", path);
        } else {
            perror("connect");
            close(sock);
            return -1;
        }
    }

    printf("[DTE] Connected to socket: %s\n", path);
    return sock;
}

int main() {
    signal(SIGTERM, handle_sigterm);

    int fd = open(UART_FILE, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        perror("open uart file");
        return 1;
    }

    ftruncate(fd, UART_MEM_SIZE);
    UART16550_Registers *uart = (UART16550_Registers *)mmap(NULL, UART_MEM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (uart == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    printf("[DTE] UART mock started\n");

    int rx_sock = connect_to_socket(RX_SOCKET); // for receiving
    int tx_sock = connect_to_socket(TX_SOCKET); // for sending

    if (tx_sock < 0 || rx_sock < 0) {
        fprintf(stderr, "[DTE] Socket connection failed\n");
        goto cleanup;
    }

    DTEState state = STATE_IDLE;
    char pending_data = 0;

    while (running) {
        uint8_t msr = uart->MSR;

        // Handle DSR → DTR logic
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
                    // Check RX socket for incoming data
                    char ch;
                    int n = read(rx_sock, &ch, 1);
                    if (n > 0) {
                        pending_data = ch;
                        uart->MCR |= RTS_BIT;
                        printf("[DTE] Received '%c' from socket, setting RTS\n", ch);
                        state = STATE_WAIT_CTS;
                    }
                }
                break;

            case STATE_RECEIVING:       
                if (uart->THR != 0) {
                    char ch = uart->THR;
                    printf("[DTE] Received from UART: '%c'\n", ch);
                    uart->THR = 0;
                }
                break;

            case STATE_WAIT_CTS:
                if (msr & CTS_BIT) {
                    struct pollfd pfd;
                    pfd.fd = rx_sock;
                    pfd.events = POLLIN; 
                    do{
                        uart->RBR = pending_data;
                        printf("[DTE] CTS high — sending '%c'\n", pending_data);
                        int poll_result = poll(&pfd, 1, 500); // Wait up to 500ms
                        if (poll_result > 0 && (pfd.revents & POLLIN)) {
                            char ch;
                            int n = read(rx_sock, &ch, 1);
                            if (n > 0 ){
                                pending_data = n;
                            }
                            else{
                                pending_data = 0;
                            }
                        }
                    }
                    while(pending_data > 0);
                    uart->MCR &= ~RTS_BIT;
                    state = STATE_IDLE;
                }
                break;

            default:
                state = STATE_IDLE;
                break;
        }

        usleep(10000); // 10ms polling
    }

cleanup:
    close(tx_sock);
    close(rx_sock);
    munmap((void *)uart, UART_MEM_SIZE);
    close(fd);
    printf("[DTE] Exiting cleanly\n");
    return 0;
}
