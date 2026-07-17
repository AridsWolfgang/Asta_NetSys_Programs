# Chat System

A real-time multi-user chat system built from scratch in Python using TCP sockets and threading. No external dependencies.

## Features

### Server
- Handles multiple concurrent clients via threading
- Broadcasts messages to all connected clients
- Username registration with uniqueness enforcement
- Private messaging (`/whisper <user> <message>`)
- List connected users (`/users`)
- Server-side logging with timestamps
- Graceful client disconnect handling

### Client
- Interactive terminal-based UI with input prompt
- Separate threads for receiving and sending
- Clean disconnect with `/quit`
- Username collision handling
- Message timestamps displayed to users

## Usage

```bash
# Terminal 1: Start server
python src/server.py --port 9000

# Terminal 2: Connect client 1
python src/client.py --host localhost --port 9000 --name Alice

# Terminal 3: Connect client 2
python src/client.py --host localhost --port 9000 --name Bob
```

## Commands

| Command | Description |
|---------|-------------|
| `/quit` | Disconnect from server |
| `/users` | List connected users |
| `/whisper <user> <msg>` | Send private message |
| `/help` | Show available commands |

## Project Structure

```
chat-system/
├── src/
│   ├── server.py    # Chat server
│   └── client.py    # Chat client
└── README.md
```
