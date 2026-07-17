"""
Chat Client
============
A TCP-based chat client that connects to the chat server,
sends messages, and displays incoming messages in real time.
"""

import socket
import threading
import sys
import argparse
import signal
import os


class ChatClient:
    """
    Manages the connection to the chat server and provides
    a terminal interface for sending and receiving messages.
    """

    def __init__(self, host: str = "localhost", port: int = DEFAULT_PORT, name: str = "Anonymous"):
        self.host = host
        self.port = port
        self.name = name
        self.socket: socket.socket = None
        self.running = True

    def receive_loop(self) -> None:
        """
        Background thread that continuously reads from the server
        and prints incoming messages to stdout.
        """
        while self.running:
            try:
                data = self.socket.recv(4096)
                if not data:
                    print("\n[*] Disconnected from server.")
                    self.running = False
                    break
                message = data.decode("utf-8").strip()
                if message == "/quit":
                    self.running = False
                    break
                sys.stdout.write("\r\033[K")  # Clear current line
                print(message)
                sys.stdout.write(f"{self.name}> ")
                sys.stdout.flush()
            except (ConnectionResetError, ConnectionAbortedError, OSError):
                print("\n[*] Connection lost.")
                self.running = False
                break

    def send_loop(self) -> None:
        """
        Main thread that reads user input from stdin and sends
        it to the server.
        """
        try:
            while self.running:
                try:
                    message = input(f"{self.name}> ")
                except (EOFError, KeyboardInterrupt):
                    print()
                    self.send_command("/quit")
                    break
                if not message:
                    continue
                if message.strip() == "/quit":
                    self.send_raw("/quit")
                    self.running = False
                    break
                try:
                    self.socket.sendall((message + "\n").encode("utf-8"))
                except (BrokenPipeError, OSError):
                    print("[!] Cannot send message. Connection lost.")
                    self.running = False
                    break
        finally:
            self.disconnect()

    def send_raw(self, message: str) -> None:
        """Send a raw string to the server."""
        try:
            self.socket.sendall((message + "\n").encode("utf-8"))
        except Exception:
            pass

    def send_command(self, command: str) -> None:
        """Send a command (prefixed with /) to the server."""
        self.send_raw(command)

    def connect(self) -> bool:
        """
        Connect to the chat server and register the username.
        Returns True on success, False on failure.
        """
        try:
            self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            self.socket.settimeout(10)
            self.socket.connect((self.host, self.port))
            self.socket.settimeout(None)
            data = self.socket.recv(1024)
            prompt = data.decode("utf-8").strip()
            if "username" in prompt.lower():
                self.socket.sendall((self.name + "\n").encode("utf-8"))
                response = self.socket.recv(1024).decode("utf-8").strip()
                if response.startswith("ERROR"):
                    print(f"[!] {response}")
                    self.socket.close()
                    return False
            print(f"[*] Connected to {self.host}:{self.port} as '{self.name}'")
            print("[*] Type '/help' for available commands.")
            return True
        except (socket.timeout, ConnectionRefusedError, OSError) as e:
            print(f"[!] Could not connect to {self.host}:{self.port}: {e}")
            return False

    def disconnect(self) -> None:
        """Close the connection and clean up."""
        self.running = False
        if self.socket:
            try:
                self.socket.close()
            except Exception:
                pass
        print("[*] Disconnected.")

    def start(self) -> None:
        """
        Connect to the server and start send/receive threads.
        """
        if not self.connect():
            sys.exit(1)
        receive_thread = threading.Thread(target=self.receive_loop, daemon=True)
        receive_thread.start()
        self.send_loop()


DEFAULT_PORT = 9000


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Chat Client")
    parser.add_argument("--host", type=str, default="localhost",
                        help="Server hostname (default: localhost)")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT,
                        help=f"Server port (default: {DEFAULT_PORT})")
    parser.add_argument("--name", type=str, default=None,
                        help="Username (default: auto-generated)")
    args = parser.parse_args()
    if not args.name:
        args.name = os.environ.get("USER", os.environ.get("USERNAME", "Anonymous"))
    client = ChatClient(host=args.host, port=args.port, name=args.name)
    client.start()
