# Performance

## Setup

- Intel Core i5-12400 (6 cores, 12 threads), Linux x86_64, `performance` governor
- GCC 16.2.1, `-O3 -std=c++11` through the provided Makefiles
- `python3 ../tests/run_test_harness.py -n 12` (`-a` added for Part B)
- Desktop machine with other applications open. Compilers were not running when the
  benchmark job started, but it was not an isolated benchmark host.
- The course grades on an AWS ARM instance. These numbers are **not** comparable
  to grading results.

## Part A: time in ms (lower is better)

| Test | Serial | Spawn | Spin | Sleep |
|---|---:|---:|---:|---:|
| `super_super_light` | 3.7 | 42.0 | 12.9 | 11.1 |
| `super_light` | 45.7 | 44.0 | 15.6 | 13.8 |
| `ping_pong_equal` | 744.3 | 168.0 | 163.1 | 148.6 |
| `ping_pong_unequal` | 1366.4 | 265.5 | 271.5 | 249.4 |
| `recursive_fibonacci` | 603.6 | 98.1 | 109.3 | 97.0 |
| `math_operations_in_tight_for_loop` | 413.1 | 255.2 | 119.8 | 115.3 |
| `math_operations_in_tight_for_loop_fewer_tasks` | 413.1 | 199.4 | 108.0 | 114.2 |
| `math_operations_in_tight_for_loop_fan_in` | 210.1 | 54.1 | 42.1 | 39.9 |
| `math_operations_in_tight_for_loop_reduction_tree` | 209.4 | 38.3 | 37.8 | 37.6 |
| `spin_between_run_calls` | 216.4 | 108.4 | 149.3 | 108.7 |
| `mandelbrot_chunked` | 327.3 | 33.4 | 34.6 | 33.5 |

## Part B: time in ms

| Test | Serial | Spawn | Spin | Sleep |
|---|---:|---:|---:|---:|
| `super_super_light` | 3.7 | 43.1 | 13.6 | 11.8 |
| `super_super_light_async` | 3.7 | 43.8 | 12.8 | 10.4 |
| `super_light` | 46.1 | 44.2 | 15.1 | 13.0 |
| `super_light_async` | 46.0 | 43.0 | 14.8 | 11.2 |
| `ping_pong_equal` | 736.7 | 151.4 | 152.7 | 139.0 |
| `ping_pong_equal_async` | 741.9 | 153.3 | 144.5 | 132.6 |
| `ping_pong_unequal` | 1349.2 | 240.1 | 234.0 | 225.2 |
| `ping_pong_unequal_async` | 1353.8 | 240.5 | 233.8 | 221.5 |
| `recursive_fibonacci` | 596.5 | 90.0 | 91.2 | 90.4 |
| `recursive_fibonacci_async` | 591.6 | 90.8 | 96.0 | 86.8 |
| `math_operations_in_tight_for_loop` | 401.4 | 227.8 | 110.2 | 104.6 |
| `math_operations_in_tight_for_loop_async` | 406.6 | 228.4 | 111.3 | 95.3 |
| `math_operations_in_tight_for_loop_fewer_tasks` | 410.2 | 188.0 | 108.8 | 109.2 |
| `math_operations_in_tight_for_loop_fewer_tasks_async` | 403.4 | 185.7 | 107.7 | 62.5 |
| `math_operations_in_tight_for_loop_fan_in` | 205.4 | 50.7 | 40.3 | 38.2 |
| `math_operations_in_tight_for_loop_fan_in_async` | 206.3 | 50.4 | 40.2 | 32.4 |
| `math_operations_in_tight_for_loop_reduction_tree` | 204.7 | 35.6 | 36.8 | 35.3 |
| `math_operations_in_tight_for_loop_reduction_tree_async` | 209.4 | 35.5 | 36.9 | 31.8 |
| `spin_between_run_calls` | 213.0 | 108.6 | 147.9 | 108.5 |
| `spin_between_run_calls_async` | 210.7 | 107.8 | 149.1 | 108.6 |
| `mandelbrot_chunked` | 326.7 | 31.6 | 34.0 | 31.5 |
| `mandelbrot_chunked_async` | 316.5 | 31.6 | 34.0 | 31.7 |

## Comparison with the reference binaries

A ratio is this implementation's time divided by the reference time. The targets
are 1.20 for Part A and 1.50 for Part B.

**By that raw measure, many tests miss the target:** the sleeping pool is within it
on 2 of 11 Part A tests and 10 of 22 Part B tests.

The `Serial` column shows why the raw ratio is hard to read here. It is a plain
loop with no scheduling, yet it is often about 1.6 times slower than the reference
`Serial`, and on other tests faster. The reference binaries were built with
GCC 9.3 and embed their own copy of the task code, so the ratio mixes code
generation with scheduling.

The last column divides the sleeping pool's ratio by the serial ratio to estimate
the scheduling part alone. This is an approximation of ours, not the grading rule:
compiler effects need not be the same for serial and parallel runs. By this
estimate the pool is within target on 11 of 11 Part A tests and 22 of 22
Part B tests.

### Part A

| Test | Serial ratio | Sleep ratio | Sleep / Serial |
|---|---:|---:|---:|
| `super_super_light` | 1.57 | 1.85 | 1.18 |
| `super_light` | 1.58 | 1.48 | 0.94 |
| `ping_pong_equal` | 1.60 | 1.26 | 0.79 |
| `ping_pong_unequal` | 1.54 | 1.56 | 1.01 |
| `recursive_fibonacci` | 0.77 | 0.80 | 1.04 |
| `math_operations_in_tight_for_loop` | 1.62 | 1.78 | 1.10 |
| `math_operations_in_tight_for_loop_fewer_tasks` | 1.63 | 1.69 | 1.04 |
| `math_operations_in_tight_for_loop_fan_in` | 1.62 | 1.63 | 1.01 |
| `math_operations_in_tight_for_loop_reduction_tree` | 1.63 | 1.57 | 0.96 |
| `spin_between_run_calls` | 0.78 | 0.79 | 1.01 |
| `mandelbrot_chunked` | 1.60 | 1.52 | 0.95 |

### Part B

| Test | Serial ratio | Sleep ratio | Sleep / Serial |
|---|---:|---:|---:|
| `super_super_light` | 1.53 | 1.66 | 1.08 |
| `super_super_light_async` | 1.56 | 1.70 | 1.09 |
| `super_light` | 1.54 | 1.25 | 0.81 |
| `super_light_async` | 1.58 | 1.20 | 0.76 |
| `ping_pong_equal` | 1.61 | 1.28 | 0.80 |
| `ping_pong_equal_async` | 1.54 | 1.14 | 0.74 |
| `ping_pong_unequal` | 0.89 | 0.90 | 1.01 |
| `ping_pong_unequal_async` | 1.42 | 1.43 | 1.01 |
| `recursive_fibonacci` | 0.78 | 0.79 | 1.01 |
| `recursive_fibonacci_async` | 0.76 | 0.79 | 1.04 |
| `math_operations_in_tight_for_loop` | 1.58 | 1.75 | 1.11 |
| `math_operations_in_tight_for_loop_async` | 1.60 | 1.65 | 1.03 |
| `math_operations_in_tight_for_loop_fewer_tasks` | 1.64 | 1.69 | 1.03 |
| `math_operations_in_tight_for_loop_fewer_tasks_async` | 1.61 | 1.60 | 0.99 |
| `math_operations_in_tight_for_loop_fan_in` | 1.58 | 1.63 | 1.03 |
| `math_operations_in_tight_for_loop_fan_in_async` | 1.58 | 1.59 | 1.01 |
| `math_operations_in_tight_for_loop_reduction_tree` | 1.57 | 1.59 | 1.01 |
| `math_operations_in_tight_for_loop_reduction_tree_async` | 1.60 | 1.59 | 0.99 |
| `spin_between_run_calls` | 0.76 | 0.77 | 1.01 |
| `spin_between_run_calls_async` | 0.70 | 0.71 | 1.01 |
| `mandelbrot_chunked` | 1.61 | 1.58 | 0.98 |
| `mandelbrot_chunked_async` | 1.61 | 1.59 | 0.99 |

## What the numbers show

**Serial wins when tasks are tiny.** In `super_super_light` the serial loop takes
about 4 ms, the sleeping pool about 11 ms and spawning about 42 ms. Coordination
costs more than the work.

**Spawning per launch is fine when tasks are large.** On `mandelbrot_chunked`,
`recursive_fibonacci`, `ping_pong_equal` and the reduction tree it is close to the
pools, because thread creation is small next to the work. With many cheap launches
(`super_light`, `super_super_light`, the tight math loops) it is far slower.

**Spinning is not free.** In `spin_between_run_calls` the spinning pool takes
about 150 ms against about 108 ms for sleeping, because idle workers occupy cores
that the two busy tasks could use.

**Task graphs help when launches are independent.** With the sleeping pool,
`math_operations_in_tight_for_loop_fewer_tasks` drops from about 109 ms to 62 ms
in its async form: several launches of only 9 tasks can now share 12 threads.

## The added test

`uneven_fan_in` (sync and async) launches 48 sources with 1 to 48 tasks of growing
cost, all feeding one sink that sums their output. A sink task that starts early
reads a zero and the check fails. To confirm the test can fail, dependency
tracking was disabled in a temporary copy: the sum came out as 19510 instead of
19600. The real implementation passes and needed no change because of this test.

## Correctness checks

- Every test in `tests/main.cpp` for the relevant part passed with 12 threads.
- ThreadSanitizer reported no races on the subset of tests it was run on.
- Repeated runs of the small and dependency tests showed no hangs or failures.
