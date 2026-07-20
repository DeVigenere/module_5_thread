#pragma once
#include <thread>
#include <queue>
#include <functional>
#include <condition_variable>
#include <mutex>
#include <future>
#include <vector>
#include <atomic>

class ThreadPool {
private:
	std::queue<std::function<void()>> tasks;
	std::condition_variable conditions;
	std::mutex queue_mutex;
	std::vector<std::thread> workers;
	std::atomic<bool> stop;
	std::atomic<bool> shutdown_called;
public:
	explicit ThreadPool(std::size_t w) : stop(false), shutdown_called(false) {
		for (auto i = 0; i < w; i++) {
			workers.emplace_back([this] {
				while (true) {
					std::function<void()> task; {
						std::unique_lock<std::mutex> lock(queue_mutex);
						conditions.wait(lock, [this] {
							return stop || !tasks.empty();
							});
						if (stop && tasks.empty()) {
							return;
						}
						task = std::move(tasks.front());
						tasks.pop();
					}
					task();
				}
				});

		}
	}
	template <class F, class... Args>
	auto enqueue(F&& f, Args&&... args) -> std::future<typename std::invoke_result_t<F, Args...>> {
		using ReturnType = typename std::invoke_result_t<F, Args...>;
		if (shutdown_called || stop) {
			throw std::runtime_error("threadpool is shutdown");
		}
		auto bound_task = std::bind(std::forward<F>(f), std::forward<Args>(args)...);
		auto packaged_task = std::make_shared<std::packaged_task<ReturnType()>>(bound_task);
		auto future = packaged_task->get_future();
		{
			std::unique_lock<std::mutex> lock(queue_mutex);
			if (shutdown_called.load(std::memory_order_acquire)) {
				throw std::runtime_error("threadpool is shutdown");
			}
			if (stop.load(std::memory_order_acquire)) {
				throw std::runtime_error("threadpool is stopping");
			}

			tasks.emplace([packaged_task]() {
				(*packaged_task)();
				});

			conditions.notify_one();
		}
		return future;
	}
	
	void shutdown() {
		if (shutdown_called.exchange(true, std::memory_order_acq_rel)) {
			return;
		}
		{
			std::unique_lock<std::mutex> lock(queue_mutex);
			stop.store(true, std::memory_order_release);
		}
		conditions.notify_all();
		for (std::thread& worker : workers) {
			if (worker.joinable()) {
				worker.join();
			}
		}
	}

	~ThreadPool() {
		shutdown();
	}
};