#include "ThreadPool.h"

ThreadPool::ThreadPool(uint numThreads) {
    for(uint i=0;i<numThreads;++i)
        Workers.emplace_back(&ThreadPool::WorkerThread, this);
}

ThreadPool::~ThreadPool() {
    Stop=true;
    Condition.notify_all();
    for(std::thread &worker:Workers)
        if(worker.joinable())worker.join();
}

void ThreadPool::WorkerThread() {
    while(!Stop) {
        std::function<void()> task;
        {
            std::unique_lock lock(Mutex);

            // Wait until there is a task or the pool is stopped
            Condition.wait(lock, [this]{return Stop||!Tasks.empty();});
            if(Stop&&Tasks.empty())return;
            task=std::move(Tasks.front());
            Tasks.pop();
        }
        task();
    }
}

template<typename F, typename... Args>
auto ThreadPool::Submit(F&& f, Args&&... args)->std::future<std::invoke_result_t<F, Args...>> {
    using RetType=std::invoke_result_t<F, Args...>;

    // Packaging function and parameter table
    auto task=std::make_shared<std::packaged_task<RetType()>>(std::bind(std::forward<F>(f), std::forward<Args>(args)...));
    std::future<RetType> res=task->get_future();
    {
        // Add task to the queue
        std::unique_lock lock(Mutex);
        Tasks.emplace([task](){(*task)();});
    }

    // Notify one worker thread
    Condition.notify_one();
    return res;
}