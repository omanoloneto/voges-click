#include "app/version.h"
#include "application/language_choice.h"
#include "infrastructure/image_files.h"
#include "infrastructure/qt_image_clipboard.h"
#include "infrastructure/qt_text_renderer.h"
#include "infrastructure/settings_language_store.h"
#include "infrastructure/suite_updates.h"
#include "infrastructure/thread_pool_workers.h"
#include "ui/dialog_prompts.h"
#include "ui/interface_translator.h"
#include "ui/main_window.h"
#include "ui/system_open.h"

#include <QApplication>
#include <QIcon>
#include <QLocale>
#include <QSettings>
#include <QStringList>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <utility>
#include <vector>

using namespace Qt::StringLiterals;

namespace {

int run(int argc, char **argv)
{
    QApplication app(argc, argv);
    click::ui::SystemOpen requests(app, QCoreApplication::arguments().mid(1));
    QCoreApplication::setOrganizationName(u"omanoloneto"_s);
    QCoreApplication::setOrganizationDomain(u"omanoloneto.com"_s);
    QCoreApplication::setApplicationName(u"Voges Click"_s);
#ifdef Q_OS_LINUX
    QGuiApplication::setDesktopFileName(u"com.omanoloneto.voges_click"_s);
    QGuiApplication::setWindowIcon(QIcon(u":/icon_rounded.png"_s));
#endif
    QCoreApplication::setApplicationVersion(QString::fromUtf8(
        click::app::version.data(), static_cast<qsizetype>(click::app::version.size())));

    std::vector<std::string> systemLocales;
    for (const QString &locale : QLocale::system().uiLanguages()) {
        systemLocales.push_back(locale.toStdString());
    }

#ifdef Q_OS_MACOS
    // A sandbox permite gravar nas preferências do próprio com.omanoloneto.vogesClick.
    QSettings settings(u"omanoloneto.com"_s, u"vogesClick"_s);
#else
    QSettings settings;
#endif
    click::infrastructure::SettingsLanguageStore languageStore(settings);
    languageStore.migrate();
    click::application::LanguageChoice languages(languageStore, std::move(systemLocales));
    click::ui::InterfaceTranslator translator;
    const click::infrastructure::ImageFileReader pictureReader;
    const click::infrastructure::ImageFileWriter pictureWriter;
    const click::infrastructure::QtTextRenderer textRenderer;
    click::infrastructure::QtImageClipboard clipboard;
    click::infrastructure::ThreadPoolWorkers workers;
    click::infrastructure::SuiteUpdates updates;
    click::ui::DialogPrompts prompts;
    click::ui::MainWindow window({.languages = languages,
        .translator = translator,
        .reader = pictureReader,
        .writer = pictureWriter,
        .text = textRenderer,
        .clipboard = clipboard,
        .workers = workers,
        .prompts = prompts,
        .updates = &updates});
    requests.deliverTo(window);
    window.show();
    return QApplication::exec();
}

} // namespace

int main(int argc, char **argv)
{
    try {
        return run(argc, argv);
    } catch (const std::exception &failure) {
        // sem janela para avisar: falta de memória ao abrir é o único caso esperado aqui
        static_cast<void>(std::fputs(failure.what(), stderr));
        return EXIT_FAILURE;
    }
}
