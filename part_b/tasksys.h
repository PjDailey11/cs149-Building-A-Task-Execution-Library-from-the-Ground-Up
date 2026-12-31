#ifndef _TASKSYS_H
#define _TASKSYS_H

#include "itasksys.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

/*
 * TaskSystemSerial: This class is the student's implementation of a
 * serial task execution engine.  See definition of ITaskSystem in
 * itasksys.h for documentation of the ITaskSystem interface.
 */
class TaskSystemSerial: public ITaskSystem {
    public:
        TaskSystemSerial(int num_threads);
        ~TaskSystemSerial();
        const char* name();
        void run(IRunnable* runnable, int num_total_tasks);
        TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                const std::vector<TaskID>& deps);
        void sync();
};

/*
 * TaskSystemParallelSpawn: This class is the student's implementation of a
 * parallel task execution engine that spawns threads in every run()
 * call.  See definition of ITaskSystem in itasksys.h for documentation
 * of the ITaskSystem interface.
 */
class TaskSystemParallelSpawn: public ITaskSystem {
    public:
        TaskSystemParallelSpawn(int num_threads);
        ~TaskSystemParallelSpawn();
        const char* name();
        void run(IRunnable* runnable, int num_total_tasks);
        TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                const std::vector<TaskID>& deps);
        void sync();
    private:
        int num_threads_;
};

/*
 * TaskSystemParallelThreadPoolSpinning: This class is the student's
 * implementation of a parallel task execution engine that uses a
 * thread pool. See definition of ITaskSystem in itasksys.h for
 * documentation of the ITaskSystem interface.
 */
class TaskSystemParallelThreadPoolSpinning: public ITaskSystem {
    public:
        TaskSystemParallelThreadPoolSpinning(int num_threads);
        ~TaskSystemParallelThreadPoolSpinning();
        const char* name();
        void run(IRunnable* runnable, int num_total_tasks);
        TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                const std::vector<TaskID>& deps);
        void sync();
    private:
        void workerLoop();

        std::vector<std::thread> threads_;
        std::atomic<bool> stop_;

        // Current bulk launch. All fields below are guarded by mutex_.
        std::mutex mutex_;
        IRunnable* runnable_;
        int num_total_tasks_;
        int next_task_;
        int num_finished_;
};

/*
 * TaskSystemParallelThreadPoolSleeping: This class is the student's
 * optimized implementation of a parallel task execution engine that uses
 * a thread pool. See definition of ITaskSystem in
 * itasksys.h for documentation of the ITaskSystem interface.
 */
class TaskSystemParallelThreadPoolSleeping: public ITaskSystem {
    public:
        TaskSystemParallelThreadPoolSleeping(int num_threads);
        ~TaskSystemParallelThreadPoolSleeping();
        const char* name();
        void run(IRunnable* runnable, int num_total_tasks);
        TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                const std::vector<TaskID>& deps);
        void sync();
    private:
        // Bookkeeping for one bulk task launch.
        struct Launch {
            Launch(IRunnable* r, int n)
                : runnable(r), num_total_tasks(n), next_task(0), num_finished(0),
                  num_pending_deps(0), done(false) {}

            IRunnable* runnable;
            int num_total_tasks;
            int next_task;         // next unclaimed task id
            int num_finished;      // tasks that have returned
            int num_pending_deps;  // dependencies not yet complete
            bool done;
            std::vector<TaskID> dependents;  // launches waiting on this one
        };

        void workerLoop();
        void makeReady(TaskID id);
        void completeLaunch(TaskID id);

        std::vector<std::thread> threads_;

        // All fields below are guarded by mutex_.
        std::mutex mutex_;
        std::condition_variable work_available_;  // workers wait here
        std::condition_variable all_done_;        // sync() waits here
        bool stop_;
        std::deque<Launch> launches_;  // launches_[i] has id first_id_ + i
        std::deque<TaskID> ready_;     // launches with unclaimed tasks
        TaskID first_id_;
        int num_unfinished_;           // launches not yet complete
};

#endif
