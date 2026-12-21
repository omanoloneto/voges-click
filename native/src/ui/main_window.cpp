#include "ui/main_window.h"

#include "application/image_commands.h"
#include "application/language_choice.h"
#include "application/layer_commands.h"
#include "application/save_format.h"
#include "application/selection_commands.h"
#include "ui/adjustment_dialog.h"
#include "ui/canvas_view.h"
#include "ui/color_panel.h"
#include "ui/editor_style.h"
#include "ui/interface_translator.h"
#include "ui/layers_panel.h"
#include "ui/picture_editor.h"
#include "ui/prompts.h"
#include "ui/selection_overlay.h"
#include "ui/tool_icons.h"
#include "ui/tool_options_bar.h"
#include "ui/update_button.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QEvent>
#include <QGuiApplication>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QScreen>
#include <QStatusBar>
#include <QStyleHints>
#include <QTabBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <cmath>
#include <exception>
#include <memory>
#include <new>
#include <string>
#include <utility>

using namespace Qt::StringLiterals;

namespace click::ui {

namespace {

// Cada idioma escrito nele mesmo, como nos seletores de idioma: não se traduz.
QString nameOf(application::InterfaceLanguage language)
{
    switch (language) {
    case application::InterfaceLanguage::English:
        return u"English"_s;
    case application::InterfaceLanguage::Portuguese:
        return u"Português"_s;
    case application::InterfaceLanguage::Spanish:
        return u"Español"_s;
    }
    return {};
}

// No macOS o Qt troca Ctrl por ⌘; trocar de figura usa o Control de verdade, como no 1.x.
constexpr Qt::Modifier physicalControl()
{
#ifdef Q_OS_MACOS
    return Qt::META;
#else
    return Qt::CTRL;
#endif
}

// A figura de quando o app abre sem arquivo: uma folha branca de tela cheia.
constexpr int startWidth = 1920;
constexpr int startHeight = 1080;

// Abrir numa thread de trabalho: o que escapar dela derrubaria o app.
std::expected<application::ReadPicture, application::ReadFailure> readSafely(
    const application::PictureReader &reader, const std::filesystem::path &file)
{
    // o único caso esperado é faltar memória para uma figura grande
    try {
        return reader.readFile(file);
    } catch (const std::bad_alloc &) {
        return std::unexpected(application::ReadFailure::TooLarge);
    } catch (const std::exception &) {
        return std::unexpected(application::ReadFailure::NotAPicture);
    }
}

// Gravar numa thread de trabalho, pelo mesmo motivo.
std::expected<void, application::WriteFailure> writeSafely(const application::PictureWriter &writer,
    const domain::Document &picture, const application::SaveLocation &location)
{
    try {
        return writer.writeFile(picture, location.format, location.path);
    } catch (const std::exception &) {
        return std::unexpected(application::WriteFailure::CouldNotEncode);
    }
}

QString qStringOf(std::string_view text)
{
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

QString labelOf(application::SaveFormat format)
{
    switch (format) {
    case application::SaveFormat::Psd:
        return u"PSD"_s;
    case application::SaveFormat::Png:
        return u"PNG"_s;
    case application::SaveFormat::Jpeg:
        return u"JPEG"_s;
    case application::SaveFormat::Bmp:
        return u"BMP"_s;
    }
    return {};
}

QAction *menuAction(QMenu *menu, const QString &name, const QList<QKeySequence> &keys)
{
    QAction *action = menu->addAction(QString());
    action->setObjectName(name);
    action->setShortcuts(keys);
    return action;
}

// Em telas baixas, reduz primeiro as margens dos botões. Abaixo do mínimo, o Qt
// põe as ferramentas que não cabem no botão de extensão da barra.
class ToolsBar final : public QToolBar {
public:
    explicit ToolsBar(QWidget *parent)
        : QToolBar(parent)
    {
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        const auto tools = actions();
        const auto count = static_cast<int>(tools.size());
        if (count > 0) {
            const QMargins margins = layout()->contentsMargins();
            int needed = margins.top() + margins.bottom() + (count - 1) * layout()->spacing();
            for (QAction *tool : tools) {
                needed += widgetForAction(tool)->sizeHint().height();
            }
            const int reduction = std::max(0, (needed - height() + count - 1) / count);
            for (QAction *tool : tools) {
                QWidget *button = widgetForAction(tool);
                button->setFixedHeight(std::max(26, button->sizeHint().height() - reduction));
            }
        }
        QToolBar::resizeEvent(event);
    }
};

} // namespace

MainWindow::MainWindow(const Services &services, QWidget *parent)
    : QMainWindow(parent)
    , m_languages(services.languages)
    , m_translator(services.translator)
    , m_reader(services.reader)
    , m_writer(services.writer)
    , m_text(services.text)
    , m_clipboard(services.clipboard)
    , m_workers(services.workers)
    , m_prompts(services.prompts)
    , m_tabs(new QTabBar(this))
    , m_canvas(new CanvasView(this))
    , m_status(new QLabel(this))
    , m_dimensions(new QLabel(this))
    , m_sizeIcon(new QLabel(this))
{
    setObjectName(u"mainWindow"_s);
    // Reserva lugar para a moldura e a barra de título nas telas menores.
    resize(QSize(1280, 860).boundedTo(screen()->availableGeometry().size() - QSize(24, 48)));
    // o nome da camada da folha em branco já sai no idioma escolhido
    m_translator.apply(m_languages.current());
    m_pictures = std::make_unique<application::OpenPictures>(
        [] { return blankPicture(startWidth, startHeight); });
    m_tabs->setObjectName(u"pictureTabs"_s);
    m_tabs->setDocumentMode(true);
    m_tabs->setTabsClosable(true);
    m_tabs->setExpanding(false);
    m_tabs->setDrawBase(false);
    m_tabs->setElideMode(Qt::ElideMiddle);
    m_tabs->setFocusPolicy(Qt::NoFocus);
    auto *desk = new QWidget(this);
    auto *column = new QVBoxLayout(desk);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(m_tabs);
    column->addWidget(m_canvas, 1);
    setCentralWidget(desk);
    // NOLINTBEGIN(cppcoreguidelines-prefer-member-initializer): precisam das figuras, feitas acima
    m_editor = new PictureEditor(*m_canvas, services.workers, m_pictures->active(), this);
    m_shown = &m_pictures->active();
    m_layersPanel = new LayersPanel(*m_editor, this);
    m_colorPanel = new ColorPanel(*m_editor, m_prompts, this);
    m_options = new ToolOptionsBar(*m_editor, this);
    // NOLINTEND(cppcoreguidelines-prefer-member-initializer)
    new SelectionOverlay(*m_canvas, *m_editor);
    addDockWidget(Qt::RightDockWidgetArea, m_colorPanel);
    addDockWidget(Qt::RightDockWidgetArea, m_layersPanel);
    addToolBar(Qt::TopToolBarArea, m_options);
    buildMenus();
    buildEditMenus();
    buildLayerMenu();
    buildSelectMenu();
    buildImageMenu();
    buildAdjustmentsMenu();
    buildStatusBar();
    if (services.updates != nullptr) {
        addUpdates(*services.updates);
    }
    applyAppearance();
    // A nova paleta só está disponível depois do sinal de troca do tema.
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this,
        &MainWindow::applyAppearance, Qt::QueuedConnection);
    connect(m_editor, &PictureEditor::historyChanged, this, &MainWindow::refreshHistory);
    connect(m_canvas, &CanvasView::zoomChanged, this, &MainWindow::showStatus);
    connect(m_editor, &PictureEditor::textRequested, this, &MainWindow::addText);
    connect(m_tabs, &QTabBar::currentChanged, this, [this](int index) {
        if (!m_refreshingTabs && index >= 0) {
            m_pictures->activate(static_cast<std::size_t>(index));
            showActive();
        }
    });
    connect(m_tabs, &QTabBar::tabCloseRequested, this,
        [this](int index) { closePicture(static_cast<std::size_t>(index)); });
    retranslate();
    m_canvas->setFocus();
}

MainWindow::~MainWindow()
{
    // A janela pode fechar antes da leitura. O leitor emprestado precisa continuar vivo.
    if (m_opening != nullptr) {
        m_opening->waitForFinished();
    }
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_closing) {
        event->accept();
        return;
    }
    // o arquivo pela metade não pode ficar para trás: fecha depois de gravar
    if (m_launchingUpdater || (m_saving != nullptr && m_saving->isRunning())) {
        event->ignore();
        return;
    }
    // quando ninguém precisou salvar, a resposta vem já e a janela fecha neste mesmo pedido
    auto asking = std::make_shared<bool>(true);
    auto closeNow = std::make_shared<bool>(false);
    confirmDiscardAll(
        [this, asking, closeNow] {
            if (*asking) {
                *closeNow = true;
                return;
            }
            m_closing = true;
            close();
        },
        std::make_shared<Confirmed>());
    *asking = false;
    event->setAccepted(*closeNow);
}

void MainWindow::buildMenus()
{
    m_fileMenu = menuBar()->addMenu(QString());
    m_fileMenu->setObjectName(u"fileMenu"_s);
    m_newAction =
        menuAction(m_fileMenu, u"newAction"_s, QKeySequence::keyBindings(QKeySequence::New));
    connect(m_newAction, &QAction::triggered, this, &MainWindow::newPicture);
    m_openAction =
        menuAction(m_fileMenu, u"openAction"_s, QKeySequence::keyBindings(QKeySequence::Open));
    connect(m_openAction, &QAction::triggered, this, &MainWindow::chooseFiles);
    m_closeAction = menuAction(m_fileMenu, u"closeAction"_s, {QKeySequence(Qt::CTRL | Qt::Key_W)});
    connect(m_closeAction, &QAction::triggered, this,
        [this] { closePicture(m_pictures->activeIndex()); });
    m_saveAction =
        menuAction(m_fileMenu, u"saveAction"_s, QKeySequence::keyBindings(QKeySequence::Save));
    m_saveAsAction =
        menuAction(m_fileMenu, u"saveAsAction"_s, {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S)});
    connect(m_saveAction, &QAction::triggered, this, [this] { save(); });
    connect(m_saveAsAction, &QAction::triggered, this, [this] { saveAs(); });
    m_fileMenu->addSeparator();
    m_languageMenu = m_fileMenu->addMenu(QString());
    m_languageMenu->setObjectName(u"languageMenu"_s);
    m_languageGroup = new QActionGroup(this);

    const auto chosen = m_languages.chosen();
    m_systemLanguageAction = m_languageMenu->addAction(QString());
    m_systemLanguageAction->setObjectName(u"systemLanguageAction"_s);
    m_systemLanguageAction->setCheckable(true);
    m_systemLanguageAction->setChecked(!chosen.has_value());
    m_languageGroup->addAction(m_systemLanguageAction);
    connect(m_systemLanguageAction, &QAction::triggered, this,
        [this] { chooseLanguage(std::nullopt); });
    m_languageMenu->addSeparator();

    for (const application::InterfaceLanguage language : application::interfaceLanguages) {
        QAction *action = m_languageMenu->addAction(nameOf(language));
        const std::string_view code = application::languageCode(language);
        action->setObjectName(u"languageAction_"_s
            + QString::fromUtf8(code.data(), static_cast<qsizetype>(code.size())));
        action->setCheckable(true);
        action->setChecked(chosen == language);
        m_languageGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, language] { chooseLanguage(language); });
    }

    m_fileMenu->addSeparator();
    m_quitAction = m_fileMenu->addAction(QString());
    m_quitAction->setObjectName(u"quitAction"_s);
    m_quitAction->setShortcut(QKeySequence::Quit);
    m_quitAction->setMenuRole(QAction::QuitRole);
    connect(m_quitAction, &QAction::triggered, this, &QWidget::close);
}

void MainWindow::buildEditMenus()
{
    m_editMenu = menuBar()->addMenu(QString());
    m_editMenu->setObjectName(u"editMenu"_s);
    // as teclas do 1.x, que são as do Photoshop
    m_undoAction = menuAction(m_editMenu, u"undoAction"_s,
        {QKeySequence::Undo, QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Z)});
    m_redoAction = menuAction(m_editMenu, u"redoAction"_s,
        {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z), QKeySequence(Qt::CTRL | Qt::Key_Y)});
    connect(m_undoAction, &QAction::triggered, m_editor, &PictureEditor::undo);
    connect(m_redoAction, &QAction::triggered, m_editor, &PictureEditor::redo);

    m_viewMenu = menuBar()->addMenu(QString());
    m_viewMenu->setObjectName(u"viewMenu"_s);
    m_zoomInAction = menuAction(m_viewMenu, u"zoomInAction"_s,
        {QKeySequence(Qt::CTRL | Qt::Key_Equal), QKeySequence(Qt::CTRL | Qt::Key_Plus),
            QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Equal),
            QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Plus)});
    m_zoomOutAction =
        menuAction(m_viewMenu, u"zoomOutAction"_s, {QKeySequence(Qt::CTRL | Qt::Key_Minus)});
    m_fitAction = menuAction(m_viewMenu, u"fitAction"_s, {QKeySequence(Qt::CTRL | Qt::Key_0)});
    m_actualSizeAction = menuAction(m_viewMenu, u"actualSizeAction"_s,
        {QKeySequence(Qt::CTRL | Qt::Key_1), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_0)});
    connect(m_zoomInAction, &QAction::triggered, this, [this] { m_canvas->stepZoom(1); });
    connect(m_zoomOutAction, &QAction::triggered, this, [this] { m_canvas->stepZoom(-1); });
    connect(m_fitAction, &QAction::triggered, m_canvas, &CanvasView::fitPicture);
    connect(m_actualSizeAction, &QAction::triggered, m_canvas, &CanvasView::actualSize);
    m_viewMenu->addSeparator();
    m_nextPictureAction = menuAction(
        m_viewMenu, u"nextPictureAction"_s, {QKeySequence(physicalControl() | Qt::Key_Tab)});
    m_previousPictureAction = menuAction(m_viewMenu, u"previousPictureAction"_s,
        {QKeySequence(physicalControl() | Qt::SHIFT | Qt::Key_Backtab),
            QKeySequence(physicalControl() | Qt::SHIFT | Qt::Key_Tab)});
    connect(m_nextPictureAction, &QAction::triggered, this, [this] {
        m_pictures->next();
        showActive();
    });
    connect(m_previousPictureAction, &QAction::triggered, this, [this] {
        m_pictures->previous();
        showActive();
    });
    m_viewMenu->addSeparator();
    m_viewMenu->addAction(m_colorPanel->toggleViewAction());
    m_viewMenu->addAction(m_layersPanel->toggleViewAction());

    m_toolMenu = menuBar()->addMenu(QString());
    m_toolMenu->setObjectName(u"toolMenu"_s);
    auto *tools = new QActionGroup(this);
    const auto tool = [this, tools](const QString &name, application::Tool kind) {
        QAction *action = menuAction(m_toolMenu, name, {});
        action->setCheckable(true);
        action->setChecked(m_editor->tools().tool() == kind);
        tools->addAction(action);
        connect(action, &QAction::triggered, this, [this, kind] {
            m_editor->changeTools(
                [kind](application::ToolSettings &settings) { settings.setTool(kind); });
        });
        m_toolActions.emplace_back(action, kind);
        return action;
    };
    m_brushAction = tool(u"brushAction"_s, application::Tool::Brush);
    m_pencilAction = tool(u"pencilAction"_s, application::Tool::Pencil);
    m_eraserAction = tool(u"eraserAction"_s, application::Tool::Eraser);
    m_pickerAction = tool(u"pickerAction"_s, application::Tool::Picker);
    m_fillAction = tool(u"fillAction"_s, application::Tool::Fill);
    m_gradientAction = tool(u"gradientAction"_s, application::Tool::Gradient);
    m_lineAction = tool(u"lineAction"_s, application::Tool::Line);
    m_rectangleAction = tool(u"rectangleAction"_s, application::Tool::Rectangle);
    m_ellipseAction = tool(u"ellipseAction"_s, application::Tool::Ellipse);
    m_textAction = tool(u"textAction"_s, application::Tool::Text);
    m_marqueeAction = tool(u"marqueeAction"_s, application::Tool::Marquee);
    m_ellipseMarqueeAction = tool(u"ellipseMarqueeAction"_s, application::Tool::EllipseMarquee);
    m_lassoAction = tool(u"lassoAction"_s, application::Tool::Lasso);
    m_cropAction = tool(u"cropAction"_s, application::Tool::Crop);
    m_moveAction = tool(u"moveAction"_s, application::Tool::Move);
    m_handAction = tool(u"handAction"_s, application::Tool::Hand);
    m_zoomToolAction = tool(u"zoomToolAction"_s, application::Tool::Zoom);
    buildToolBar();
    // a letra escolhe a ferramenta, e as que dividem a letra se revezam, com ou sem Shift
    for (const char letter : {'V', 'M', 'L', 'C', 'I', 'B', 'E', 'G', 'U', 'T', 'H', 'Z'}) {
        auto *key = new QAction(this);
        key->setObjectName(u"toolKey_"_s + QChar::fromLatin1(letter));
        const auto code = static_cast<Qt::Key>(Qt::Key_A + (letter - 'A'));
        key->setShortcuts({QKeySequence(code), QKeySequence(Qt::SHIFT | code)});
        connect(key, &QAction::triggered, this, [this, letter] {
            const auto next = application::toolForKey(letter, m_editor->tools().tool());
            if (next.has_value()) {
                m_editor->changeTools(
                    [next](application::ToolSettings &settings) { settings.setTool(*next); });
            }
        });
        addAction(key);
    }
    m_toolMenu->addSeparator();
    const auto change = [this](QAction *action,
                            const std::function<void(application::ToolSettings &)> &apply) {
        connect(action, &QAction::triggered, this, [this, apply] { m_editor->changeTools(apply); });
    };
    m_smallerAction =
        menuAction(m_toolMenu, u"smallerAction"_s, {QKeySequence(Qt::Key_BracketLeft)});
    m_largerAction =
        menuAction(m_toolMenu, u"largerAction"_s, {QKeySequence(Qt::Key_BracketRight)});
    m_softerAction = menuAction(m_toolMenu, u"softerAction"_s,
        {QKeySequence(Qt::Key_BraceLeft), QKeySequence(Qt::SHIFT | Qt::Key_BracketLeft)});
    m_harderAction = menuAction(m_toolMenu, u"harderAction"_s,
        {QKeySequence(Qt::Key_BraceRight), QKeySequence(Qt::SHIFT | Qt::Key_BracketRight)});
    change(m_smallerAction, [](application::ToolSettings &settings) { settings.stepSize(-1); });
    change(m_largerAction, [](application::ToolSettings &settings) { settings.stepSize(1); });
    change(m_softerAction, [](application::ToolSettings &settings) { settings.stepHardness(-1); });
    change(m_harderAction, [](application::ToolSettings &settings) { settings.stepHardness(1); });
    m_toolMenu->addSeparator();
    m_swapColorsAction = menuAction(m_toolMenu, u"swapColorsAction"_s, {QKeySequence(Qt::Key_X)});
    m_resetColorsAction = menuAction(m_toolMenu, u"resetColorsAction"_s, {QKeySequence(Qt::Key_D)});
    change(m_swapColorsAction, [](application::ToolSettings &settings) { settings.swapColors(); });
    change(
        m_resetColorsAction, [](application::ToolSettings &settings) { settings.resetColors(); });
    // os números do 1.x: 1 é 10 %, 9 é 90 % e 0 é 100 %
    for (int digit = 0; digit <= 9; ++digit) {
        auto *opacity = new QAction(this);
        opacity->setObjectName(u"opacityAction%1"_s.arg(digit));
        opacity->setShortcut(QKeySequence(Qt::Key_0 + digit));
        const double value = digit == 0 ? 1 : digit / 10.0;
        connect(opacity, &QAction::triggered, this, [this, value] {
            if (m_editor->tools().usesOpacity()) {
                m_editor->changeTools(
                    [value](application::ToolSettings &settings) { settings.setOpacity(value); });
            } else {
                m_editor->setActiveLayerOpacity(value);
            }
        });
        addAction(opacity);
    }
    connect(m_editor, &PictureEditor::toolsChanged, this, [this] {
        const application::Tool chosen = m_editor->tools().tool();
        for (const auto &[action, kind] : m_toolActions) {
            action->setChecked(chosen == kind);
            if (chosen == kind) {
                m_options->showTool(*action);
            }
        }
        showTool(chosen);
    });
    auto *space = new QWidget(m_options);
    space->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_options->addWidget(space);
    m_options->addAction(m_undoAction);
    m_options->addAction(m_redoAction);
}

void MainWindow::buildStatusBar()
{
    QStatusBar *bar = statusBar();
    bar->setSizeGripEnabled(false);
    bar->setContentsMargins(10, 0, 10, 0);
    m_dimensions->setObjectName(u"pictureDimensions"_s);
    bar->addWidget(m_sizeIcon);
    bar->addWidget(m_dimensions);
    const auto button = [bar](QAction *action) {
        auto *control = new QToolButton(bar);
        control->setDefaultAction(action);
        control->setIconSize({17, 17});
        bar->addPermanentWidget(control);
    };
    button(m_zoomOutAction);
    m_status->setObjectName(u"zoomPercent"_s);
    m_status->setMinimumWidth(m_status->fontMetrics().horizontalAdvance(u"3200%"_s));
    m_status->setAlignment(Qt::AlignCenter);
    bar->addPermanentWidget(m_status);
    button(m_zoomInAction);
    button(m_fitAction);
}

void MainWindow::addUpdates(application::Updates &updates)
{
    auto *button = new UpdateButton(updates, statusBar());
    statusBar()->addWidget(button);
    connect(button, &UpdateButton::updateRequested, this, [this, button] {
        if (m_savingPicture != nullptr) {
            return;
        }
        const auto confirmed = std::make_shared<Confirmed>();
        confirmDiscardAll(
            [this, button, confirmed] {
                m_launchingUpdater = true;
                setEnabled(false);
                connect(
                    button, &UpdateButton::launched, this,
                    [this, confirmed](bool started) {
                        m_launchingUpdater = false;
                        setEnabled(true);
                        if (!started) {
                            m_prompts.warn(this, tr("Voges Updater"),
                                tr("Could not open Voges Updater. You can download the update "
                                   "instead."));
                            return;
                        }
                        // Uma operação em segundo plano pode ter alterado a figura enquanto o
                        // helper abria.
                        confirmDiscardAll(
                            [this] {
                                m_closing = true;
                                close();
                            },
                            confirmed);
                    },
                    Qt::SingleShotConnection);
                button->launch(m_languages.current());
            },
            confirmed);
    });
}

void MainWindow::applyAppearance()
{
    const EditorColors colors = editorColors();
    setStyleSheet(editorStyleSheet(colors));
    for (const auto &[action, kind] : m_toolActions) {
        action->setIcon(toolIcon(kind, colors.text));
        if (action->isChecked()) {
            m_options->showTool(*action);
        }
    }
    m_undoAction->setIcon(editorIcon(Symbol::Undo));
    m_redoAction->setIcon(editorIcon(Symbol::Redo));
    m_zoomOutAction->setIcon(editorIcon(Symbol::Minus));
    m_zoomInAction->setIcon(editorIcon(Symbol::Plus));
    m_fitAction->setIcon(editorIcon(Symbol::Fit));
    m_sizeIcon->setPixmap(editorIcon(Symbol::Size).pixmap(17));
    m_newLayerAction->setIcon(editorIcon(Symbol::Plus));
    m_duplicateLayerAction->setIcon(editorIcon(Symbol::Duplicate));
    m_raiseLayerAction->setIcon(editorIcon(Symbol::Up));
    m_lowerLayerAction->setIcon(editorIcon(Symbol::Down));
    m_mergeDownAction->setIcon(editorIcon(Symbol::Merge));
    m_deleteLayerAction->setIcon(editorIcon(Symbol::Delete));
}

void MainWindow::buildToolBar()
{
    m_toolBar = new ToolsBar(this);
    m_toolBar->setObjectName(u"toolBar"_s);
    m_toolBar->setOrientation(Qt::Vertical);
    m_toolBar->setMovable(false);
    m_toolBar->setIconSize({20, 20});
    for (const application::Tool tool : application::toolOrder) {
        for (const auto &[action, kind] : m_toolActions) {
            if (kind == tool) {
                m_toolBar->addAction(action);
                if (kind == application::Tool::Picker || kind == application::Tool::Text
                    || kind == application::Tool::Hand) {
                    m_toolBar->widgetForAction(action)->setProperty("startGroup", true);
                }
            }
        }
    }
    addToolBar(Qt::LeftToolBarArea, m_toolBar);
    showTool(m_editor->tools().tool());
}

void MainWindow::showTool(application::Tool tool)
{
    using application::Tool;
    using Navigation = CanvasView::Navigation;
    Navigation navigation = Navigation::None;
    if (tool == Tool::Hand) {
        navigation = Navigation::Hand;
    } else if (tool == Tool::Zoom) {
        navigation = Navigation::Zoom;
    }
    m_canvas->setNavigation(navigation);
    switch (tool) {
    case Tool::Hand:
        m_canvas->setRestingCursor(Qt::OpenHandCursor);
        break;
    case Tool::Zoom:
        // a lupa da própria barra, com a ponta no meio do vidro
        m_canvas->setRestingCursor(QCursor(toolIcon(Tool::Zoom, Qt::black).pixmap(24), 9, 9));
        break;
    case Tool::Text:
        m_canvas->setRestingCursor(Qt::IBeamCursor);
        break;
    case Tool::Move:
        m_canvas->setRestingCursor(Qt::SizeAllCursor);
        break;
    case Tool::Fill:
    case Tool::Picker:
        m_canvas->setRestingCursor(Qt::PointingHandCursor);
        break;
    default:
        m_canvas->setRestingCursor(Qt::CrossCursor);
        break;
    }
}

void MainWindow::buildSelectMenu()
{
    m_selectMenu = menuBar()->addMenu(QString());
    m_selectMenu->setObjectName(u"selectMenu"_s);
    m_selectAllAction = menuAction(
        m_selectMenu, u"selectAllAction"_s, QKeySequence::keyBindings(QKeySequence::SelectAll));
    m_deselectAction =
        menuAction(m_selectMenu, u"deselectAction"_s, {QKeySequence(Qt::CTRL | Qt::Key_D)});
    m_invertSelectionAction = menuAction(
        m_selectMenu, u"invertSelectionAction"_s, {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I)});
    connect(m_selectAllAction, &QAction::triggered, m_editor, &PictureEditor::selectAll);
    connect(m_deselectAction, &QAction::triggered, m_editor, &PictureEditor::deselect);
    connect(
        m_invertSelectionAction, &QAction::triggered, m_editor, &PictureEditor::invertSelection);
    m_editMenu->addSeparator();
    m_cutAction =
        menuAction(m_editMenu, u"cutAction"_s, QKeySequence::keyBindings(QKeySequence::Cut));
    m_copyAction =
        menuAction(m_editMenu, u"copyAction"_s, QKeySequence::keyBindings(QKeySequence::Copy));
    m_pasteAction =
        menuAction(m_editMenu, u"pasteAction"_s, QKeySequence::keyBindings(QKeySequence::Paste));
    connect(m_cutAction, &QAction::triggered, this, &MainWindow::cut);
    connect(m_copyAction, &QAction::triggered, this, &MainWindow::copy);
    connect(m_pasteAction, &QAction::triggered, this, &MainWindow::paste);
    // o Delete do Mac é a tecla de apagar para trás
    m_editMenu->addSeparator();
    m_deleteSelectionAction = menuAction(m_editMenu, u"deleteSelectionAction"_s,
        {QKeySequence(Qt::Key_Delete), QKeySequence(Qt::Key_Backspace)});
    m_fillForegroundAction = menuAction(m_editMenu, u"fillForegroundAction"_s,
        {QKeySequence(Qt::ALT | Qt::Key_Delete), QKeySequence(Qt::ALT | Qt::Key_Backspace),
            QKeySequence(Qt::SHIFT | Qt::Key_F5)});
    m_transformAction =
        menuAction(m_editMenu, u"transformAction"_s, {QKeySequence(Qt::CTRL | Qt::Key_T)});
    connect(m_transformAction, &QAction::triggered, m_editor, &PictureEditor::beginTransform);
    m_fillBackgroundAction = menuAction(m_editMenu, u"fillBackgroundAction"_s,
        {QKeySequence(Qt::CTRL | Qt::Key_Delete), QKeySequence(Qt::CTRL | Qt::Key_Backspace)});
    connect(
        m_deleteSelectionAction, &QAction::triggered, m_editor, &PictureEditor::deleteSelection);
    connect(m_fillForegroundAction, &QAction::triggered, this,
        [this] { m_editor->fillSelection(false); });
    connect(m_fillBackgroundAction, &QAction::triggered, this,
        [this] { m_editor->fillSelection(true); });
    connect(m_editor, &PictureEditor::selectionChanged, this, [this] {
        const bool selected = m_editor->selection() != nullptr;
        m_deselectAction->setEnabled(selected);
        m_deleteSelectionAction->setEnabled(selected);
        m_cutAction->setEnabled(selected);
        m_cropToSelectionAction->setEnabled(selected);
    });
    m_deselectAction->setEnabled(false);
    m_deleteSelectionAction->setEnabled(false);
    m_cutAction->setEnabled(false);
}

void MainWindow::buildAdjustmentsMenu()
{
    using Kind = AdjustmentDialog::Kind;
    m_adjustmentsMenu = menuBar()->addMenu(QString());
    m_adjustmentsMenu->setObjectName(u"adjustmentsMenu"_s);
    const auto add = [this](const QString &name, Kind kind, const QList<QKeySequence> &keys) {
        QAction *action = menuAction(m_adjustmentsMenu, name, keys);
        connect(action, &QAction::triggered, this, [this, kind] {
            auto *dialog = new AdjustmentDialog(kind, *m_canvas, *m_editor, m_workers, this);
            dialog->start();
        });
        return action;
    };
    m_brightnessContrastAction = add(u"brightnessContrastAction"_s, Kind::BrightnessContrast, {});
    m_hueSaturationAction =
        add(u"hueSaturationAction"_s, Kind::HueSaturation, {QKeySequence(Qt::CTRL | Qt::Key_U)});
    m_adjustmentsMenu->addSeparator();
    m_invertColorsAction =
        add(u"invertColorsAction"_s, Kind::Invert, {QKeySequence(Qt::CTRL | Qt::Key_I)});
    m_grayscaleAction = add(
        u"grayscaleAction"_s, Kind::Grayscale, {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_U)});
}

void MainWindow::buildImageMenu()
{
    m_imageMenu = menuBar()->addMenu(QString());
    m_imageMenu->setObjectName(u"imageMenu"_s);
    m_resizeAction =
        menuAction(m_imageMenu, u"resizeAction"_s, {QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_I)});
    connect(m_resizeAction, &QAction::triggered, this, [this] {
        const domain::Document &picture = m_editor->picture();
        const auto request = m_prompts.askResize(this, QSize(picture.width(), picture.height()));
        if (!request.has_value()) {
            return;
        }
        m_editor->apply([this, &request](application::PictureHistory &history) {
            return application::resizePicture(history, m_workers, request->size.width(),
                request->size.height(), request->stretch);
        });
    });
    m_imageMenu->addSeparator();
    const auto turn = [this](const QString &name, domain::Turn kind) {
        QAction *action = menuAction(m_imageMenu, name, {});
        connect(action, &QAction::triggered, this, [this, kind] {
            m_editor->apply([this, kind](application::PictureHistory &history) {
                return application::turnPicture(history, m_workers, kind);
            });
        });
        return action;
    };
    m_rotateLeftAction = turn(u"rotateLeftAction"_s, domain::Turn::Left);
    m_rotateRightAction = turn(u"rotateRightAction"_s, domain::Turn::Right);
    m_flipHorizontalAction = turn(u"flipHorizontalAction"_s, domain::Turn::FlipHorizontal);
    m_flipVerticalAction = turn(u"flipVerticalAction"_s, domain::Turn::FlipVertical);
    m_imageMenu->addSeparator();
    m_cropToSelectionAction = menuAction(m_imageMenu, u"cropToSelectionAction"_s, {});
    m_cropToSelectionAction->setEnabled(false);
    connect(m_cropToSelectionAction, &QAction::triggered, this, [this] {
        const domain::Selection *inside = m_editor->selection();
        if (inside == nullptr) {
            return;
        }
        const domain::PixelRect area = inside->bounds();
        m_editor->apply([area](application::PictureHistory &history) {
            return application::cropTo(history, area);
        });
    });
}

void MainWindow::copy()
{
    application::Piece piece =
        application::selectedPiece(m_editor->history(), m_editor->selection());
    m_copied = {.mark = m_copied.mark + 1, .left = piece.left, .top = piece.top};
    m_clipboard.write(piece.pixels, m_copied.mark);
}

void MainWindow::cut()
{
    if (m_editor->selection() == nullptr) {
        return;
    }
    copy();
    m_editor->deleteSelection();
}

void MainWindow::paste()
{
    auto pasted = m_clipboard.read();
    if (!pasted.has_value()) {
        statusBar()->showMessage(pasted.error() == application::PasteFailure::TooLarge
                ? tr("This picture is too large to open.")
                : tr("There is no picture to paste."));
        return;
    }
    application::Piece piece {.pixels = std::move(pasted->pixels)};
    if (pasted->mark == m_copied.mark && m_copied.mark != 0) {
        piece.left = m_copied.left;
        piece.top = m_copied.top;
    } else {
        // o que veio de fora cai no canto da parte da figura que aparece
        const domain::Point corner = m_canvas->viewport().toPicture({.x = 0, .y = 0});
        piece.left = std::max(0, static_cast<int>(std::floor(corner.x)));
        piece.top = std::max(0, static_cast<int>(std::floor(corner.y)));
    }
    const QString name = tr("Layer %1").arg(++m_pictures->active().layersAdded);
    m_editor->apply([&piece, &name](application::PictureHistory &history) {
        return application::pasteAsLayer(history, piece, name.toStdString());
    });
}

void MainWindow::buildLayerMenu()
{
    m_layerMenu = menuBar()->addMenu(QString());
    m_layerMenu->setObjectName(u"layerMenu"_s);
    // as teclas do 1.x, que são as do Photoshop
    m_newLayerAction = menuAction(
        m_layerMenu, u"newLayerAction"_s, {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N)});
    connect(m_newLayerAction, &QAction::triggered, this, &MainWindow::addLayer);
    m_duplicateLayerAction =
        menuAction(m_layerMenu, u"duplicateLayerAction"_s, {QKeySequence(Qt::CTRL | Qt::Key_J)});
    connect(m_duplicateLayerAction, &QAction::triggered, this, [this] {
        const domain::Selection *inside = m_editor->selection();
        const QString name =
            inside == nullptr ? QString() : tr("Layer %1").arg(++m_pictures->active().layersAdded);
        m_editor->apply([inside, &name](application::PictureHistory &history) {
            return application::layerFromSelection(history, inside, name.toStdString());
        });
    });
    m_deleteLayerAction = menuAction(m_layerMenu, u"deleteLayerAction"_s, {});
    layerCommand(m_deleteLayerAction, application::deleteLayer);
    m_renameLayerAction = menuAction(m_layerMenu, u"renameLayerAction"_s, {});
    connect(m_renameLayerAction, &QAction::triggered, this, &MainWindow::renameLayer);
    m_layerMenu->addSeparator();
    m_mergeDownAction =
        menuAction(m_layerMenu, u"mergeDownAction"_s, {QKeySequence(Qt::CTRL | Qt::Key_E)});
    layerCommand(m_mergeDownAction, application::mergeDown);
    m_flattenAction = menuAction(m_layerMenu, u"flattenAction"_s, {});
    layerCommand(m_flattenAction, application::flatten);
    m_layerMenu->addSeparator();
    m_raiseLayerAction = menuAction(
        m_layerMenu, u"raiseLayerAction"_s, {QKeySequence(Qt::CTRL | Qt::Key_BracketRight)});
    layerCommand(m_raiseLayerAction,
        [](application::PictureHistory &history) { return moveActiveLayer(history, 1); });
    m_lowerLayerAction = menuAction(
        m_layerMenu, u"lowerLayerAction"_s, {QKeySequence(Qt::CTRL | Qt::Key_BracketLeft)});
    layerCommand(m_lowerLayerAction,
        [](application::PictureHistory &history) { return moveActiveLayer(history, -1); });
    // com Shift, o teclado pode dar a chave em vez do colchete
    m_raiseToTopAction = menuAction(m_layerMenu, u"raiseToTopAction"_s,
        {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_BracketRight),
            QKeySequence(Qt::CTRL | Qt::Key_BraceRight)});
    layerCommand(m_raiseToTopAction, application::moveActiveLayerToTop);
    m_lowerToBottomAction = menuAction(m_layerMenu, u"lowerToBottomAction"_s,
        {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_BracketLeft),
            QKeySequence(Qt::CTRL | Qt::Key_BraceLeft)});
    layerCommand(m_lowerToBottomAction, application::moveActiveLayerToBottom);
    m_layerMenu->addSeparator();
    m_layerAboveAction = menuAction(
        m_layerMenu, u"layerAboveAction"_s, {QKeySequence(Qt::ALT | Qt::Key_BracketRight)});
    layerCommand(m_layerAboveAction,
        [](application::PictureHistory &history) { return activateLayerBy(history, 1); });
    m_layerBelowAction = menuAction(
        m_layerMenu, u"layerBelowAction"_s, {QKeySequence(Qt::ALT | Qt::Key_BracketLeft)});
    layerCommand(m_layerBelowAction,
        [](application::PictureHistory &history) { return activateLayerBy(history, -1); });
    m_toggleLayerAction =
        menuAction(m_layerMenu, u"toggleLayerAction"_s, {QKeySequence(Qt::CTRL | Qt::Key_Comma)});
    layerCommand(m_toggleLayerAction, application::toggleActiveLayerVisible);

    QToolBar &buttons = m_layersPanel->buttons();
    buttons.addAction(m_newLayerAction);
    buttons.addAction(m_duplicateLayerAction);
    buttons.addAction(m_raiseLayerAction);
    buttons.addAction(m_lowerLayerAction);
    buttons.addAction(m_mergeDownAction);
    buttons.addAction(m_deleteLayerAction);
}

void MainWindow::layerCommand(
    QAction *action, const std::function<bool(application::PictureHistory &)> &command)
{
    connect(action, &QAction::triggered, this, [this, command] { m_editor->apply(command); });
}

void MainWindow::addLayer()
{
    const QString name = tr("Layer %1").arg(++m_pictures->active().layersAdded);
    m_editor->apply([&name](application::PictureHistory &history) {
        return application::addLayer(history, name.toStdString());
    });
}

void MainWindow::addText(QPointF at)
{
    const auto request = m_prompts.askText(this);
    if (!request.has_value()) {
        return;
    }
    const std::string text = request->text.toStdString();
    const application::TextStyle style {.size = static_cast<double>(request->size),
        .bold = request->bold,
        .color = m_editor->tools().foreground()};
    const domain::Point point {.x = at.x(), .y = at.y()};
    m_editor->apply([this, &text, &style, point](application::PictureHistory &history) {
        return application::addTextLayer(history, m_text, text, point, style);
    });
}

void MainWindow::renameLayer()
{
    const domain::Layer &layer = m_editor->history().activeLayer();
    const int id = layer.id;
    const auto name = m_prompts.askLayerName(this, QString::fromStdString(layer.name));
    if (!name.has_value()) {
        return;
    }
    m_editor->apply([id, &name](application::PictureHistory &history) {
        return application::renameLayer(history, id, name->toStdString());
    });
}

void MainWindow::retranslate()
{
    m_fileMenu->setTitle(tr("&File"));
    m_newAction->setText(tr("&New…"));
    m_openAction->setText(tr("&Open…"));
    m_closeAction->setText(tr("&Close"));
    m_nextPictureAction->setText(tr("Ne&xt picture"));
    m_previousPictureAction->setText(tr("Pre&vious picture"));
    m_saveAction->setText(tr("&Save"));
    m_saveAsAction->setText(tr("Save &as…"));
    m_languageMenu->setTitle(tr("&Language"));
    m_systemLanguageAction->setText(tr("&System language"));
    m_quitAction->setText(tr("&Quit"));
    m_editMenu->setTitle(tr("&Edit"));
    m_undoAction->setText(tr("&Undo"));
    m_redoAction->setText(tr("&Redo"));
    m_viewMenu->setTitle(tr("&View"));
    m_zoomInAction->setText(tr("Zoom &in"));
    m_zoomOutAction->setText(tr("Zoom &out"));
    m_fitAction->setText(tr("&Fit on screen"));
    m_actualSizeAction->setText(tr("&Actual size"));
    m_toolMenu->setTitle(tr("&Tools"));
    m_brushAction->setText(tr("&Brush"));
    m_pencilAction->setText(tr("&Pencil"));
    m_eraserAction->setText(tr("&Eraser"));
    m_smallerAction->setText(tr("&Smaller brush"));
    m_largerAction->setText(tr("&Larger brush"));
    m_softerAction->setText(tr("S&ofter brush"));
    m_harderAction->setText(tr("&Harder brush"));
    m_pickerAction->setText(tr("&Color picker"));
    m_fillAction->setText(tr("Paint b&ucket"));
    m_gradientAction->setText(tr("&Gradient"));
    m_lineAction->setText(tr("L&ine"));
    m_rectangleAction->setText(tr("&Rectangle"));
    m_ellipseAction->setText(tr("Elli&pse"));
    m_textAction->setText(tr("Te&xt"));
    m_marqueeAction->setText(tr("Rectangular selection"));
    m_ellipseMarqueeAction->setText(tr("Elliptical selection"));
    m_lassoAction->setText(tr("Lasso"));
    m_cropAction->setText(tr("Crop"));
    m_moveAction->setText(tr("Move"));
    m_handAction->setText(tr("Hand"));
    m_zoomToolAction->setText(tr("Zoom"));
    m_toolBar->setWindowTitle(tr("Tools"));
    for (const auto &[action, kind] : m_toolActions) {
        // a dica da barra mostra a letra que escolhe a ferramenta, como no 1.x
        action->setToolTip(tr("%1 (%2)").arg(
            QString(action->text()).remove(u'&'), QChar::fromLatin1(application::keyOf(kind))));
        if (action->isChecked()) {
            m_options->showTool(*action);
        }
    }
    m_selectMenu->setTitle(tr("&Select"));
    m_selectAllAction->setText(tr("&All"));
    m_deselectAction->setText(tr("&Deselect"));
    m_invertSelectionAction->setText(tr("&Invert"));
    m_deleteSelectionAction->setText(tr("&Erase selection"));
    m_fillForegroundAction->setText(tr("Fill with the &foreground color"));
    m_fillBackgroundAction->setText(tr("Fill with the &background color"));
    m_cutAction->setText(tr("Cu&t"));
    m_transformAction->setText(tr("Free trans&form"));
    m_copyAction->setText(tr("&Copy"));
    m_pasteAction->setText(tr("&Paste"));
    m_adjustmentsMenu->setTitle(tr("&Adjustments"));
    m_brightnessContrastAction->setText(tr("&Brightness and contrast…"));
    m_hueSaturationAction->setText(tr("&Hue and saturation…"));
    m_invertColorsAction->setText(tr("&Invert colors"));
    m_grayscaleAction->setText(tr("&Grayscale"));
    m_imageMenu->setTitle(tr("&Image"));
    m_cropToSelectionAction->setText(tr("&Crop to selection"));
    m_resizeAction->setText(tr("&Resize…"));
    m_rotateLeftAction->setText(tr("Rotate &left"));
    m_rotateRightAction->setText(tr("Rotate r&ight"));
    m_flipHorizontalAction->setText(tr("Flip &horizontally"));
    m_flipVerticalAction->setText(tr("Flip &vertically"));
    m_swapColorsAction->setText(tr("S&wap colors"));
    m_resetColorsAction->setText(tr("&Default colors"));
    m_layerMenu->setTitle(tr("&Layer"));
    m_newLayerAction->setText(tr("&New layer"));
    m_duplicateLayerAction->setText(tr("&Duplicate layer"));
    m_deleteLayerAction->setText(tr("De&lete layer"));
    m_renameLayerAction->setText(tr("&Rename layer…"));
    m_mergeDownAction->setText(tr("&Merge down"));
    m_flattenAction->setText(tr("&Flatten image"));
    m_raiseLayerAction->setText(tr("Bring &forward"));
    m_lowerLayerAction->setText(tr("Send &backward"));
    m_raiseToTopAction->setText(tr("Bring to fron&t"));
    m_lowerToBottomAction->setText(tr("Send to b&ack"));
    m_layerAboveAction->setText(tr("Select layer a&bove"));
    m_layerBelowAction->setText(tr("Select layer be&low"));
    m_toggleLayerAction->setText(tr("&Show or hide layer"));
    showStatus();
    refreshHistory();
}

QString MainWindow::pictureName(const application::OpenPicture &picture)
{
    return picture.source.name.empty() ? tr("Untitled") : qStringOf(picture.source.name);
}

domain::Document MainWindow::blankPicture(int width, int height)
{
    return {width, height,
        {{.id = 1,
            .name = tr("Background").toStdString(),
            .pixels = domain::TiledImage::filled(
                width, height, {.r = 255, .g = 255, .b = 255, .a = 255})}}};
}

void MainWindow::showStatus()
{
    m_status->setText(tr("%1%").arg(std::lround(m_canvas->zoom() * 100)));
    m_zoomInAction->setEnabled(Viewport::nextZoom(m_canvas->zoom(), 1).has_value());
    m_zoomOutAction->setEnabled(Viewport::nextZoom(m_canvas->zoom(), -1).has_value());
}

void MainWindow::refreshHistory()
{
    m_undoAction->setEnabled(m_editor->canUndo());
    m_redoAction->setEnabled(m_editor->canRedo());
    const application::PictureHistory &history = m_editor->history();
    m_dimensions->setText(
        tr("%1 × %2 px").arg(history.picture().width()).arg(history.picture().height()));
    const std::size_t count = history.picture().layers().size();
    const std::size_t active = history.activeLayerIndex();
    m_adjustmentsMenu->setEnabled(history.activeLayer().visible);
    m_deleteLayerAction->setEnabled(count > 1);
    m_mergeDownAction->setEnabled(active > 0);
    m_flattenAction->setEnabled(history.picture().isLayered());
    m_raiseLayerAction->setEnabled(active + 1 < count);
    m_raiseToTopAction->setEnabled(active + 1 < count);
    m_layerAboveAction->setEnabled(active + 1 < count);
    m_lowerLayerAction->setEnabled(active > 0);
    m_lowerToBottomAction->setEnabled(active > 0);
    m_layerBelowAction->setEnabled(active > 0);
    // o [*] vira a marca de não salvo do sistema, como o ponto no botão de fechar do macOS
    setWindowTitle(pictureName(m_pictures->active()) + u"[*] — Voges Click"_s);
    setWindowModified(m_editor->isDirty());
    refreshTabs();
}

void MainWindow::refreshTabs()
{
    m_refreshingTabs = true;
    const auto count = static_cast<int>(m_pictures->count());
    while (m_tabs->count() > count) {
        m_tabs->removeTab(m_tabs->count() - 1);
    }
    while (m_tabs->count() < count) {
        m_tabs->addTab(QString());
    }
    for (int index = 0; index < count; ++index) {
        const application::OpenPicture &picture = m_pictures->at(static_cast<std::size_t>(index));
        const QString name = pictureName(picture);
        m_tabs->setTabText(index, picture.history.isDirty() ? name + u" •"_s : name);
        m_tabs->setTabToolTip(index,
            picture.origin.has_value() ? QString::fromStdU16String(picture.origin->u16string())
                                       : name);
    }
    m_tabs->setCurrentIndex(static_cast<int>(m_pictures->activeIndex()));
    m_refreshingTabs = false;
}

void MainWindow::showActive()
{
    application::OpenPicture &active = m_pictures->active();
    if (m_shown != &active) {
        if (m_shown != nullptr) {
            m_views.insert_or_assign(m_shown, m_canvas->viewport());
        }
        m_shown = &active;
        m_editor->show(active);
        if (const auto view = m_views.find(&active); view != m_views.end()) {
            m_canvas->restoreViewport(view->second);
            m_views.erase(view);
        }
    }
    refreshHistory();
}

void MainWindow::forget(const application::OpenPicture *picture)
{
    if (picture == nullptr) {
        return;
    }
    if (m_shown == picture) {
        m_shown = nullptr;
    }
    if (m_savingPicture == picture) {
        m_savingPicture = nullptr;
    }
    m_views.erase(picture);
}

void MainWindow::newPicture()
{
    const domain::Document &current = m_editor->picture();
    const auto size = m_prompts.askPictureSize(this, QSize(current.width(), current.height()));
    if (!size.has_value()) {
        return;
    }
    m_pictures->add(blankPicture(size->width(), size->height()));
    showActive();
}

void MainWindow::openPicture(domain::Document picture)
{
    const std::unique_ptr<application::OpenPicture> replaced =
        m_pictures->open(std::move(picture), {}, std::nullopt);
    forget(replaced.get());
    // a figura que saiu só vai embora depois que o editor parar de mostrá-la
    showActive();
}

void MainWindow::closePicture(std::size_t index)
{
    if (index >= m_pictures->count()) {
        return;
    }
    application::OpenPicture &picture = m_pictures->at(index);
    // a figura sendo gravada fecha depois
    if (&picture == m_savingPicture) {
        return;
    }
    m_pictures->activate(index);
    showActive();
    confirmDiscard([this, &picture] {
        const auto at = m_pictures->indexOf(picture);
        if (!at.has_value()) {
            return;
        }
        const std::unique_ptr<application::OpenPicture> closed = m_pictures->close(*at);
        forget(closed.get());
        showActive();
    });
}

void MainWindow::chooseFiles()
{
    QStringList patterns;
    for (const std::string_view extension : application::openableExtensions) {
        patterns << u"*."_s
                + QString::fromUtf8(extension.data(), static_cast<qsizetype>(extension.size()));
    }
    openFiles(m_prompts.chooseOpenFiles(
        this, tr("Open picture"), tr("Pictures (%1)").arg(patterns.join(u' '))));
}

void MainWindow::openFiles(const QStringList &paths)
{
    const bool idle = m_openQueue.isEmpty();
    for (const QString &path : paths) {
        if (!path.isEmpty()) {
            m_openQueue.append(path);
        }
    }
    if (idle && !m_openQueue.isEmpty()) {
        advanceOpenQueue();
    }
}

void MainWindow::advanceOpenQueue()
{
    // Não trocar a figura por trás de uma pergunta sobre ela.
    if (QApplication::activeModalWidget() != nullptr) {
        QTimer::singleShot(100, this, &MainWindow::advanceOpenQueue);
        return;
    }
    // Só tirar da fila depois de avisar a janela: outro pedido pode chegar durante o aviso.
    if (m_opening != nullptr) {
        const QString path = m_openQueue.constFirst();
        showOpened(path, m_opening->result());
        m_opening->deleteLater();
        m_opening = nullptr;
        m_openQueue.removeFirst();
    }
    while (!m_openQueue.isEmpty()) {
        const std::filesystem::path file(m_openQueue.constFirst().toStdU16String());
        if (m_pictures->showFile(file)) {
            showActive();
            Q_EMIT fileOpened(true);
            m_openQueue.removeFirst();
            continue;
        }
        m_opening = new QFutureWatcher<Opened>(this);
        connect(m_opening, &QFutureWatcher<Opened>::finished, this, &MainWindow::advanceOpenQueue);
        setCursor(Qt::BusyCursor);
        const application::PictureReader &reader = m_reader;
        m_opening->setFuture(QtConcurrent::run(
            // readSafely já trata as exceções; o que o clang-tidy vê é a cópia do resultado
            // NOLINTNEXTLINE(bugprone-exception-escape)
            [&reader, file] { return readSafely(reader, file); }));
        return;
    }
}

void MainWindow::showOpened(const QString &path, const Opened &opened)
{
    unsetCursor();
    if (!opened.has_value()) {
        QString why;
        switch (opened.error()) {
        case application::ReadFailure::NotAPicture:
            why = tr("This file is not a picture, or it is damaged.");
            break;
        case application::ReadFailure::Unsupported:
            why = tr("Voges Click does not open this kind of picture.");
            break;
        case application::ReadFailure::TooLarge:
            why = tr("This picture is too large to open.");
            break;
        case application::ReadFailure::CouldNotRead:
            why = tr("The file could not be read.");
            break;
        }
        m_prompts.warn(this, tr("Open picture"), why);
        Q_EMIT fileOpened(false);
        return;
    }
    const std::filesystem::path file(path.toStdU16String());
    // pode ter sido aberto de novo enquanto este era lido
    if (m_pictures->showFile(file)) {
        showActive();
        Q_EMIT fileOpened(true);
        return;
    }
    const std::unique_ptr<application::OpenPicture> replaced =
        m_pictures->open(opened->document, application::openedFrom(file, opened->loss), file);
    forget(replaced.get());
    showActive();
    switch (opened->loss) {
    case application::ReadLoss::None:
        break;
    case application::ReadLoss::Simplified:
        statusBar()->showMessage(tr("Some things in this PSD (groups, masks, effects or editable "
                                    "text) were simplified. Save keeps the original untouched and "
                                    "asks for a new file."));
        break;
    case application::ReadLoss::Flattened:
        statusBar()->showMessage(tr("This kind of PSD opens as a single layer. Save keeps the "
                                    "original untouched and asks for a new file."));
        break;
    }
    Q_EMIT fileOpened(true);
}

void MainWindow::confirmDiscardAll(
    const std::function<void()> &proceed, const std::shared_ptr<Confirmed> &given)
{
    if (m_editor->transform() != nullptr) {
        m_editor->confirm();
    }
    for (std::size_t index = 0; index < m_pictures->count(); ++index) {
        const application::OpenPicture &picture = m_pictures->at(index);
        const auto confirmed = given->find(&picture);
        if (picture.history.isDirty()
            && (confirmed == given->end() || confirmed->second != picture.history.revision())) {
            given->insert_or_assign(&picture, picture.history.revision());
            m_pictures->activate(index);
            showActive();
            confirmDiscard([this, proceed, given] { confirmDiscardAll(proceed, given); });
            return;
        }
    }
    proceed();
}

void MainWindow::confirmDiscard(const std::function<void()> &proceed)
{
    if (m_editor->transform() != nullptr) {
        m_editor->confirm();
    }
    if (!m_editor->isDirty()) {
        proceed();
        return;
    }
    switch (m_prompts.askToSave(this, pictureName(m_pictures->active()))) {
    case UnsavedChoice::Save:
        save([proceed](bool saved) {
            if (saved) {
                proceed();
            }
        });
        break;
    case UnsavedChoice::Discard:
        proceed();
        break;
    case UnsavedChoice::Cancel:
        break;
    }
}

void MainWindow::save(const std::function<void(bool)> &then)
{
    if (m_editor->transform() != nullptr) {
        m_editor->confirm();
    }
    const application::PictureSource &source = m_pictures->active().source;
    const auto path = application::savePathOf(source, m_editor->picture());
    if (!path.has_value()) {
        saveAs(then);
        return;
    }
    write({.path = *path, .format = source.format}, then);
}

void MainWindow::saveAs(const std::function<void(bool)> &then)
{
    if (m_editor->transform() != nullptr) {
        m_editor->confirm();
    }
    const application::PictureSource &source = m_pictures->active().source;
    const application::SaveFormat format = application::saveAsFormatOf(source, m_editor->picture());
    const std::string untitled = tr("Untitled").toStdString();
    const auto chosen = m_prompts.chooseSaveFile(
        this, qStringOf(application::suggestedFileName(source, format, untitled)), format);
    if (!chosen.has_value()) {
        if (then) {
            then(false);
        }
        return;
    }
    write(application::locate(std::filesystem::path(chosen->path.toStdU16String()), chosen->format),
        then);
}

void MainWindow::write(const application::SaveLocation &location, std::function<void(bool)> then)
{
    if (m_saving != nullptr && m_saving->isRunning()) {
        if (then) {
            then(false);
        }
        return;
    }
    if (m_saving == nullptr) {
        m_saving = new QFutureWatcher<Written>(this);
        connect(m_saving, &QFutureWatcher<Written>::finished, this,
            [this] { showWritten(m_saving->result()); });
    }
    const domain::Document picture = m_editor->picture();
    m_savingPicture = &m_pictures->active();
    m_savingRevision = m_savingPicture->history.revision();
    m_savingEverything = application::keepsEverything(location.format, picture);
    m_savingTo = location;
    m_afterSave = std::move(then);
    setCursor(Qt::BusyCursor);
    const application::PictureWriter &writer = m_writer;
    m_saving->setFuture(QtConcurrent::run(
        // writeSafely já trata as exceções; o que o clang-tidy vê é a cópia do resultado
        // NOLINTNEXTLINE(bugprone-exception-escape)
        [&writer, picture, location] { return writeSafely(writer, picture, location); }));
}

void MainWindow::showWritten(const Written &written)
{
    unsetCursor();
    const std::function<void(bool)> then = std::exchange(m_afterSave, {});
    application::OpenPicture *picture = std::exchange(m_savingPicture, nullptr);
    if (!written.has_value()) {
        m_prompts.warn(this, tr("Save picture"), tr("The picture could not be saved."));
    } else if (m_savingEverything && picture != nullptr) {
        const std::u8string name = m_savingTo.path.filename().u8string();
        picture->source = {.name = {name.begin(), name.end()},
            .path = m_savingTo.path,
            .format = m_savingTo.format};
        picture->origin = m_savingTo.path;
        // a figura mudou enquanto era gravada: continua por salvar
        if (picture->history.revision() == m_savingRevision) {
            picture->history.markSaved();
        }
        refreshHistory();
    } else if (!m_savingEverything) {
        // as camadas só existem aqui: a figura continua por salvar
        statusBar()->showMessage(tr("A flat %1 copy was saved. Save as PSD to keep the layers.")
                .arg(labelOf(m_savingTo.format)));
    }
    // Uma cópia achatada ou uma revisão anterior não autoriza descartar a figura.
    const bool complete = written.has_value() && m_savingEverything && picture != nullptr
        && !picture->history.isDirty();
    Q_EMIT fileSaved(written.has_value());
    if (then) {
        then(complete);
    }
}

void MainWindow::chooseLanguage(std::optional<application::InterfaceLanguage> language)
{
    m_languages.choose(language);
    m_translator.apply(m_languages.current());
}

} // namespace click::ui
