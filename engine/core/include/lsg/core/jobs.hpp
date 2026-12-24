#pragma once

#include <cstddef>

namespace lsg::core {

// Single-worker, fixed-capacity job queue. The owner thread calls run_one();
// producers may submit from multiple threads. Tasks must not outlive the queue.
class JobQueue final {
public:
    using JobFunction = void (*)(void*) noexcept;

    explicit JobQueue(std::size_t capacity);
    ~JobQueue();

    JobQueue(const JobQueue&) = delete;
    JobQueue& operator=(const JobQueue&) = delete;
    JobQueue(JobQueue&&) = delete;
    JobQueue& operator=(JobQueue&&) = delete;

    [[nodiscard]] bool submit(JobFunction function, void* context) noexcept;
    [[nodiscard]] bool run_one() noexcept;
    [[nodiscard]] std::size_t pending() const noexcept;
    [[nodiscard]] std::size_t capacity() const noexcept;

private:
    struct Impl;
    Impl* impl_;
};

} // namespace lsg::core
