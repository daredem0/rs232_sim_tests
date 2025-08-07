#ifndef UART_SOCKET_H
#define UART_SOCKET_H

int connect_to_unix_socket(const char *path);
int create_unix_server_socket(const char *path);
int accept_unix_socket(int server_fd);

#endif
