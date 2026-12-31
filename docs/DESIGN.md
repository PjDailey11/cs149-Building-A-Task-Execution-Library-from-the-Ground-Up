# Design

A C++11 library that runs *bulk task launches* (`num_total_tasks` calls to
`runTask`) on a multi-core CPU. Part A runs one synchronous launch at a time.
Part B runs asynchronous launches that form a dependency graph.

## The four implementations

| Class | Threads | Idle behaviour | Purpose |
|---|---|---|---|
| `TaskSystemSerial` | none | n/a | baseline |
| `TaskSystemParallelSpawn` | created in every `run()` | n/a | shows the cost of thread creation |
| `TaskSystemParallelThreadPoolSpinning` | pool | spin and yield | lowest wake-up latency, burns CPU |
| `TaskSystemParallelThreadPoolSleeping` | pool | condition variable | gives the cores back when idle |

## Task assignment

All parallel versions assign tasks **dynamically**: a thread claims one task id,
runs it, then claims the next. Static assignment (thread `t` takes ids
`t, t + T, ...`) needs no coordination, but one expensive region of ids can leave
a single thread running long after the others have finished. The price of
dynamic assignment is one synchronised claim per task, which matters only when
tasks are tiny.

## Spawn per launch

`run()` starts up to `num_threads - 1` threads, works alongside them and joins
them. The claim counter is a `std::atomic<int>` local to the call. No thread
outlives `run()`, so there is no shared state to reset between launches.

## Spinning thread pool

Workers are created once. The current launch is four fields guarded by `mutex_`:
`runnable_`, `num_total_tasks_`, `next_task_`, `num_finished_`.

- A worker locks, claims a task if `next_task_ < num_total_tasks_`, unlocks, runs
  it, locks again and increments `num_finished_`.
- `run()` publishes the launch, then polls until `num_finished_` equals the task
  count. *Finished*, not *claimed*: the last claimed task may still be running.
- Threads with nothing to do call `std::this_thread::yield()`.
- `stop_` is atomic because the loop condition reads it without the lock.

## Sleeping thread pool (Part A)

Same state, plus two condition variables:

- `work_available_`: workers sleep here until `stop_` or an unclaimed task exists.
- `batch_done_`: `run()` sleeps here until every task has finished.

Both waits use a predicate, which handles spurious wakeups. Lost wakeups are
prevented because every change to the predicate's inputs, `stop_` included,
happens while holding `mutex_`. Without that, a worker could test the predicate,
the destructor could set `stop_` and notify, and the worker would then block
forever.

## Task graphs (Part B)

Each launch gets a record:

```
Launch { runnable, num_total_tasks, next_task, num_finished,
         num_pending_deps, done, dependents[] }
```

```
runAsyncWithDeps
      |
      |  has unfinished dependencies            all dependencies done
      v                                                 |
  waiting  --- last dependency completes --->  ready queue
                                                        |
                                               workers claim tasks
                                                        |
                                           last task returns: complete
                                                        |
                              decrement each dependent's num_pending_deps
```

- `launches_` is a `std::deque`. `push_back` does not invalidate references, so a
  worker can hold a reference to its record while running with the lock released.
- `ready_` holds ids of launches with unclaimed tasks. A launch leaves the queue
  when its last task is claimed, so the next launch can start before the previous
  one finishes.
- `num_unfinished_` counts launches not yet complete. `sync()` sleeps until zero.
- A launch with no tasks completes as soon as it becomes ready.
- `run()` is `runAsyncWithDeps()` with no dependencies followed by `sync()`.

### Record lifetime and ids

After `sync()` every launch is complete, so all records are dropped and
`first_id_` advances past them. A later dependency on an id below `first_id_` is
known to be satisfied. Memory use is bounded by the launches made between two
`sync()` calls, and ids are never reused.

### Destructor

It calls `sync()` first, so outstanding launches finish instead of being dropped,
then sets `stop_` under the lock, wakes every worker and joins them.

## Invariants

1. A task id is claimed exactly once: claims happen under `mutex_`.
2. A launch is completed exactly once: by the worker that returns its last task,
   or by `makeReady` if it has no tasks.
3. A dependent becomes ready only after every task of every dependency has
   returned.
4. User code (`runTask`) never runs while `mutex_` is held.

## Known limits

- One mutex guards all scheduling state, so very small tasks contend on it.
  Claiming tasks in chunks, or using per-thread queues with work stealing, would
  reduce that.
- `makeReady` wakes every sleeping worker, even if the launch has fewer tasks
  than there are workers.
- `makeReady` and `completeLaunch` recurse through chains of zero-task launches.
- The pools use `num_threads` workers while the calling thread waits.
