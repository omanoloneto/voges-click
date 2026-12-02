#include "ui/main_window.h"

#include "application/language_choice.h"
#include "ui/interface_translator.h"

#include <QAction>
#include <QActionGroup>
#include <QEvent>
#include <QMenu>
#include <QMenuBar>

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

} // namespace

MainWindow::MainWindow(
    application::LanguageChoice &languages, InterfaceTranslator &translator, QWidget *parent)
    : QMainWindow(parent)
    , m_languages(languages)
    , m_translator(translator)
{
    setObjectName(u"mainWindow"_s);
    resize(1280, 860);
    buildMenus();
    m_translator.apply(m_languages.current());
    retranslate();
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::buildMenus()
{
    m_fileMenu = menuBar()->addMenu(QString());
    m_fileMenu->setObjectName(u"fileMenu"_s);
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

void MainWindow::retranslate()
{
    setWindowTitle(u"Voges Click"_s);
    m_fileMenu->setTitle(tr("&File"));
    m_languageMenu->setTitle(tr("&Language"));
    m_systemLanguageAction->setText(tr("&System language"));
    m_quitAction->setText(tr("&Quit"));
}

void MainWindow::chooseLanguage(std::optional<application::InterfaceLanguage> language)
{
    m_languages.choose(language);
    m_translator.apply(m_languages.current());
}

} // namespace click::ui
