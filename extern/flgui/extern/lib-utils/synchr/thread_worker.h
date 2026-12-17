#pragma once
#include <thread>
#include <atomic>
#include <future>
#include <functional>
#include <cassert>

class thread_worker {
    std::thread::id main_id = std::this_thread::get_id();
    std::thread worker;
    
    std::move_only_function<void()> task; // Допускает move-only объекты внутри
	
	// used as for syncronization and also as signal dispatcher
    std::atomic<int> state{0};            // 0 - свободен, 1 - задача, 2 - выход

    void check_thread() const { assert(std::this_thread::get_id() == main_id); }

    void loop() {
        while (true) {
            state.wait(0);
            if (state == 2) break;
            
            if (task) {
				task();
                //[](auto& t) noexcept { t(); }(task);
            }
            
            task = nullptr;
			
			if(state == 1) // can be 2, so need check
				state = 0;
        }
    }

public:
    thread_worker() = default;
    ~thread_worker() {
        if (worker.joinable()) {
            state = 2; // after this is forbidden change state
            state.notify_one();
            worker.join();
        }
    }

    bool is_busy() { check_thread(); return state != 0; }

    template <typename F, typename... Args>
    auto start_work(F&& f, Args&&... args) {
        check_thread();
		assert(!is_busy());
        using ReturnType = std::invoke_result_t<F, Args...>;
        
        std::promise<ReturnType> promise;
        auto future = promise.get_future();

        // Захватываем саму promise по rvalue (std::move) без всяких shared_ptr
        task = [p = std::move(promise), f = std::forward<F>(f), ...args = std::forward<Args>(args)]() mutable {
            if constexpr (std::is_void_v<ReturnType>) {
                std::invoke(std::move(f), std::move(args)...);
                p.set_value();
            } else {
                p.set_value(std::invoke(std::move(f), std::move(args)...));
            }
        };

        if (!worker.joinable()) worker = std::thread(&thread_worker::loop, this);
        
        state = 1;
        state.notify_one();
        return future;
    }
};