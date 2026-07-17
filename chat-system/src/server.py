"""
Chat Server
============
A multithreaded TCP chat server that manages user registrations,
message broadcasting, private messaging, and user listing.
"""

import socket
import threading
import datetime
import argparse
import signal

DEFAULT_PORT = 9000
BACKLOG = 128


class ChatServer:
    """
    Manages connected clients and message routing.
    Each client runs in its own receive thread.
    """

    def __init__(self, host: str = "0.0.0.0", port: int = DEFAULT_PORT):
        self.host = host
        self.port = port
        self.server_socket: socket.socket = None
        self.clients: dict[str, socket.socket] = {}
        self.lock = threading.Lock()
        self.running = True

    def log(self, message: str) -> None:
        """Print a timestamped server log message."""
        timestamp = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
        print(f"[{timestamp}] {message}")

    def broadcast(self, message: str, sender_name: str = None) -> None:
        """Send a message to all connected clients. Exclude sender if named."""
        timestamp = datetime.datetime.now().strftime("%H:%M:%S")
        full_msg = f"[{timestamp}] {message}"
        dead_clients = []
        with self.lock:
            for name, sock in self.clients.items():
                if name == sender_name:
                    continue
                try:
                    sock.sendall((full_msg + "\n").encode("utf-8"))
                except Exception:
                    dead_clients.append(name)
        for name in dead_clients:
            self.remove_client(name)

    def send_private(self, sender: str, recipient: str, message: str) -> bool:
        """Send a private whisper from sender to recipient."""
        timestamp = datetime.datetime.now().strftime("%H:%M:%S")
        with self.lock:
            if recipient not in self.clients:
                return False
            try:
                self.clients[recipient].sendall(
                    f"[{timestamp}] [whisper from {sender}] {message}\n".encode("utf-8")
                )
                self.clients[sender].sendall(
                    f"[{timestamp}] [whisper to {recipient}] {message}\n".encode("utf-8")
                )
                return True
            except Exception:
                self.remove_client(recipient)
                return False

    def remove_client(self, name: str) -> None:
        """Remove a disconnected client and notify others."""
        with self.lock:
            if name in self.clients:
                try:
                    self.clients[name].close()
                except Exception:
                    pass
                del self.clients[name]
        self.broadcast(f"** {name} has left the chat **")
        self.log(f"Client '{name}' disconnected. {len(self.clients)} user(s) online.")

    def handle_client(self, client_socket: socket.socket, addr: tuple) -> None:
        """
        Handle an individual client connection: receive messages,
        route commands, and manage disconnection.
        """
        try:
            client_socket.sendall(b"Enter your username: ")
            name = client_socket.recv(1024).decode("utf-8").strip()
            if not name:
                client_socket.close()
                return
            with self.lock:
                if name in self.clients:
                    client_socket.sendall(b"ERROR: Username already taken.\n")
                    client_socket.close()
                    return
                self.clients[name] = client_socket
            self.broadcast(f"** {name} has joined the chat **")
            self.log(f"Client '{name}' connected from {addr[0]}:{addr[1]}. "
                     f"{len(self.clients)} user(s) online.")
            while self.running:
                data = client_socket.recv(4096)
                if not data:
                    break
                message = data.decode("utf-8").strip()
                if not message:
                    continue
                if message.startswith("/"):
                    self.handle_command(name, message)
                else:
                    self.broadcast(f"{name}: {message}", sender_name=None)
        except (ConnectionResetError, ConnectionAbortedError, OSError):
            pass
        finally:
            self.remove_client(name)

    def handle_command(self, sender: str, command: str) -> None:
        """Process a slash command from a client."""
        parts = command.split(" ", 2)
        cmd = parts[0].lower()
        timestamp = datetime.datetime.now().strftime("%H:%M:%S")
        if cmd == "/quit":
            with self.lock:
                if sender in self.clients:
                    try:
                        self.clients[sender].sendall(b"/quit\n")
                    except Exception:
                        pass
        elif cmd == "/users":
            with self.lock:
                user_list = ", ".join(sorted(self.clients.keys()))
            msg = f"[{timestamp}] Connected users: {user_list}\n"
            with self.lock:
                if sender in self.clients:
                    try:
                        self.clients[sender].sendall(msg.encode("utf-8"))
                    except Exception:
                        pass
        elif cmd == "/whisper":
            if len(parts) < 3:
                with self.lock:
                    if sender in self.clients:
                        try:
                            self.clients[sender].sendall(
                                f"[{timestamp}] Usage: /whisper <username> <message>\n".encode("utf-8")
                            )
                        except Exception:
                            pass
                return
            recipient = parts[1]
            msg = parts[2]
            if not self.send_private(sender, recipient, msg):
                with self.lock:
                    if sender in self.clients:
                        try:
                            self.clients[sender].sendall(
                                f"[{timestamp}] Error: user '{recipient}' not found.\n".encode("utf-8")
                            )
                        except Exception:
                            pass
        elif cmd == "/help":
            help_text = (
                f"[{timestamp}] Available commands:\n"
                f"  /quit                  - Disconnect from server\n"
                f"  /users                 - List connected users\n"
                f"  /whisper <user> <msg>  - Send private message\n"
                f"  /help                  - Show this help\n"
            )
            with self.lock:
                if sender in self.clients:
                    try:
                        self.clients[sender].sendall(help_text.encode("utf-8"))
                    except Exception:
                        pass
        else:
            with self.lock:
                if sender in self.clients:
                    try:
                        self.clients[sender].sendall(
                            f"[{timestamp}] Unknown command: {cmd}\n".encode("utf-8")
                        )
                    except Exception:
                        pass

    def start(self) -> None:
        """Start the chat server and listen for connections."""
        self.server_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.server_socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.server_socket.bind((self.host, self.port))
        self.server_socket.listen(BACKLOG)
        self.server_socket.settimeout(1.0)
        self.log(f"Chat server started on {self.host}:{self.port}")

        def shutdown_handler(signum, frame):
            self.log("Shutting down server...")
            self.running = False
        signal.signal(signal.SIGINT, shutdown_handler)
        signal.signal(signal.SIGTERM, shutdown_handler)

        while self.running:
            try:
                client_socket, addr = self.server_socket.accept()
                thread = threading.Thread(
                    target=self.handle_client,
                    args=(client_socket, addr),
                    daemon=True,
                )
                thread.start()
            except socket.timeout:
                continue
            except OSError:
                break

        with self.lock:
            for name, sock in list(self.clients.items()):
                try:
                    sock.sendall(b"Server is shutting down.\n")
                    sock.close()
                except Exception:
                    pass
            self.clients.clear()
        self.server_socket.close()
        self.log("Server stopped.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Chat Server")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT,
                        help=f"Port to listen on (default: {DEFAULT_PORT})")
    parser.add_argument("--host", type=str, default="0.0.0.0",
                        help="Host to bind to (default: 0.0.0.0)")
    args = parser.parse_args()
    server = ChatServer(host=args.host, port=args.port)
    server.start()
