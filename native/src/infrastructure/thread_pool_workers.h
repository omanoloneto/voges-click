#pragma once

#include "application/workers.h"

namespace click::infrastructure {

// As tarefas no pool de threads do Qt, uma por núcleo.
class ThreadPoolWorkers final : public application::Workers {
public:
    void run(std::size_t count, const std::function<void(std::size_t)> &task) override;
};

} // namespace click::infrastructure
