#include "tasksys.h"

#include <atomic>


IRunnable::~IRunnable() {}

ITaskSystem::ITaskSystem(int num_threads) {}
ITaskSystem::~ITaskSystem() {}

/*
 * ================================================================
 * Serial task system implementation
 * ================================================================
 */

const char* TaskSystemSerial::name() {
    return "Serial";
}

TaskSystemSerial::TaskSystemSerial(int num_threads): ITaskSystem(num_threads) {
}

TaskSystemSerial::~TaskSystemSerial() {}

void TaskSystemSerial::run(IRunnable* runnable, int num_total_tasks) {
    for (int i = 0; i < num_total_tasks; i++) {
        runnable->runTask(i, num_total_tasks);
    }
}

TaskID TaskSystemSerial::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                          const std::vector<TaskID>& deps) {
    // Runs the launch immediately. Every dependency refers to an earlier
    // launch, which has therefore already completed.
    run(runnable, num_total_tasks);
    return 0;
}

void TaskSystemSerial::sync() {}

/*
 * ================================================================
 * Parallel Task System Implementation
 * ================================================================
 */

const char* TaskSystemParallelSpawn::name() {
    return "Parallel + Always Spawn";
}

TaskSystemParallelSpawn::TaskSystemParallelSpawn(int num_threads)
    : ITaskSystem(num_threads), num_threads_(num_threads) {}

TaskSystemParallelSpawn::~TaskSystemParallelSpawn() {}

void TaskSystemParallelSpawn::run(IRunnable* runnable, int num_total_tasks) {
    // Dynamic assignment: each thread claims the next unclaimed task id, so
    // uneven tasks do not leave some threads idle while others are still busy.
    std::atomic<int> next_task(0);
    auto work = [&]() {
        for (int i = next_task++; i < num_total_tasks; i = next_task++) {
            runnable->runTask(i, num_total_tasks);
        }
    };

    // The calling thread is one of the num_threads_ workers.
    std::vector<std::thread> threads;
    for (int t = 1; t < num_threads_ && t < num_total_tasks; t++) {
        threads.emplace_back(work);
    }
    work();
    for (std::thread& thread : threads) {
        thread.join();
    }
}

TaskID TaskSystemParallelSpawn::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                 const std::vector<TaskID>& deps) {
    // Runs the launch immediately. Every dependency refers to an earlier
    // launch, which has therefore already completed.
    run(runnable, num_total_tasks);
    return 0;
}

void TaskSystemParallelSpawn::sync() {}

/*
 * ================================================================
 * Parallel Thread Pool Spinning Task System Implementation
 * ================================================================
 */

const char* TaskSystemParallelThreadPoolSpinning::name() {
    return "Parallel + Thread Pool + Spin";
}

TaskSystemParallelThreadPoolSpinning::TaskSystemParallelThreadPoolSpinning(int num_threads)
    : ITaskSystem(num_threads),
      stop_(false),
      runnable_(nullptr),
      num_total_tasks_(0),
      next_task_(0),
      num_finished_(0) {
    for (int t = 0; t < num_threads; t++) {
        threads_.emplace_back(&TaskSystemParallelThreadPoolSpinning::workerLoop, this);
    }
}

TaskSystemParallelThreadPoolSpinning::~TaskSystemParallelThreadPoolSpinning() {
    stop_ = true;
    for (std::thread& thread : threads_) {
        thread.join();
    }
}

void TaskSystemParallelThreadPoolSpinning::workerLoop() {
    while (!stop_) {
        std::unique_lock<std::mutex> lock(mutex_);
        if (next_task_ >= num_total_tasks_) {
            // Nothing to claim. Keep spinning, but offer the core to any
            // runnable thread first.
            lock.unlock();
            std::this_thread::yield();
            continue;
        }
        int task_id = next_task_++;
        IRunnable* runnable = runnable_;
        int num_total_tasks = num_total_tasks_;
        lock.unlock();

        runnable->runTask(task_id, num_total_tasks);

        lock.lock();
        num_finished_++;
    }
}

void TaskSystemParallelThreadPoolSpinning::run(IRunnable* runnable, int num_total_tasks) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        runnable_ = runnable;
        num_total_tasks_ = num_total_tasks;
        next_task_ = 0;
        num_finished_ = 0;
    }
    // Spin until every task has finished, not merely been claimed.
    while (true) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (num_finished_ == num_total_tasks) {
                return;
            }
        }
        std::this_thread::yield();
    }
}

TaskID TaskSystemParallelThreadPoolSpinning::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                              const std::vector<TaskID>& deps) {
    // Runs the launch immediately. Every dependency refers to an earlier
    // launch, which has therefore already completed.
    run(runnable, num_total_tasks);
    return 0;
}

void TaskSystemParallelThreadPoolSpinning::sync() {}

/*
 * ================================================================
 * Parallel Thread Pool Sleeping Task System Implementation
 * ================================================================
 */

const char* TaskSystemParallelThreadPoolSleeping::name() {
    return "Parallel + Thread Pool + Sleep";
}

TaskSystemParallelThreadPoolSleeping::TaskSystemParallelThreadPoolSleeping(int num_threads)
    : ITaskSystem(num_threads), stop_(false), first_id_(0), num_unfinished_(0) {
    for (int t = 0; t < num_threads; t++) {
        threads_.emplace_back(&TaskSystemParallelThreadPoolSleeping::workerLoop, this);
    }
}

TaskSystemParallelThreadPoolSleeping::~TaskSystemParallelThreadPoolSleeping() {
    sync();
    {
        // Set under the lock so that no worker can test the wait predicate,
        // miss this write, and then sleep through the notification.
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    work_available_.notify_all();
    for (std::thread& thread : threads_) {
        thread.join();
    }
}

void TaskSystemParallelThreadPoolSleeping::workerLoop() {
    std::unique_lock<std::mutex> lock(mutex_);
    while (true) {
        work_available_.wait(lock, [this] { return stop_ || !ready_.empty(); });
        if (stop_) {
            return;
        }
        TaskID id = ready_.front();
        // References into a deque stay valid across push_back, so this one
        // survives new launches made while the lock is released.
        Launch& launch = launches_[id - first_id_];
        int task_id = launch.next_task++;
        if (launch.next_task == launch.num_total_tasks) {
            ready_.pop_front();  // every task of this launch is now claimed
        }
        lock.unlock();

        launch.runnable->runTask(task_id, launch.num_total_tasks);

        lock.lock();
        if (++launch.num_finished == launch.num_total_tasks) {
            completeLaunch(id);
        }
    }
}

// Caller must hold mutex_.
void TaskSystemParallelThreadPoolSleeping::makeReady(TaskID id) {
    if (launches_[id - first_id_].num_total_tasks <= 0) {
        completeLaunch(id);  // no task will ever finish it
        return;
    }
    ready_.push_back(id);
    work_available_.notify_all();
}

// Caller must hold mutex_.
void TaskSystemParallelThreadPoolSleeping::completeLaunch(TaskID id) {
    Launch& launch = launches_[id - first_id_];
    launch.done = true;
    for (TaskID dependent : launch.dependents) {
        if (--launches_[dependent - first_id_].num_pending_deps == 0) {
            makeReady(dependent);
        }
    }
    if (--num_unfinished_ == 0) {
        all_done_.notify_all();
    }
}

void TaskSystemParallelThreadPoolSleeping::run(IRunnable* runnable, int num_total_tasks) {
    runAsyncWithDeps(runnable, num_total_tasks, std::vector<TaskID>());
    sync();
}

TaskID TaskSystemParallelThreadPoolSleeping::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                              const std::vector<TaskID>& deps) {
    std::lock_guard<std::mutex> lock(mutex_);
    TaskID id = first_id_ + static_cast<TaskID>(launches_.size());
    launches_.emplace_back(runnable, num_total_tasks);
    num_unfinished_++;

    for (TaskID dep : deps) {
        // Ids below first_id_ were retired by an earlier sync().
        if (dep >= first_id_ && !launches_[dep - first_id_].done) {
            launches_[dep - first_id_].dependents.push_back(id);
            launches_.back().num_pending_deps++;
        }
    }
    if (launches_.back().num_pending_deps == 0) {
        makeReady(id);
    }
    return id;
}

void TaskSystemParallelThreadPoolSleeping::sync() {
    std::unique_lock<std::mutex> lock(mutex_);
    all_done_.wait(lock, [this] { return num_unfinished_ == 0; });
    // Everything has completed, so the records can be dropped. Ids keep
    // increasing, which keeps older ids recognisable as complete.
    first_id_ += static_cast<TaskID>(launches_.size());
    launches_.clear();
}
