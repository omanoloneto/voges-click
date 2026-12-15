#pragma once

#include "application/save_format.h"
#include "domain/document.h"

#include <cstdint>
#include <expected>
#include <filesystem>
#include <span>
#include <vector>

namespace click::application {

// Toda a memória que os pixels de um arquivo podem pedir ao abrir: um PSD de
// 100 MB pode prometer dezenas de GB em camadas comprimidas.
constexpr std::uint64_t readMemoryLimit = std::uint64_t {4} * 1024 * 1024 * 1024;

// Por que um arquivo não abriu.
enum class ReadFailure : std::uint8_t {
    // não é uma figura, ou está estragado
    NotAPicture,
    // uma figura de um tipo que ainda não lemos
    Unsupported,
    // passa do tamanho de figura ou da memória que um arquivo pode pedir
    TooLarge,
    // o arquivo não existe ou o sistema não deixou ler
    CouldNotRead,
};

// Quanto do arquivo chegou à figura.
enum class ReadLoss : std::uint8_t {
    None,
    // as camadas vieram, mas não tudo o que tinham: grupos, máscaras, efeitos, texto editável
    Simplified,
    // só a figura pronta veio, numa camada só
    Flattened,
};

struct ReadPicture {
    domain::Document document;
    ReadLoss loss = ReadLoss::None;
};

// Abre um arquivo de figura de qualquer formato que o app abre. Pode demorar:
// quem chama não usa a thread da interface. Pode ser chamado de várias threads.
class PictureReader {
public:
    virtual ~PictureReader() = default;

    [[nodiscard]] virtual std::expected<ReadPicture, ReadFailure> readFile(
        const std::filesystem::path &path) const = 0;
};

enum class WriteFailure : std::uint8_t {
    // o codificador do formato recusou a figura
    CouldNotEncode,
    // o sistema não deixou gravar o arquivo
    CouldNotWrite,
};

// Os bytes de um arquivo da figura. Só o PSD guarda as camadas; os outros
// formatos recebem a figura pronta.
class PictureWriter {
public:
    virtual ~PictureWriter() = default;

    [[nodiscard]] virtual std::expected<std::vector<std::uint8_t>, WriteFailure> write(
        const domain::Document &document, SaveFormat format) const = 0;

    // Grava o arquivo inteiro ou nada: o arquivo que já estava lá só é trocado no fim. Pode
    // demorar: quem chama não usa a thread da interface.
    [[nodiscard]] virtual std::expected<void, WriteFailure> writeFile(
        const domain::Document &document, SaveFormat format,
        const std::filesystem::path &path) const = 0;
};

} // namespace click::application
