#ifndef THREADPOOL_H
#define THREADPOOL_H

#include <condition_variable>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <stop_token>
#include <thread>
#include <vector>

class ThreadPool {
    typedef unsigned int uint;

    public:
        explicit ThreadPool(uint numThreads);
        ~ThreadPool();

        template<typename F, typename... Args>
        auto Submit(F&& f, Args&&... args)->std::future<std::invoke_result_t<F, Args...>>;

        void RequestStop();

    private:
        void WorkerThread(const std::stop_token& stopToken);

        std::vector<std::jthread> Workers;
        std::queue<std::function<void()>> Tasks;

        std::mutex Mutex;
        std::condition_variable_any Condition;
        std::atomic<bool> Stop{false};
};

#endif //THREADPOOL_H