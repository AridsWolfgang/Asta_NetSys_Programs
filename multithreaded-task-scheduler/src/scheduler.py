"""
Multithreaded Task Scheduler
============================
A thread pool-based task scheduler supporting priority queuing,
future-based result retrieval, callbacks, and graceful shutdown.
"""

import heapq
import threading
import time
from enum import Enum, auto
from typing import Callable, Any, Optional


class TaskState(Enum):
    PENDING = auto()
    RUNNING = auto()
    COMPLETED = auto()
    FAILED = auto()
    CANCELLED = auto()


class Future:
    """
    Represents the result of an asynchronous task submission.
    Provides result retrieval with optional timeout.
    """

    def __init__(self):
        self._result: Any = None
        self._exception: Optional[Exception] = None
        self._state = TaskState.PENDING
        self._event = threading.Event()
        self._callbacks: list[Callable] = []
        self._lock = threading.Lock()

    def result(self, timeout: Optional[float] = None) -> Any:
        """
        Wait for and return the task result.
        Raises the task's exception if it failed.
        """
        self._event.wait(timeout=timeout)
        with self._lock:
            if self._state == TaskState.FAILED and self._exception is not None:
                raise self._exception
            if self._state == TaskState.CANCELLED:
                raise RuntimeError("Task was cancelled")
            return self._result

    def add_done_callback(self, callback: Callable[["Future"], None]) -> None:
        """Register a callback to be called when the task completes."""
        with self._lock:
            if self._state in (TaskState.COMPLETED, TaskState.FAILED, TaskState.CANCELLED):
                try:
                    callback(self)
                except Exception:
                    pass
            else:
                self._callbacks.append(callback)

    def _set_result(self, result: Any) -> None:
        """Set the task result and notify waiters."""
        with self._lock:
            self._result = result
            self._state = TaskState.COMPLETED
            callbacks = list(self._callbacks)
            self._callbacks.clear()
        self._event.set()
        for cb in callbacks:
            try:
                cb(self)
            except Exception:
                pass

    def _set_exception(self, exc: Exception) -> None:
        """Set the task exception and notify waiters."""
        with self._lock:
            self._exception = exc
            self._state = TaskState.FAILED
            callbacks = list(self._callbacks)
            self._callbacks.clear()
        self._event.set()
        for cb in callbacks:
            try:
                cb(self)
            except Exception:
                pass

    def _cancel(self) -> None:
        """Mark the task as cancelled."""
        with self._lock:
            if self._state != TaskState.PENDING:
                return
            self._state = TaskState.CANCELLED
            callbacks = list(self._callbacks)
            self._callbacks.clear()
        self._event.set()
        for cb in callbacks:
            try:
                cb(self)
            except Exception:
                pass

    @property
    def state(self) -> TaskState:
        with self._lock:
            return self._state

    @property
    def done(self) -> bool:
        with self._lock:
            return self._state in (TaskState.COMPLETED, TaskState.FAILED, TaskState.CANCELLED)


class _TaskWrapper:
    """
    Internal wrapper that holds a task callable along with its future,
    priority, and optional callbacks.
    """

    def __init__(
        self,
        fn: Callable[..., Any],
        args: tuple,
        kwargs: dict,
        priority: int,
        future: Future,
        on_success: Optional[Callable] = None,
        on_failure: Optional[Callable] = None,
        on_complete: Optional[Callable] = None,
    ):
        self.fn = fn
        self.args = args
        self.kwargs = kwargs
        self.priority = priority
        self.future = future
        self.on_success = on_success
        self.on_failure = on_failure
        self.on_complete = on_complete
        self._submitted_at = time.monotonic()

    def __lt__(self, other: "_TaskWrapper") -> bool:
        if self.priority != other.priority:
            return self.priority < other.priority
        return self._submitted_at < other._submitted_at

    def execute(self) -> None:
        """Execute the wrapped task and propagate results to the future."""
        if self.future.state == TaskState.CANCELLED:
            return
        try:
            with self.future._lock:
                self.future._state = TaskState.RUNNING
            result = self.fn(*self.args, **self.kwargs)
            self.future._set_result(result)
            if self.on_success is not None:
                try:
                    self.on_success(result)
                except Exception:
                    pass
        except Exception as exc:
            self.future._set_exception(exc)
            if self.on_failure is not None:
                try:
                    self.on_failure(exc)
                except Exception:
                    pass
        finally:
            if self.on_complete is not None:
                try:
                    self.on_complete()
                except Exception:
                    pass


class TaskScheduler:
    """
    A multithreaded task scheduler that maintains a fixed-size thread pool
    and a priority queue of tasks.

    Usage:
        scheduler = TaskScheduler(num_workers=4)
        future = scheduler.submit(my_func, arg1, arg2, priority=1)
        result = future.result(timeout=5.0)
        scheduler.shutdown()
    """

    def __init__(self, num_workers: int = 4):
        if num_workers < 1:
            raise ValueError("num_workers must be at least 1")
        self._num_workers = num_workers
        self._task_queue: list[_TaskWrapper] = []
        self._queue_lock = threading.Lock()
        self._work_available = threading.Condition(self._queue_lock)
        self._shutdown_requested = False
        self._active_tasks = 0
        self._workers: list[threading.Thread] = []
        self._start_workers()

    def _start_workers(self) -> None:
        """Create and start worker threads."""
        for i in range(self._num_workers):
            worker = threading.Thread(
                target=self._worker_loop,
                name=f"Worker-{i}",
                daemon=True,
            )
            self._workers.append(worker)
            worker.start()

    def _worker_loop(self) -> None:
        """Main worker loop: pull tasks from queue and execute them."""
        while True:
            task = self._dequeue_task()
            if task is None:
                break
            task.execute()
            with self._queue_lock:
                self._active_tasks -= 1
                self._work_available.notify_all()

    def _dequeue_task(self) -> Optional[_TaskWrapper]:
        """Block until a task is available or shutdown is requested."""
        with self._queue_lock:
            while True:
                if self._shutdown_requested and len(self._task_queue) == 0:
                    return None
                if len(self._task_queue) > 0:
                    task = heapq.heappop(self._task_queue)
                    self._active_tasks += 1
                    return task
                self._work_available.wait()

    def submit(
        self,
        fn: Callable[..., Any],
        *args: Any,
        priority: int = 0,
        on_success: Optional[Callable[[Any], None]] = None,
        on_failure: Optional[Callable[[Exception], None]] = None,
        on_complete: Optional[Callable[[], None]] = None,
        **kwargs: Any,
    ) -> Future:
        """
        Submit a task to the scheduler.

        Args:
            fn: The callable to execute.
            *args: Positional arguments for the callable.
            priority: Lower values indicate higher priority (default: 0).
            on_success: Callback invoked with the result on success.
            on_failure: Callback invoked with the exception on failure.
            on_complete: Callback invoked when the task finishes (success or failure).
            **kwargs: Keyword arguments for the callable.

        Returns:
            A Future object representing the pending result.
        """
        future = Future()
        task = _TaskWrapper(
            fn=fn,
            args=args,
            kwargs=kwargs,
            priority=priority,
            future=future,
            on_success=on_success,
            on_failure=on_failure,
            on_complete=on_complete,
        )
        with self._queue_lock:
            if self._shutdown_requested:
                raise RuntimeError("Scheduler is shutting down")
            heapq.heappush(self._task_queue, task)
            self._work_available.notify()
        return future

    def shutdown(self, wait: bool = True, cancel_pending: bool = False) -> None:
        """
        Shut down the scheduler.

        Args:
            wait: If True, block until all running tasks complete.
            cancel_pending: If True, cancel all pending (queued) tasks.
        """
        with self._queue_lock:
            self._shutdown_requested = True
            if cancel_pending:
                for task in self._task_queue:
                    task.future._cancel()
                self._task_queue.clear()
            self._work_available.notify_all()
        if wait:
            for worker in self._workers:
                worker.join()

    @property
    def pending_count(self) -> int:
        """Return the number of tasks waiting in the queue."""
        with self._queue_lock:
            return len(self._task_queue)

    @property
    def active_count(self) -> int:
        """Return the number of tasks currently being executed."""
        with self._queue_lock:
            return self._active_tasks

    @property
    def is_shutdown(self) -> bool:
        with self._queue_lock:
            return self._shutdown_requested


# --------------- Example Usage / Demo ---------------
if __name__ == "__main__":
    import random
    import time

    def demo_task(task_id: int, duration: float) -> dict:
        """Simulate a task that takes some time and returns a result."""
        time.sleep(duration)
        return {"task_id": task_id, "slept": duration}

    def on_success(result: dict) -> None:
        print(f"  [callback] Task {result['task_id']} completed successfully")

    def on_failure(exc: Exception) -> None:
        print(f"  [callback] Task failed with: {exc}")

    print("=== Multithreaded Task Scheduler Demo ===\n")
    scheduler = TaskScheduler(num_workers=3)
    print(f"Started scheduler with {scheduler._num_workers} workers\n")

    futures = []
    for i in range(8):
        duration = round(random.uniform(0.3, 1.5), 2)
        priority = random.randint(0, 3)
        future = scheduler.submit(
            demo_task,
            i,
            duration,
            priority=priority,
            on_success=on_success,
            on_failure=on_failure,
        )
        futures.append((i, priority, duration, future))
        print(f"Submitted task {i}: priority={priority}, duration={duration}s")

    print(f"\nWaiting for {len(futures)} tasks to complete...\n")
    for task_id, priority, duration, future in futures:
        try:
            result = future.result(timeout=duration + 2.0)
            print(f"  Task {task_id} result: {result}")
        except Exception as e:
            print(f"  Task {task_id} error: {e}")

    print(f"\nScheduler stats: pending={scheduler.pending_count}, active={scheduler.active_count}")
    scheduler.shutdown(wait=True)
    print("\nScheduler shut down gracefully.")
