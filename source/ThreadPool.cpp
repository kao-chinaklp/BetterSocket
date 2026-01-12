#include "ThreadPool.h"

ThreadPool::ThreadPool(uint numThreads) {
    for(uint i=0;i<numThreads;++i)
        Workers.emplace_back([this](const std::stop_token& token){WorkerThread(token);});
}

ThreadPool::~ThreadPool() {
    RequestStop();
}

void ThreadPool::WorkerThread(const std::stop_token& stopToken) {
    while(!stopToken.stop_requested()) {
        std::function<void()> task;
        {
            std::unique_lock lock(Mutex);
            Condition.wait(lock, stopToken, [this]{return Stop.load()||!Tasks.empty();});

            if(Stop.load()&&Tasks.empty())return;
            if(stopToken.stop_requested()&&Tasks.empty())return;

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

void ThreadPool::RequestStop() {
    {
        std::unique_lock lock(Mutex);
        Stop=true;
    }

    for (auto& worker:Workers)worker.request_stop();
    Condition.notify_all();
}