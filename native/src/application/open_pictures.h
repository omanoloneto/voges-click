#pragma once

#include "application/picture_history.h"
#include "application/picture_source.h"
#include "domain/selection.h"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace click::application {

// Uma figura aberta no editor, com o histórico dela.
class OpenPicture {
public:
    OpenPicture(domain::Document picture, PictureSource from,
        std::optional<std::filesystem::path> file, bool placeholder);

    PictureHistory history;
    PictureSource source;
    // o arquivo que ela mostra, também quando o Salvar não grava por cima dele
    std::optional<std::filesystem::path> origin;
    // para o nome das camadas novas: "Camada 1", "Camada 2"...
    int layersAdded = 0;
    // vazia quando nada está selecionado; dividida com o que pinta em outra thread
    std::shared_ptr<const domain::Selection> selection;

    // A figura que o app abriu sozinho e ninguém mexeu: um arquivo aberto toma o lugar dela.
    [[nodiscard]] bool isUntouched() const noexcept;

private:
    bool m_placeholder;
};

// As figuras abertas, uma delas na frente. Sempre há ao menos uma.
class OpenPictures {
public:
    using BlankPicture = std::function<domain::Document()>;

    // blank faz a figura que o app abre sozinho, no começo e quando a última fecha.
    explicit OpenPictures(BlankPicture blank);

    [[nodiscard]] std::size_t count() const noexcept { return m_pictures.size(); }
    [[nodiscard]] std::size_t activeIndex() const noexcept { return m_active; }
    [[nodiscard]] OpenPicture &active() const noexcept { return *m_pictures[m_active]; }
    [[nodiscard]] OpenPicture &at(std::size_t index) const noexcept { return *m_pictures[index]; }
    [[nodiscard]] std::optional<std::size_t> indexOf(const OpenPicture &picture) const noexcept;

    // Uma figura nova, na frente.
    OpenPicture &add(domain::Document picture);
    // Um arquivo aberto, na frente: no lugar da figura do começo, se ninguém mexeu nela, ou como
    // mais uma. Devolve a figura do começo que saiu, para quem chama soltar depois de parar de
    // usá-la.
    std::unique_ptr<OpenPicture> open(domain::Document picture, PictureSource source,
        std::optional<std::filesystem::path> origin);
    // Traz para a frente a figura do arquivo em path; falso quando ele não está aberto.
    bool showFile(const std::filesystem::path &path);

    void activate(std::size_t index);
    void next();
    void previous();
    // Tira a figura da lista e a devolve, para quem chama soltar depois de parar de usá-la. A
    // última deixa uma figura nova em branco.
    std::unique_ptr<OpenPicture> close(std::size_t index);

private:
    OpenPicture &push(std::unique_ptr<OpenPicture> picture);

    BlankPicture m_blank;
    std::vector<std::unique_ptr<OpenPicture>> m_pictures;
    std::size_t m_active = 0;
};

} // namespace click::application
