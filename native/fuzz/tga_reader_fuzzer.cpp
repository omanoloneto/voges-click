// Alvo do libFuzzer para o leitor de TGA: qualquer sequência de bytes tem de
// voltar como imagem ou como falha, sem quebrar nem passar dos limites.
#include "infrastructure/tga_reader.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace {

// o limite do app deixa uma imagem de 3,6 GB passar, o que a máquina da CI não tem
constexpr std::uint64_t fuzzMemoryLimit = std::uint64_t {256} * 1024 * 1024;

} // namespace

// o nome é o que o libFuzzer chama
// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
    static_cast<void>(click::infrastructure::readTga(std::span(data, size), fuzzMemoryLimit));
    return 0;
}
