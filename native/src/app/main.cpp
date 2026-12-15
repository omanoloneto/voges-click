#include "app/version.h"
#include "application/language_choice.h"
#include "infrastructure/image_files.h"
#include "infrastructure/qt_image_clipboard.h"
#include "infrastructure/qt_text_renderer.h"
#include "infrastructure/settings_language_store.h"
#include "infrastructure/thread_pool_workers.h"
#include "ui/dialog_prompts.h"
#include "ui/interface_translator.h"
#include "ui/main_window.h"

#include <QApplication>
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
    const QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(u"omanoloneto"_s);
    QCoreApplication::setOrganizationDomain(u"omanoloneto.com"_s);
    QCoreApplication::setApplicationName(u"Voges Click"_s);
    QCoreApplication::setApplicationVersion(QString::fromUtf8(
        click::app::version.data(), static_cast<qsizetype>(click::app::version.size())));

    std::vector<std::string> systemLocales;
    for (const QString &locale : QLocale::system().uiLanguages()) {
        systemLocales.push_back(locale.toStdString());
    }

    QSettings settings;
    click::infrastructure::SettingsLanguageStore languageStore(settings);
    click::application::LanguageChoice languages(languageStore, std::move(systemLocales));
    click::ui::InterfaceTranslator translator;
    const click::infrastructure::ImageFileReader pictureReader;
    const click::infrastructure::ImageFileWriter pictureWriter;
    const click::infrastructure::QtTextRenderer textRenderer;
    click::infrastructure::QtImageClipboard clipboard;
    click::infrastructure::ThreadPoolWorkers workers;
    click::ui::DialogPrompts prompts;
    click::ui::MainWindow window({.languages = languages,
        .translator = translator,
        .reader = pictureReader,
        .writer = pictureWriter,
        .text = textRenderer,
        .clipboard = clipboard,
        .workers = workers,
        .prompts = prompts});
    // um arquivo dado na linha de comando abre de uma vez
    const QStringList arguments = QCoreApplication::arguments();
    if (arguments.size() > 1) {
        window.openFile(arguments.at(1));
    }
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
