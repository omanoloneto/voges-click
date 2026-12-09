// Alvo do libFuzzer para o leitor de PSD: qualquer sequência de bytes tem de
// voltar como figura ou como falha, sem quebrar nem passar dos limites.
#include "infrastructure/psd_reader.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace {

// o limite do app deixa uma camada de 3,6 GB passar, o que a máquina da CI não tem
constexpr std::uint64_t fuzzMemoryLimit = std::uint64_t {256} * 1024 * 1024;

} // namespace

// o nome é o que o libFuzzer chama
// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
    const auto read = click::infrastructure::readPsd(std::span(data, size), fuzzMemoryLimit);
    // o que abrir precisa ser uma figura que o resto do app aceita
    if (read.has_value()) {
        const auto &document = read->document;
        static_cast<void>(document.layers().front().pixels.opaqueBounds());
    }
    return 0;
}
