#pragma once

#include "application/image_clipboard.h"
#include "application/interface_language.h"
#include "application/open_pictures.h"
#include "application/picture_file.h"
#include "application/picture_history.h"
#include "application/picture_source.h"
#include "application/text_layer.h"
#include "application/tool_settings.h"
#include "application/workers.h"
#include "ui/viewport.h"

#include <QFutureWatcher>
#include <QMainWindow>
#include <QStringList>

#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

class QAction;
class QActionGroup;
class QCloseEvent;
class QLabel;
class QMenu;
class QTabBar;
class QToolBar;

namespace click::application {
class LanguageChoice;
class Updates;
} // namespace click::application

namespace click::ui {

class CanvasView;
class ColorPanel;
class InterfaceTranslator;
class LayersPanel;
class PictureEditor;
class Prompts;
class ToolOptionsBar;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    // As dependências são de quem chama e precisam viver mais que a janela.
    struct Services {
        application::LanguageChoice &languages;
        InterfaceTranslator &translator;
        const application::PictureReader &reader;
        const application::PictureWriter &writer;
        const application::TextRenderer &text;
        application::ImageClipboard &clipboard;
        application::Workers &workers;
        Prompts &prompts;
        application::Updates *updates = nullptr;
    };

    explicit MainWindow(const Services &services, QWidget *parent = nullptr);
    ~MainWindow() override;
    MainWindow(const MainWindow &) = delete;
    MainWindow &operator=(const MainWindow &) = delete;

    [[nodiscard]] CanvasView &canvas() const noexcept { return *m_canvas; }
    [[nodiscard]] PictureEditor &editor() const noexcept { return *m_editor; }

    [[nodiscard]] const application::OpenPictures &pictures() const noexcept { return *m_pictures; }
    [[nodiscard]] const application::PictureSource &source() const noexcept
    {
        return m_pictures->active().source;
    }

    // Abre o arquivo fora da thread da interface, numa aba nova; a figura aparece quando chega.
    // Um arquivo que já está aberto só vem para a frente.
    void openFile(const QString &path) { openFiles({path}); }
    void openFiles(const QStringList &paths);
    // Uma figura sem arquivo, como um arquivo aberto: no lugar da do começo ou numa aba nova.
    void openPicture(domain::Document picture);
    // Pergunta o tamanho e abre uma figura branca numa aba nova.
    void newPicture();
    // Pergunta antes, se a figura tem alterações.
    void closePicture(std::size_t index);
    // Gravam fora da thread da interface; then indica se a revisão inteira foi salva.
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
    void buildSelectMenu();
    void buildToolBar();
    void buildStatusBar();
    void addUpdates(application::Updates &updates);
    void applyAppearance();
    // O canvas da ferramenta: o que o botão esquerdo faz quando não pinta e o cursor.
    void showTool(application::Tool tool);
    void layerCommand(
        QAction *action, const std::function<bool(application::PictureHistory &)> &command);
    void addLayer();
    void renameLayer();
    void addText(QPointF at);
    void copy();
    void cut();
    void paste();
    void buildAdjustmentsMenu();
    void buildImageMenu();
    void retranslate();
    void chooseLanguage(std::optional<application::InterfaceLanguage> language);
    void chooseFiles();
    void advanceOpenQueue();
    void showOpened(const QString &path, const Opened &opened);
    // A figura da frente vai para o editor, com o zoom e o lugar em que estava.
    void showActive();
    // A figura saiu da lista: nada aqui pode continuar apontando para ela.
    void forget(const application::OpenPicture *picture);
    void refreshTabs();
    void write(const application::SaveLocation &location, std::function<void(bool)> then);
    void showWritten(const Written &written);
    // Segue com proceed quando a figura da frente pode ir embora: salva, ou a pessoa abriu mão.
    void confirmDiscard(const std::function<void()> &proceed);
    // O mesmo para cada figura com alterações, mostrando cada uma antes; given são as já
    // resolvidas.
    using Confirmed = std::unordered_map<const application::OpenPicture *, std::uint64_t>;
    void confirmDiscardAll(
        const std::function<void()> &proceed, const std::shared_ptr<Confirmed> &given);
    [[nodiscard]] static QString pictureName(const application::OpenPicture &picture);
    [[nodiscard]] static domain::Document blankPicture(int width, int height);
    void showStatus();
    void refreshHistory();

    application::LanguageChoice &m_languages;
    InterfaceTranslator &m_translator;
    const application::PictureReader &m_reader;
    const application::PictureWriter &m_writer;
    const application::TextRenderer &m_text;
    application::ImageClipboard &m_clipboard;
    application::Workers &m_workers;
    // a última cópia deste app: colada, volta para o lugar de onde saiu, como no 1.x
    struct Copied {
        std::uint64_t mark = 0;
        int left = 0;
        int top = 0;
    };
    Copied m_copied;
    Prompts &m_prompts;
    std::unique_ptr<application::OpenPictures> m_pictures;
    // a figura que o editor mostra; difere da da frente só durante a troca
    const application::OpenPicture *m_shown = nullptr;
    // o zoom e o lugar de cada figura que não está na frente
    std::unordered_map<const application::OpenPicture *, Viewport> m_views;
    QTabBar *m_tabs = nullptr;
    bool m_refreshingTabs = false;
    CanvasView *m_canvas = nullptr;
    PictureEditor *m_editor = nullptr;
    LayersPanel *m_layersPanel = nullptr;
    ColorPanel *m_colorPanel = nullptr;
    QFutureWatcher<Opened> *m_opening = nullptr;
    QStringList m_openQueue;
    QFutureWatcher<Written> *m_saving = nullptr;
    application::SaveLocation m_savingTo;
    application::OpenPicture *m_savingPicture = nullptr;
    std::uint64_t m_savingRevision = 0;
    bool m_savingEverything = false;
    std::function<void(bool)> m_afterSave;
    bool m_closing = false;
    bool m_launchingUpdater = false;
    QLabel *m_status = nullptr;
    QLabel *m_dimensions = nullptr;
    QLabel *m_sizeIcon = nullptr;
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
    QAction *m_newAction = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_closeAction = nullptr;
    QAction *m_nextPictureAction = nullptr;
    QAction *m_previousPictureAction = nullptr;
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
    QAction *m_pickerAction = nullptr;
    QAction *m_fillAction = nullptr;
    QAction *m_gradientAction = nullptr;
    QAction *m_lineAction = nullptr;
    QAction *m_rectangleAction = nullptr;
    QAction *m_ellipseAction = nullptr;
    QAction *m_textAction = nullptr;
    QAction *m_marqueeAction = nullptr;
    QAction *m_ellipseMarqueeAction = nullptr;
    QAction *m_lassoAction = nullptr;
    QAction *m_moveAction = nullptr;
    QAction *m_handAction = nullptr;
    QAction *m_zoomToolAction = nullptr;
    QToolBar *m_toolBar = nullptr;
    ToolOptionsBar *m_options = nullptr;
    QMenu *m_selectMenu = nullptr;
    QAction *m_selectAllAction = nullptr;
    QAction *m_deselectAction = nullptr;
    QAction *m_invertSelectionAction = nullptr;
    QAction *m_deleteSelectionAction = nullptr;
    QAction *m_fillForegroundAction = nullptr;
    QAction *m_fillBackgroundAction = nullptr;
    QAction *m_copyAction = nullptr;
    QAction *m_transformAction = nullptr;
    QAction *m_cutAction = nullptr;
    QAction *m_pasteAction = nullptr;
    QMenu *m_adjustmentsMenu = nullptr;
    QAction *m_brightnessContrastAction = nullptr;
    QAction *m_hueSaturationAction = nullptr;
    QAction *m_invertColorsAction = nullptr;
    QAction *m_grayscaleAction = nullptr;
    QMenu *m_imageMenu = nullptr;
    QAction *m_cropToSelectionAction = nullptr;
    QAction *m_resizeAction = nullptr;
    QAction *m_rotateLeftAction = nullptr;
    QAction *m_rotateRightAction = nullptr;
    QAction *m_flipHorizontalAction = nullptr;
    QAction *m_flipVerticalAction = nullptr;
    QAction *m_cropAction = nullptr;
    std::vector<std::pair<QAction *, application::Tool>> m_toolActions;
    QAction *m_swapColorsAction = nullptr;
    QAction *m_resetColorsAction = nullptr;
    QMenu *m_languageMenu = nullptr;
    QActionGroup *m_languageGroup = nullptr;
    QAction *m_systemLanguageAction = nullptr;
    QAction *m_quitAction = nullptr;
};

} // namespace click::ui
