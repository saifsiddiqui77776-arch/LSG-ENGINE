#include "lsg/core/jobs.hpp"

#include <mutex>
#include <vector>

namespace lsg::core {

struct JobQueue::Impl final {
    struct Job final {
        JobFunction function = nullptr;
        void* context = nullptr;
    };

    explicit Impl(std::size_t requested_capacity)
        : slots(requested_capacity), capacity(requested_capacity) {}

    std::vector<Job> slots;
    const std::size_t capacity;
    mutable std::mutex mutex;
    std::size_t head = 0;
    std::size_t count = 0;
};

JobQueue::JobQueue(std::size_t capacity) : impl_(new Impl(capacity)) {}
JobQueue::~JobQueue() { delete impl_; }

bool JobQueue::submit(JobFunction function, void* context) noexcept {
    if (function == nullptr || impl_->capacity == 0) {
        return false;
    }
    std::lock_guard lock(impl_->mutex);
    if (impl_->count == impl_->capacity) {
        return false;
    }
    const auto tail = (impl_->head + impl_->count) % impl_->capacity;
    impl_->slots[tail] = {function, context};
    ++impl_->count;
    return true;
}

bool JobQueue::run_one() noexcept {
    Impl::Job job{};
    {
        std::lock_guard lock(impl_->mutex);
        if (impl_->count == 0) {
            return false;
        }
        job = impl_->slots[impl_->head];
        impl_->head = (impl_->head + 1) % impl_->capacity;
        --impl_->count;
    }
    job.function(job.context);
    return true;
}

std::size_t JobQueue::pending() const noexcept {
    std::lock_guard lock(impl_->mutex);
    return impl_->count;
}

std::size_t JobQueue::capacity() const noexcept { return impl_->capacity; }

} // namespace lsg::core
