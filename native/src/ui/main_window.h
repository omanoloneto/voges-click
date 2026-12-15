#pragma once

#include "application/interface_language.h"
#include "application/picture_file.h"
#include "application/workers.h"

#include <QFutureWatcher>
#include <QMainWindow>

#include <expected>
#include <optional>

class QAction;
class QActionGroup;
class QLabel;
class QMenu;

namespace click::application {
class LanguageChoice;
}

namespace click::ui {

class CanvasView;
class InterfaceTranslator;
class PictureEditor;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    // languages, translator, reader e workers são de quem chama e precisam viver
    // mais que a janela.
    MainWindow(application::LanguageChoice &languages, InterfaceTranslator &translator,
        const application::PictureReader &reader, application::Workers &workers,
        QWidget *parent = nullptr);

    [[nodiscard]] CanvasView &canvas() const noexcept { return *m_canvas; }
    [[nodiscard]] PictureEditor &editor() const noexcept { return *m_editor; }

    // Abre o arquivo fora da thread da interface; a figura aparece quando chega.
    void openFile(const QString &path);

protected:
    void changeEvent(QEvent *event) override;

Q_SIGNALS:
    // o arquivo pedido em openFile chegou, aberto ou não
    void fileOpened(bool opened);

private:
    using Opened = std::expected<application::ReadPicture, application::ReadFailure>;

    void buildMenus();
    void buildEditMenus();
    void retranslate();
    void chooseLanguage(std::optional<application::InterfaceLanguage> language);
    void chooseFile();
    void showOpened(const QString &path, const Opened &opened);
    void showStatus();
    void refreshHistory();

    application::LanguageChoice &m_languages;
    InterfaceTranslator &m_translator;
    const application::PictureReader &m_reader;
    CanvasView *m_canvas = nullptr;
    PictureEditor *m_editor = nullptr;
    QFutureWatcher<Opened> *m_opening = nullptr;
    QString m_openingPath;
    QLabel *m_status = nullptr;
    QMenu *m_fileMenu = nullptr;
    QMenu *m_editMenu = nullptr;
    QMenu *m_viewMenu = nullptr;
    QMenu *m_toolMenu = nullptr;
    QAction *m_openAction = nullptr;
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
