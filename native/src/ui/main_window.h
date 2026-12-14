#pragma once

#include "application/interface_language.h"
#include "application/picture_file.h"
#include "application/picture_history.h"
#include "application/picture_source.h"
#include "application/workers.h"

#include <QFutureWatcher>
#include <QMainWindow>

#include <cstdint>
#include <expected>
#include <functional>
#include <optional>

class QAction;
class QActionGroup;
class QCloseEvent;
class QLabel;
class QMenu;

namespace click::application {
class LanguageChoice;
}

namespace click::ui {

class CanvasView;
class InterfaceTranslator;
class LayersPanel;
class PictureEditor;
class Prompts;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    // As dependências são de quem chama e precisam viver mais que a janela.
    struct Services {
        application::LanguageChoice &languages;
        InterfaceTranslator &translator;
        const application::PictureReader &reader;
        const application::PictureWriter &writer;
        application::Workers &workers;
        Prompts &prompts;
    };

    explicit MainWindow(const Services &services, QWidget *parent = nullptr);

    [[nodiscard]] CanvasView &canvas() const noexcept { return *m_canvas; }
    [[nodiscard]] PictureEditor &editor() const noexcept { return *m_editor; }

    [[nodiscard]] const application::PictureSource &source() const noexcept { return m_source; }

    // Abre o arquivo fora da thread da interface; a figura aparece quando chega. Uma figura com
    // alterações pergunta antes se deve salvá-las.
    void openFile(const QString &path);
    // Gravam fora da thread da interface; then recebe se o arquivo foi gravado.
    void save(const std::function<void(bool)> &then = {});
    void saveAs(const std::function<void(bool)> &then = {});

protected:
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

Q_SIGNALS:
    // o arquivo pedido em openFile chegou, aberto ou não
    void fileOpened(bool opened);
    void fileSaved(bool saved);

private:
    using Opened = std::expected<application::ReadPicture, application::ReadFailure>;
    using Written = std::expected<void, application::WriteFailure>;

    void buildMenus();
    void buildEditMenus();
    void buildLayerMenu();
    void layerCommand(
        QAction *action, const std::function<bool(application::PictureHistory &)> &command);
    void addLayer();
    void renameLayer();
    void retranslate();
    void chooseLanguage(std::optional<application::InterfaceLanguage> language);
    void chooseFile();
    void startOpening(const QString &path);
    void showOpened(const QString &path, const Opened &opened);
    void write(const application::SaveLocation &location, std::function<void(bool)> then);
    void showWritten(const Written &written);
    // Segue com proceed quando a figura pode ir embora: salva, ou a pessoa abriu mão dela.
    void confirmDiscard(const std::function<void()> &proceed);
    [[nodiscard]] QString pictureName() const;
    void showStatus();
    void refreshHistory();

    application::LanguageChoice &m_languages;
    InterfaceTranslator &m_translator;
    const application::PictureReader &m_reader;
    const application::PictureWriter &m_writer;
    Prompts &m_prompts;
    application::PictureSource m_source;
    CanvasView *m_canvas = nullptr;
    PictureEditor *m_editor = nullptr;
    LayersPanel *m_layersPanel = nullptr;
    // para o nome das camadas novas: "Camada 1", "Camada 2"...
    int m_layersAdded = 0;
    QFutureWatcher<Opened> *m_opening = nullptr;
    QString m_openingPath;
    QFutureWatcher<Written> *m_saving = nullptr;
    application::SaveLocation m_savingTo;
    std::uint64_t m_savingRevision = 0;
    bool m_savingEverything = false;
    std::function<void(bool)> m_afterSave;
    bool m_closing = false;
    QLabel *m_status = nullptr;
    QMenu *m_fileMenu = nullptr;
    QMenu *m_editMenu = nullptr;
    QMenu *m_viewMenu = nullptr;
    QMenu *m_toolMenu = nullptr;
    QMenu *m_layerMenu = nullptr;
    QAction *m_newLayerAction = nullptr;
    QAction *m_duplicateLayerAction = nullptr;
    QAction *m_deleteLayerAction = nullptr;
    QAction *m_renameLayerAction = nullptr;
    QAction *m_mergeDownAction = nullptr;
    QAction *m_flattenAction = nullptr;
    QAction *m_raiseLayerAction = nullptr;
    QAction *m_lowerLayerAction = nullptr;
    QAction *m_raiseToTopAction = nullptr;
    QAction *m_lowerToBottomAction = nullptr;
    QAction *m_layerAboveAction = nullptr;
    QAction *m_layerBelowAction = nullptr;
    QAction *m_toggleLayerAction = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_saveAction = nullptr;
    QAction *m_saveAsAction = nullptr;
    QAction *m_undoAction = nullptr;
    QAction *m_redoAction = nullptr;
    QAction *m_zoomInAction = nullptr;
    QAction *m_zoomOutAction = nullptr;
    QAction *m_fitAction = nullptr;
    QAction *m_actualSizeAction = nullptr;
    QAction *m_brushAction = nullptr;
    QAction *m_pencilAction = nullptr;
    QAction *m_eraserAction = nullptr;
    QAction *m_smallerAction = nullptr;
    QAction *m_largerAction = nullptr;
    QAction *m_softerAction = nullptr;
    QAction *m_harderAction = nullptr;
    QMenu *m_languageMenu = nullptr;
    QActionGroup *m_languageGroup = nullptr;
    QAction *m_systemLanguageAction = nullptr;
    QAction *m_quitAction = nullptr;
};

} // namespace click::ui
