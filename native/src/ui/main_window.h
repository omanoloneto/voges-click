#pragma once

#include "application/interface_language.h"

#include <QMainWindow>

#include <optional>

class QAction;
class QActionGroup;
class QMenu;

namespace click::application {
class LanguageChoice;
}

namespace click::ui {

class InterfaceTranslator;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    // languages e translator são de quem chama e precisam viver mais que a janela.
    MainWindow(application::LanguageChoice &languages, InterfaceTranslator &translator,
        QWidget *parent = nullptr);

protected:
    void changeEvent(QEvent *event) override;

private:
    void buildMenus();
    void retranslate();
    void chooseLanguage(std::optional<application::InterfaceLanguage> language);

    application::LanguageChoice &m_languages;
    InterfaceTranslator &m_translator;
    QMenu *m_fileMenu = nullptr;
    QMenu *m_languageMenu = nullptr;
    QActionGroup *m_languageGroup = nullptr;
    QAction *m_systemLanguageAction = nullptr;
    QAction *m_quitAction = nullptr;
};

} // namespace click::ui
