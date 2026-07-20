#include "ThreadPool.h"
#include <iostream>

static std::mutex g_cout_mutex;

void taskA() {
    auto id = std::this_thread::get_id();
    {
        std::lock_guard<std::mutex> lock(g_cout_mutex);
        std::cout << "Thread " << id << " Task A started" << std::endl;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    {
        std::lock_guard<std::mutex> lock(g_cout_mutex);
        std::cout << "Thread " << id << " Task A finished" << std::endl;
    }
}

int taskB(int x) {
    auto id = std::this_thread::get_id();
    {
        std::lock_guard<std::mutex> lock(g_cout_mutex);
        std::cout << "Thread " << id << " Task B started with x=" << x << std::endl;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    int result = x * x;
    {
        std::lock_guard<std::mutex> lock(g_cout_mutex);
        std::cout << "Thread " << id << " Task B finished, result=" << result << std::endl;
    }
    return result;
}

double taskC(int a, double b, const std::string& name) {
    auto id = std::this_thread::get_id();
    {
        std::lock_guard<std::mutex> lock(g_cout_mutex);
        std::cout << "Thread " << id << " Task C started: a=" << a
            << ", b=" << b << ", name=" << name << std::endl;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    double result = a * b;
    {
        std::lock_guard<std::mutex> lock(g_cout_mutex);
        std::cout << "Thread " << id << " Task C finished, result=" << result << std::endl;
    }
    return result;
}

int main() {
    try {
        ThreadPool pool(4);
        auto futureA = pool.enqueue(taskA);
        auto futureB = pool.enqueue(taskB, 5);
        auto futureC = pool.enqueue(taskC, 10, 3.14, "DeVigenere");
        std::vector<std::future<int>> futures;

        int resultB = futureB.get();
        double resultC = futureC.get();

        std::cout << "Task B result: " << resultB << std::endl;
        std::cout << "Task C result: " << resultC << std::endl;

        for (std::size_t i = 0; i < futures.size(); ++i) {
            int result = futures[i].get();
            std::cout << "Task B" << i << " result: " << result << std::endl;
        }

        futureA.wait();
        std::cout << "Task A completed" << std::endl;
        pool.shutdown();

        try {
            auto futureFail = pool.enqueue(taskA);
        }
        catch (const std::runtime_error& e) {
            std::cout << "Caught expected exception: " << e.what() << std::endl;
        }

    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}