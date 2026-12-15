#pragma once
#include "overlay.hpp"
#include <condition_variable>
#include <deque>
#include <exception>
#include <mutex>
#include <thread>
#include <utility>
struct Worker {
    struct Job {
        Frame frame;
        std::vector<yolo::Box> boxes;
    };
    std::mutex mu;
    std::condition_variable cv;
    std::deque<std::unique_ptr<Job>> q;
    size_t done = 0;
    bool quit = false;
    std::exception_ptr failure;
    std::thread thread;
    Worker()
        : thread([this] {
              try {
                  for (;;) {
                      std::unique_lock<std::mutex> l(mu);
                      cv.wait(l, [&] { return quit || !q.empty(); });
                      if (q.empty())
                          return;
                      auto job = std::move(q.front());
                      q.pop_front();
                      l.unlock();
                      cv.notify_one();
                      job->frame.paint(job->boxes);
                      ++done;
                  }
              } catch (...) {
                  std::lock_guard<std::mutex> guard(mu);
                  failure = std::current_exception();
                  quit = true;
                  cv.notify_all();
              }
          }) {}
    void enqueue(Frame &src, std::vector<yolo::Box> boxes) {
        auto j = std::make_unique<Job>();
        j->frame.buf = std::exchange(src.buf, nullptr);
        j->boxes = std::move(boxes);
        std::unique_lock<std::mutex> l(mu);
        cv.wait(l, [&] { return quit || q.size() < 3; });
        if (failure)
            std::rethrow_exception(failure);
        q.push_back(std::move(j));
        l.unlock();
        cv.notify_one();
    }
    void stop() {
        {
            std::lock_guard<std::mutex> l(mu);
            quit = true;
        }
        cv.notify_one();
        if (thread.joinable())
            thread.join();
    }
    void drain() {
        stop();
        if (failure)
            std::rethrow_exception(failure);
    }
    ~Worker() {
        stop();
    }
};
