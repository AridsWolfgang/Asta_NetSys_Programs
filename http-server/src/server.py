"""
HTTP Server from Scratch
========================
A minimal HTTP/1.1 server built using only Python's standard library.
Supports GET/HEAD, static files, directory listings, CGI, and range requests.
"""

import os
import sys
import socket
import email.utils
import datetime
import mimetypes
import subprocess
import urllib.parse
import threading
import signal

DEFAULT_PORT = 8080
DEFAULT_ROOT = os.path.join(os.path.dirname(__file__), "..", "www")
BACKLOG = 128
BUFFER_SIZE = 8192
SERVER_SOFTWARE = "CustomPythonHTTPServer/1.0"

MIME_TYPES = {
    ".html": "text/html",
    ".htm": "text/html",
    ".css": "text/css",
    ".js": "application/javascript",
    ".json": "application/json",
    ".png": "image/png",
    ".jpg": "image/jpeg",
    ".jpeg": "image/jpeg",
    ".gif": "image/gif",
    ".svg": "image/svg+xml",
    ".ico": "image/x-icon",
    ".txt": "text/plain",
    ".pdf": "application/pdf",
    ".zip": "application/zip",
    ".gz": "application/gzip",
    ".mp3": "audio/mpeg",
    ".mp4": "video/mp4",
    ".woff": "font/woff",
    ".woff2": "font/woff2",
}


def get_mime_type(path: str) -> str:
    """Guess the MIME type of a file based on its extension."""
    ext = os.path.splitext(path)[1].lower()
    return MIME_TYPES.get(ext, "application/octet-stream")


def parse_request_line(line: str) -> tuple:
    """Parse 'METHOD PATH HTTP/1.1' into (method, path, version)."""
    parts = line.split(" ", 2)
    if len(parts) != 3:
        raise ValueError("Malformed request line")
    method = parts[0].upper()
    path = parts[1]
    version = parts[2]
    return method, path, version


def parse_headers(header_lines: list) -> dict:
    """Parse a list of 'Key: Value' header lines into a dict."""
    headers = {}
    for line in header_lines:
        if ":" in line:
            key, _, value = line.partition(":")
            headers[key.strip().lower()] = value.strip()
    return headers


def format_http_response(status_code: int, status_text: str,
                         headers: dict, body: bytes = b"") -> bytes:
    """Build a raw HTTP response byte string."""
    now = email.utils.formatdate(usegmt=True)
    response = f"HTTP/1.1 {status_code} {status_text}\r\n"
    response += f"Date: {now}\r\n"
    response += f"Server: {SERVER_SOFTWARE}\r\n"
    response += f"Connection: close\r\n"
    for key, value in headers.items():
        response += f"{key}: {value}\r\n"
    response += "\r\n"
    return response.encode() + body


def serve_file(filepath: str, range_header: str = None) -> tuple:
    """
    Read a file and return (status_code, reason, headers_dict, body_bytes).
    Supports optional Range header for partial content.
    """
    try:
        stat = os.stat(filepath)
        file_size = stat.st_size
        mtime = stat.st_mtime
        last_modified = email.utils.formatdate(timeval=mtime, usegmt=True)
        content_type = get_mime_type(filepath)

        headers = {
            "Content-Type": content_type,
            "Last-Modified": last_modified,
            "Accept-Ranges": "bytes",
        }

        if range_header:
            try:
                range_val = range_header.strip().removeprefix("bytes=")
                parts = range_val.split("-", 1)
                start = int(parts[0]) if parts[0] else 0
                end = int(parts[1]) if len(parts) > 1 and parts[1] else file_size - 1
                if start >= file_size or end >= file_size or start > end:
                    return 416, "Range Not Satisfiable", headers, b""
                length = end - start + 1
                with open(filepath, "rb") as f:
                    f.seek(start)
                    body = f.read(length)
                headers["Content-Range"] = f"bytes {start}-{end}/{file_size}"
                headers["Content-Length"] = str(length)
                return 206, "Partial Content", headers, body
            except (ValueError, IndexError):
                pass

        headers["Content-Length"] = str(file_size)
        with open(filepath, "rb") as f:
            body = f.read()
        return 200, "OK", headers, body

    except FileNotFoundError:
        return 404, "Not Found", {"Content-Type": "text/html"}, b"<h1>404 Not Found</h1>"
    except PermissionError:
        return 403, "Forbidden", {"Content-Type": "text/html"}, b"<h1>403 Forbidden</h1>"


def list_directory(dirpath: str) -> str:
    """Generate an HTML directory listing."""
    entries = sorted(os.listdir(dirpath))
    html = "<html><head><title>Directory Listing</title></head><body>"
    html += f"<h1>Index of {os.path.basename(dirpath) or '/'}</h1><hr><ul>"
    html += '<li><a href="../">../</a></li>'
    for entry in entries:
        full = os.path.join(dirpath, entry)
        suffix = "/" if os.path.isdir(full) else ""
        size = ""
        if os.path.isfile(full):
            size = f" ({os.path.getsize(full)} bytes)"
        html += f'<li><a href="{urllib.parse.quote(entry)}{suffix}">{entry}</a>{size}</li>'
    html += "</ul><hr></body></html>"
    return html


def execute_cgi(script_path: str, method: str, query: str, headers: dict) -> tuple:
    """Execute a CGI script and return the HTTP response."""
    env = {
        "REQUEST_METHOD": method,
        "SCRIPT_FILENAME": script_path,
        "QUERY_STRING": query,
        "CONTENT_TYPE": headers.get("content-type", ""),
        "CONTENT_LENGTH": headers.get("content-length", "0"),
        "SERVER_PROTOCOL": "HTTP/1.1",
        "SERVER_SOFTWARE": SERVER_SOFTWARE,
        "GATEWAY_INTERFACE": "CGI/1.1",
        "REDIRECT_STATUS": "1",
    }
    try:
        result = subprocess.run(
            [sys.executable, script_path],
            env={**os.environ, **env},
            capture_output=True,
            timeout=30,
        )
        output = result.stdout + result.stderr
        head, _, body = output.partition(b"\n\n")
        cgi_headers = {}
        for line in head.decode().strip().split("\n"):
            if ":" in line:
                k, _, v = line.partition(":")
                cgi_headers[k.strip()] = v.strip()
        status = int(cgi_headers.get("Status", "200").split()[0])
        status_text = cgi_headers.get("Status", "200 OK").split(" ", 1)[1] if " " in cgi_headers.get("Status", "200") else "OK"
        return status, status_text, cgi_headers, body
    except subprocess.TimeoutExpired:
        return 500, "Internal Server Error", {"Content-Type": "text/html"}, b"<h1>500 CGI Timeout</h1>"
    except Exception:
        return 500, "Internal Server Error", {"Content-Type": "text/html"}, b"<h1>500 Internal Server Error</h1>"


def handle_connection(client_socket: socket.socket, document_root: str) -> None:
    """Handle a single HTTP client connection."""
    try:
        client_socket.settimeout(10)
        data = client_socket.recv(BUFFER_SIZE)
        if not data:
            return
        request_text = data.decode("utf-8", errors="replace")
        lines = request_text.split("\r\n")
        if len(lines) < 1:
            return
        try:
            method, raw_path, _ = parse_request_line(lines[0])
        except ValueError:
            response = format_http_response(400, "Bad Request", {"Content-Type": "text/html"}, b"<h1>400 Bad Request</h1>")
            client_socket.sendall(response)
            return
        if method not in ("GET", "HEAD", "POST"):
            response = format_http_response(405, "Method Not Allowed", {"Content-Type": "text/html"}, b"<h1>405 Method Not Allowed</h1>")
            client_socket.sendall(response)
            return
        headers = parse_headers(lines[1:])
        parsed = urllib.parse.urlparse(raw_path)
        path = urllib.parse.unquote(parsed.path)
        query = parsed.query
        if not path.startswith("/"):
            path = "/" + path
        if path.endswith("/"):
            path += "index.html"
        filepath = os.path.abspath(os.path.join(document_root, path.lstrip("/")))
        if not filepath.startswith(os.path.abspath(document_root)):
            response = format_http_response(403, "Forbidden", {"Content-Type": "text/html"}, b"<h1>403 Forbidden</h1>")
            client_socket.sendall(response)
            return
        if os.path.isdir(filepath):
            index_path = os.path.join(filepath, "index.html")
            if os.path.isfile(index_path):
                filepath = index_path
            elif method == "GET":
                html = list_directory(filepath)
                headers_out = {"Content-Type": "text/html", "Content-Length": str(len(html))}
                response = format_http_response(200, "OK", headers_out, html.encode())
                client_socket.sendall(response)
                return
            else:
                response = format_http_response(404, "Not Found", {"Content-Type": "text/html"}, b"<h1>404 Not Found</h1>")
                client_socket.sendall(response)
                return
        if filepath.endswith(".cgi") or filepath.endswith(".py"):
            status_code, status_text, cgi_headers, body = execute_cgi(filepath, method, query, headers)
            if method == "HEAD":
                body = b""
            response = format_http_response(status_code, status_text, cgi_headers, body)
            client_socket.sendall(response)
            return
        range_header = headers.get("range")
        status_code, status_text, resp_headers, body = serve_file(filepath, range_header)
        if method == "HEAD":
            body = b""
        response = format_http_response(status_code, status_text, resp_headers, body)
        client_socket.sendall(response)
    except socket.timeout:
        pass
    except Exception as e:
        try:
            response = format_http_response(500, "Internal Server Error", {"Content-Type": "text/html"}, b"<h1>500 Internal Server Error</h1>")
            client_socket.sendall(response)
        except Exception:
            pass
    finally:
        client_socket.close()


def run_server(host: str = "0.0.0.0", port: int = DEFAULT_PORT,
               document_root: str = DEFAULT_ROOT, workers: int = 10) -> None:
    """Start the HTTP server."""
    document_root = os.path.abspath(document_root)
    os.makedirs(document_root, exist_ok=True)
    server_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server_socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server_socket.bind((host, port))
    server_socket.listen(BACKLOG)
    server_socket.settimeout(1.0)
    print(f"[*] HTTP server listening on http://{host}:{port}")
    print(f"[*] Document root: {document_root}")
    print(f"[*] Server PID: {os.getpid()}")
    shutdown_event = threading.Event()
    def shutdown_handler(signum, frame):
        print("\n[*] Shutting down server...")
        shutdown_event.set()
    signal.signal(signal.SIGINT, shutdown_handler)
    signal.signal(signal.SIGTERM, shutdown_handler)
    while not shutdown_event.is_set():
        try:
            client_socket, client_addr = server_socket.accept()
            print(f"[+] Connection from {client_addr[0]}:{client_addr[1]}")
            t = threading.Thread(
                target=handle_connection,
                args=(client_socket, document_root),
                daemon=True,
            )
            t.start()
        except socket.timeout:
            continue
        except Exception as e:
            if not shutdown_event.is_set():
                print(f"[!] Accept error: {e}")
    server_socket.close()
    print("[*] Server stopped.")


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description="HTTP Server from Scratch")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT, help=f"Port to listen on (default: {DEFAULT_PORT})")
    parser.add_argument("--root", type=str, default=DEFAULT_ROOT, help=f"Document root directory (default: {DEFAULT_ROOT})")
    args = parser.parse_args()
    run_server(port=args.port, document_root=args.root)
