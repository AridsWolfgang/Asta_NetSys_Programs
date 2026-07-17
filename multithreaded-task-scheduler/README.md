# Multithreaded Task Scheduler

A multithreaded task scheduler in Python using a thread pool with priority queue support, graceful shutdown, and future-like result handling.

## Features

- Fixed-size thread pool with reusable worker threads
- Priority-based task scheduling
- Task submission with callbacks (on success, on failure, on completion)
- Result retrieval with timeout support
- Graceful shutdown with pending task drain
- Thread-safe task queue with condition variables
- Producer-consumer pattern with proper synchronization

## Usage

```bash
python src/scheduler.py
```

## Example

```python
from scheduler import TaskScheduler

def fetch_url(url):
    import requests
    return requests.get(url).status_code

scheduler = TaskScheduler(num_workers=4)

# Submit tasks with priorities (lower = higher priority)
future1 = scheduler.submit(fetch_url, "https://example.com", priority=1)
future2 = scheduler.submit(fetch_url, "https://httpbin.org/get", priority=2)

# Get results
print(future1.result(timeout=5.0))
print(future2.result(timeout=5.0))

scheduler.shutdown()
```

## Project Structure

```
multithreaded-task-scheduler/
├── src/
│   └── scheduler.py    # Task scheduler implementation
└── README.md
```
