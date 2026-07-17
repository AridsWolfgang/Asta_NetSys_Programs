# HTTP Server

A minimal HTTP/1.1 server built from scratch in Python using only the standard library. Supports GET and HEAD requests, directory listing, MIME type detection, and CGI scripts.

## Features

- HTTP/1.1 GET and HEAD requests
- Static file serving with correct MIME types
- Directory index (`index.html`) and auto-generated directory listings
- CGI script execution for dynamic content
- Custom 404, 403, 500 error pages
- Range request support (partial content)
- Keep-alive connections
- Configurable document root and port

## Usage

```bash
python src/server.py [--port PORT] [--root DOCUMENT_ROOT]
```

Default: port 8080, root `./www`

```bash
# Create a test file and start the server
mkdir www
echo "<h1>Hello World</h1>" > www/index.html
python src/server.py
```

Then visit `http://localhost:8080` in your browser.

## Project Structure

```
http-server/
├── src/
│   └── server.py    # HTTP server implementation
└── README.md
```
