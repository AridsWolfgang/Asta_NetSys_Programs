/**
 * udp_server.c
 *
 * A simple UDP echo server built from scratch using Berkeley sockets.
 * Connectionless — handles all clients through a single socket.
 *
 * Usage: ./udp_server [port]
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>

#define DEFAULT_PORT 8081
#define BUFFER_SIZE 65535

static volatile sig_atomic_t keep_running = 1;

static void handle_signal(int sig)
{
    if (sig == SIGINT || sig == SIGTERM)
        keep_running = 0;
}

int main(int argc, char *argv[])
{
    int port = (argc > 1) ? atoi(argv[1]) : DEFAULT_PORT;
    if (port <= 0 || port > 65535)
    {
        fprintf(stderr, "Invalid port: %d\n", port);
        return 1;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    int server_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (server_fd < 0)
    {
        perror("socket");
        return 1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("bind");
        close(server_fd);
        return 1;
    }

    printf("[*] UDP echo server listening on port %d (PID: %d)\n", port, getpid());

    char buf[BUFFER_SIZE];
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);

    while (keep_running)
    {
        addr_len = sizeof(client_addr);
        ssize_t n = recvfrom(server_fd, buf, sizeof(buf), 0,
                             (struct sockaddr *)&client_addr, &addr_len);
        if (n < 0)
        {
            if (errno == EINTR)
                continue;
            perror("recvfrom");
            break;
        }

        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
        printf("[%s:%d] received %zd bytes\n", client_ip, ntohs(client_addr.sin_port), n);

        ssize_t sent = sendto(server_fd, buf, n, 0,
                              (struct sockaddr *)&client_addr, addr_len);
        if (sent < 0)
        {
            perror("sendto");
            break;
        }
    }

    printf("\n[*] Shutting down UDP server...\n");
    close(server_fd);
    return 0;
}
