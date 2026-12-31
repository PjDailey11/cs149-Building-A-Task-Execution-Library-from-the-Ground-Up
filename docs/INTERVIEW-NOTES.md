# Interview notes

Read `part_b/tasksys.cpp` alongside this. Try each answer aloud before reading it.

## 30-second summary

A C++11 task execution library. It runs bulk launches on a thread pool, using
condition variables to sleep when idle, and schedules launches with dependencies
as a DAG with a ready queue and a dependency counter per launch.

## Questions

**Why dynamic assignment?**
Task costs vary. Static assignment can leave one thread with all the expensive
tasks. Dynamic assignment balances load at the cost of one lock per claim.

**Why does `condition_variable::wait` need a mutex and a predicate?**
The mutex makes "check the condition, then sleep" atomic with respect to the
thread changing the condition. The predicate handles spurious wakeups and
notifications sent before the wait started.

**What is a lost wakeup, and where could one happen here?**
A notify that fires between a waiter's check and its sleep. In the destructor,
setting `stop_` without the lock would allow it, even if `stop_` were atomic.

**Why count finished tasks instead of claimed tasks?**
`run()` must not return while a claimed task is still executing.

**When is spinning better than sleeping?**
When work arrives again almost immediately and there are spare cores: waking a
sleeping thread costs more than polling. It is worse when threads outnumber
cores or other processes need the CPU.

**When can serial beat parallel?**
When the work per task is smaller than the cost of creating threads, locking or
waking workers.

**How are dependencies tracked?**
Each launch keeps a count of unfinished dependencies and a list of dependents.
Completing a launch decrements each dependent's count; at zero it joins the ready
queue. This is Kahn's topological sort, run incrementally.

**Can this deadlock on a cycle?**
No cycle can be built. A launch can only depend on ids that were already
returned, so every edge points from an older launch to a newer one.

**Why a `deque` for launch records?**
Workers hold a reference to a record while the lock is released. `vector` growth
would move the records and leave that reference dangling.

**Why is user code run without the lock?**
Holding it would serialise every task, and a slow task would block scheduling.

**Complexity?**
For L launches, E dependency edges and N tasks: O(L + E + N) scheduling
operations per `sync()` interval, and O(L + E) memory for the records.

**What would you improve?**
Claim tasks in chunks, give each worker its own deque with work stealing, and
wake only as many workers as there are tasks.

## Follow-ups worth rehearsing on a whiteboard

1. A blocking bounded queue with two condition variables.
2. A thread pool with `submit()` and clean shutdown.
3. Course Schedule (topological sort), the same idea as Part B.
