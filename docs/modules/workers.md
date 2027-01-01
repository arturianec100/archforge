# Module: workers

Contract only. Headers and .cpp files are written from this doc by an implementation agent.
Limit: 300 lines.

## Requirements (from the human)
- One small pool for tools and for non-portal games: the editor, the headless executable and games that are not portal builds (ADR-040). Portal games do not use it. (confirmed 2027-01-01)
- The pool runs independent jobs by index: a set of N jobs, each run once (parallel_for). (confirmed 2027-01-01)
- Pool size: max(1, hardware_concurrency / 2). hardware_concurrency counts logical CPUs. On the author's CPU (8 cores, 16 threads) it returns 16, so the pool has 8 threads. Config key `cook.workers` and the CLI option `--workers` override it. (confirmed; ADR-040)
- Work that is limited by memory bandwidth does not start more jobs than the memory allows. (default, 2027-01-01)
- When threads are switched off at build time, the same calls run on the calling thread with the same results. (default)

## Purpose
Runs independent jobs on a fixed set of threads for tools and non-portal games, and gives the same calls when threads are off. It is not the web worker of texture_transcode, and not async io (eventloop).
It is NOT a task graph, NOT futures, NOT a scheduler for frames (later, if a game needs them).

## Public API
- `default_pool_size(hardware_threads)`: pure function; returns the default size.
- `resolve_pool_size(override, hardware_threads)`: returns the override when it is above 0, otherwise the default.
- `WorkerPool`: created with a size; it has exactly that many threads until it is destroyed.
- `parallel_for(WorkerPool&, count, memory_of, job)`: runs job(index) for each index in 0..count-1. memory_of(index) gives an estimate of the bytes that job needs. Returns when every job has run or was skipped.
- `CancelToken`: a flag. When it is set, jobs not yet started are skipped.
- Return value of parallel_for: the number of skipped jobs.

## Consumer summary
For the cooker, the editor's tool tasks, and non-portal games.
- Make the pool with resolve_pool_size, from the config value or the CLI value, and the hardware count (B1, B2).
- parallel_for returns only after each job has run or been skipped (B4).
- Each job writes to its own slot of the output, and reads only inputs that are not written during the run (B5).
- Jobs do not call logging or check. A job records its failure in its own slot; the caller reports it after parallel_for returns (B7).
- The pool never reorders results: the caller sorts by key (B6).
- A cancel stops jobs that have not started; running jobs finish (B10).
- With threads off in the build, every job runs in index order on the calling thread (B8).

## Threading model
Only tool code and non-portal games use this module. Threads are created inside WorkerPool and nowhere else. The calling thread creates the pool and waits in parallel_for. Jobs run on pool threads. Portal builds compile the module with threads off (ADR-040). Agrees with docs/constraints.md.

## Behavior rules
- B1: default_pool_size(n) is max(1, n / 2) for n of 2 or more. For n of 0 or 1 it is 1 (default).
- B2: resolve_pool_size returns the override when it is above 0, otherwise default_pool_size. An override of 0 or less is a caller error: check, and the default is used (default).
- B3: A WorkerPool starts exactly its size in threads and joins them when it is destroyed (default).
- B4: parallel_for does not return before every job has run or been skipped (default).
- B5: Each index is handed out once. The job receives its index and nothing else from the pool (default).
- B6: The pool does not keep or reorder output. Any ordering of results is the caller's job, by key (ADR-040, cooker B28).
- B7: Jobs do not call logging or check (logging runs on the main thread only). Failures are stored in the job's own slot (default).
- B8: With threads off, parallel_for runs the jobs in index order on the calling thread, and its result equals the threaded result (default).
- B9: A job is started only while the sum of the memory estimates of running jobs stays within `workers.memory_mb` (project file, default 2048). A single job always runs when nothing else runs (default).
- B10: When the CancelToken is set, jobs not yet started are skipped and counted. Running jobs finish. parallel_for returns the count (default).
- B11: If a thread cannot be created, the pool runs its jobs on the calling thread and logs one warning (default).

## Design rules
- Thread and synchronisation types are used only in .cpp files. No header of this module includes thread headers.
- One queue of indices with a mutex and a condition variable. No lock-free code in v1 (default).
- The pool is an object owned by its caller. There is no global pool (ADR-007).
- Sizes and counts are int32_t; memory estimates are int64_t (ADR-012).
- The module takes numbers. Reading the config keys is the caller's job (config).
- Build option: ARF_WORKERS. ON for the editor and the headless executable; OFF for portal builds and for the main wasm module; OFF by default for other games (ADR-040). With it OFF, the module is the calling-thread version of the same API (B8).

## User messages
None.

## Test strategy
doctest, `tests/workers_test.cpp` (ADR-010). Fakes: an injectable hardware-thread query and an injectable thread factory (B11). Some tests build with ARF_WORKERS OFF to check B8.
- B1, B2: a table of inputs: 0, 1, 2, 3, 16 hardware threads give 1, 1, 1, 1, 8; override 7 gives 7; override 0 and -3 give the default and one check.
- B4, B5: 10 000 indexes; an atomic counter per index shows each ran exactly once, and parallel_for returned after all of them.
- B6: a deterministic job writes its result to its slot; sizes 1, 2, 4 and 8 give equal arrays.
- B7: a failing job records the failure in its slot; the log sink records nothing from the job thread.
- B8: a build with ARF_WORKERS OFF runs jobs in index order and gives the same result.
- B9: the running estimates never exceed the limit, except for the single job rule.
- B10: cancel after 100 started jobs: the skipped count equals the rest, and no index runs twice.
- B11: a thread factory that fails gives the same results, computed on the calling thread, with one warning.
- Checked by hand: a thread sanitizer build of B4 and B5, when the preset exists (verify).

## Decisions
- Global: ADR-040 (threads), ADR-007 (no global pool), ADR-009 (no checks in jobs, see logging's threading rule), ADR-012 (integer types).
- Module decisions, 2027-01-01 (no ADR): memory limit with `workers.memory_mb` (default 2048); no lock-free queue in v1; the calling-thread version when threads are off.
- No open questions in this module.

