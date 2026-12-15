#include "infrastructure/thread_pool_workers.h"

#include <QtConcurrent/QtConcurrentMap>

#include <algorithm>
#include <exception>
#include <mutex>
#include <numeric>
#include <vector>

namespace click::infrastructure {

void ThreadPoolWorkers::run(std::size_t count, const std::function<void(std::size_t)> &task)
{
    if (count <= 1) {
        for (std::size_t index = 0; index < count; ++index) {
            task(index);
        }
        return;
    }
    std::vector<std::size_t> indexes(count);
    std::ranges::iota(indexes, std::size_t {0});
    std::mutex guard;
    std::exception_ptr failure;
    // a exceção de uma thread de trabalho não pode escapar dela: volta para quem chamou
    QtConcurrent::blockingMap(indexes, [&task, &guard, &failure](std::size_t index) {
        try {
            task(index);
        } catch (...) {
            const std::scoped_lock lock(guard);
            if (!failure) {
                failure = std::current_exception();
            }
        }
    });
    if (failure) {
        std::rethrow_exception(failure);
    }
}

} // namespace click::infrastructure
