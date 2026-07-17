# TCP/UDP Server from Scratch

Raw TCP and UDP server implementations in C using Berkeley sockets API from scratch. No external libraries beyond the standard libc and POSIX sockets.

## Features

### TCP Server
- Listens on a configurable port (default: 8080)
- Accepts multiple concurrent clients via `fork()`
- Echo service (sends back whatever the client sends)
- Proper signal handling to avoid zombie processes
- IPv4 and IPv6 support

### UDP Server
- Listens on a configurable port (default: 8081)
- Echo service with datagram-based communication
- Connectionless, handles multiple clients with a single socket
- Configurable buffer sizes

## Building

```bash
make
```

## Usage

### TCP Server
```bash
# Terminal 1: Start server
./bin/tcp_server 8080

# Terminal 2: Connect with netcat
nc localhost 8080

# Or use the test client
python -c "import socket; s=socket.socket(); s.connect(('localhost',8080)); s.sendall(b'hello'); print(s.recv(1024))"
```

### UDP Server
```bash
# Terminal 1: Start server
./bin/udp_server 8081

# Terminal 2: Send a datagram
echo "hello" | nc -u localhost 8081
```

## Project Structure

```
tcp-udp-server/
├── src/
│   ├── tcp_server.c  # TCP server implementation
│   └── udp_server.c  # UDP server implementation
├── Makefile
└── README.md
```
