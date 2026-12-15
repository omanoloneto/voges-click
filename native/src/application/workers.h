#pragma once

#include <cstddef>
#include <functional>

namespace click::application {

// Faz task(0) até task(count - 1), talvez ao mesmo tempo, e volta quando todas
// acabaram. As tarefas não podem escrever no mesmo dado. Uma exceção de uma
// delas volta para quem chamou, depois que as outras acabam.
class Workers {
public:
    virtual ~Workers() = default;

    virtual void run(std::size_t count, const std::function<void(std::size_t)> &task) = 0;
};

// Uma de cada vez, nesta thread: para os testes, e onde não há outras.
class SequentialWorkers final : public Workers {
public:
    void run(std::size_t count, const std::function<void(std::size_t)> &task) override
    {
        for (std::size_t index = 0; index < count; ++index) {
            task(index);
        }
    }
};

} // namespace click::application
