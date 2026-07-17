/**
 * tcp_server.c
 *
 * A simple TCP echo server built from scratch using Berkeley sockets.
 * Handles multiple concurrent clients via forking.
 *
 * Usage: ./tcp_server [port]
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

#define DEFAULT_PORT 8080
#define BACKLOG 128
#define BUFFER_SIZE 4096

static volatile sig_atomic_t keep_running = 1;

static void handle_signal(int sig)
{
    if (sig == SIGINT || sig == SIGTERM)
        keep_running = 0;
}

static void reap_zombies(int sig)
{
    while (waitpid(-1, NULL, WNOHANG) > 0)
        ;
}

static int create_server_socket(int port)
{
    int server_fd;
    struct sockaddr_in addr;
    int opt = 1;

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0)
    {
        perror("socket");
        return -1;
    }

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
    {
        perror("setsockopt");
        close(server_fd);
        return -1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("bind");
        close(server_fd);
        return -1;
    }

    if (listen(server_fd, BACKLOG) < 0)
    {
        perror("listen");
        close(server_fd);
        return -1;
    }

    return server_fd;
}

static void handle_client(int client_fd, struct sockaddr_in *client_addr)
{
    char buf[BUFFER_SIZE];
    char client_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &client_addr->sin_addr, client_ip, sizeof(client_ip));
    printf("[+] New connection from %s:%d\n", client_ip, ntohs(client_addr->sin_port));

    ssize_t n;
    while ((n = read(client_fd, buf, sizeof(buf))) > 0)
    {
        printf("[%s:%d] received %zd bytes\n", client_ip, ntohs(client_addr->sin_port), n);
        if (write(client_fd, buf, n) != n)
        {
            perror("write");
            break;
        }
    }

    if (n < 0)
        perror("read");

    printf("[-] Connection closed from %s:%d\n", client_ip, ntohs(client_addr->sin_port));
    close(client_fd);
}

int main(int argc, char *argv[])
{
    int port = (argc > 1) ? atoi(argv[1]) : DEFAULT_PORT;
    if (port <= 0 || port > 65535)
    {
        fprintf(stderr, "Invalid port: %d\n", port);
        return 1;
    }

    struct sigaction sa_term;
    memset(&sa_term, 0, sizeof(sa_term));
    sa_term.sa_handler = handle_signal;
    sigaction(SIGINT, &sa_term, NULL);
    sigaction(SIGTERM, &sa_term, NULL);

    struct sigaction sa_chld;
    memset(&sa_chld, 0, sizeof(sa_chld));
    sa_chld.sa_handler = reap_zombies;
    sa_chld.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa_chld, NULL);

    int server_fd = create_server_socket(port);
    if (server_fd < 0)
        return 1;

    printf("[*] TCP echo server listening on port %d (PID: %d)\n", port, getpid());

    while (keep_running)
    {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &addr_len);

        if (client_fd < 0)
        {
            if (errno == EINTR)
                continue;
            perror("accept");
            break;
        }

        pid_t pid = fork();
        if (pid == 0)
        {
            close(server_fd);
            handle_client(client_fd, &client_addr);
            _exit(0);
        }
        else if (pid > 0)
        {
            close(client_fd);
        }
        else
        {
            perror("fork");
            close(client_fd);
        }
    }

    printf("\n[*] Shutting down server...\n");
    close(server_fd);
    return 0;
}
