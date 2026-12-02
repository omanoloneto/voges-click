#pragma once

#include "domain/document.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace click::application {

// A figura que está sendo editada e o histórico de desfazer dela. Cada passo
// é a figura inteira de antes; como os passos dividem os tiles que não
// mudaram, um passo só custa os tiles que a figura atual não mostra mais.
class PictureHistory {
public:
    // Memória que os passos de desfazer podem ocupar além da própria figura.
    static constexpr std::int64_t defaultHistoryBytes = std::int64_t {1024} * 1024 * 1024;

    explicit PictureHistory(
        domain::Document picture, std::int64_t historyBytes = defaultHistoryBytes);

    [[nodiscard]] const domain::Document &picture() const noexcept { return *m_picture; }

    [[nodiscard]] int activeLayerId() const noexcept { return m_activeId; }
    [[nodiscard]] std::size_t activeLayerIndex() const noexcept;
    [[nodiscard]] const domain::Layer &activeLayer() const noexcept;
    // Id que não é de nenhuma camada é ignorado.
    void setActiveLayer(int id);

    [[nodiscard]] int newLayerId() noexcept { return m_nextId++; }

    // Um passo de desfazer. Commits seguidos com a mesma mergeKey, como os
    // tiques de um controle deslizante, contam como um passo só.
    void commit(domain::Document next, std::optional<std::string_view> mergeKey = std::nullopt,
        std::optional<int> activeId = std::nullopt);

    [[nodiscard]] bool canUndo() const noexcept { return !m_undo.empty(); }
    [[nodiscard]] bool canRedo() const noexcept { return !m_redo.empty(); }
    void undo();
    void redo();

    // Figura nova ou aberta: o histórico da anterior vai embora.
    void replace(domain::Document picture);

    // Desfazer até o ponto salvo deixa a figura limpa de novo.
    void markSaved();
    [[nodiscard]] bool isDirty() const noexcept { return m_picture != m_saved; }

    // Cresce a cada mudança nos pixels: trabalho lento começado numa figura
    // mais velha consegue saber que ficou para trás.
    [[nodiscard]] std::uint64_t revision() const noexcept { return m_revision; }

    // O que os passos de desfazer ocupam além do que a figura atual mostra.
    [[nodiscard]] std::int64_t undoBytes() const;

private:
    using Step = std::shared_ptr<const domain::Document>;

    void changed(bool keepMerge);
    void trim();

    std::int64_t m_historyBytes;
    Step m_picture;
    Step m_saved;
    std::vector<Step> m_undo;
    std::vector<Step> m_redo;
    int m_activeId;
    int m_nextId;
    std::optional<std::string> m_mergeKey;
    std::uint64_t m_revision = 0;
};

} // namespace click::application
