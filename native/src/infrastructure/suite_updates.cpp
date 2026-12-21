#include "infrastructure/suite_updates.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>

#include <utility>

using namespace Qt::StringLiterals;

namespace click::infrastructure {
namespace {
const auto releases = "https://github.com/omanoloneto/voges-click/releases/"_ba;

QString helperPath()
{
#ifdef Q_OS_MACOS
    return QDir::cleanPath(
        QCoreApplication::applicationDirPath() + u"/../Helpers/Voges Updater.app"_s);
#elifdef Q_OS_WIN
    return QCoreApplication::applicationDirPath() + u"/updater/voges_updater.exe"_s;
#else
    return u"/usr/lib/voges-click/updater/voges_updater"_s;
#endif
}

#ifdef Q_OS_WIN
// O instalador precisa substituir todos os arquivos do helper, inclusive as DLLs em uso.
bool copyHelper(const QDir &source, const QString &destination)
{
    if (!QDir().mkpath(destination)) {
        return false;
    }
    const auto entries = source.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);
    for (const QFileInfo &entry : entries) {
        if (entry.isSymLink() || entry.isJunction()) {
            return false;
        }
        const QString path = QDir(destination).filePath(entry.fileName());
        if (entry.isDir() ? !copyHelper(QDir(entry.filePath()), path)
                          : !QFile::copy(entry.filePath(), path)) {
            return false;
        }
    }
    return true;
}
#endif

#ifndef Q_OS_MACOS
bool startHelper(const QString &helper, application::InterfaceLanguage language)
{
    QProcess process;
    auto environment = QProcessEnvironment::systemEnvironment();
    const auto code = application::languageCode(language);
    environment.insert(u"VOGES_CLICK_LANGUAGE"_s,
        QString::fromLatin1(code.data(), static_cast<qsizetype>(code.size())));
    process.setProcessEnvironment(environment);
    QStringList arguments {u"--voges-updater"_s};
#ifdef Q_OS_WIN
    QTemporaryDir temp(QDir::tempPath() + u"/voges-updater-XXXXXX"_s);
    const QString copy = temp.filePath(u"app"_s);
    if (!temp.isValid() || !copyHelper(QFileInfo(helper).dir(), copy)) {
        return false;
    }
    arguments.append(
        u"--relaunch="_s + QDir::toNativeSeparators(QCoreApplication::applicationFilePath()));
    process.setProgram(copy + u"/voges_updater.exe"_s);
    process.setArguments(arguments);
    process.setWorkingDirectory(temp.path());
    if (!process.startDetached()) {
        return false;
    }
    // O próprio Voges Updater remove as cópias antigas na próxima execução.
    temp.setAutoRemove(false);
    return true;
#else
    process.setProgram(helper);
    process.setArguments(arguments);
    process.setWorkingDirectory(u"/"_s);
    return process.startDetached();
#endif
}
#endif
} // namespace

std::optional<application::Release> SuiteUpdates::releaseAt(int status, const QByteArray &location)
{
    const auto prefix = releases + "tag/v"_ba;
    if ((status != 301 && status != 302 && status != 303 && status != 307 && status != 308)
        || !location.startsWith(prefix)) {
        return std::nullopt;
    }
    return application::releaseNumber(
        std::string_view(location).substr(static_cast<std::size_t>(prefix.size())));
}

void SuiteUpdates::check(std::function<void(std::optional<application::Release>)> done)
{
    QNetworkRequest request(QUrl::fromEncoded(releases + "latest"_ba));
    request.setAttribute(
        QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setRawHeader("User-Agent"_ba, "Voges-Updater"_ba);
    QNetworkReply *reply = m_network.head(request);
    QTimer::singleShot(15000, reply, &QNetworkReply::abort);
    QObject::connect(reply, &QNetworkReply::finished, reply, [reply, done = std::move(done)] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        done(reply->error() == QNetworkReply::NoError
                ? releaseAt(status, reply->rawHeader("Location"_ba))
                : std::nullopt);
    });
}

bool SuiteUpdates::installed() const
{
    const QFileInfo helper(helperPath());
#ifdef Q_OS_MACOS
    const QSettings info(helper.filePath() + u"/Contents/Info.plist"_s, QSettings::NativeFormat);
    return info.value(u"CFBundleIdentifier"_s).toString() == u"com.omanoloneto.vogesUpdater"_s
        && helper.isDir() && !helper.isSymLink() && !helper.filePath().startsWith(u"/Volumes/"_s)
        && !helper.filePath().contains(u"/AppTranslocation/"_s);
#elifdef Q_OS_WIN
    return helper.isFile() && !helper.isSymLink()
        && QFileInfo(QCoreApplication::applicationDirPath() + u"/unins000.exe"_s).isFile();
#else
    return QCoreApplication::applicationFilePath() == u"/usr/lib/voges-click/voges_click"_s
        && helper.isFile() && helper.isExecutable() && !helper.isSymLink()
        && QFileInfo(u"/usr/bin/dpkg-query"_s).isExecutable();
#endif
}

void SuiteUpdates::launch(application::InterfaceLanguage language, std::function<void(bool)> done)
{
    if (!installed()) {
        done(false);
        return;
    }
#ifdef Q_OS_MACOS
    Q_UNUSED(language)
    // LaunchServices abre o app fora da sandbox do editor e sem argumentos.
    done(QDesktopServices::openUrl(QUrl::fromLocalFile(helperPath())));
#else
    auto *watcher = new QFutureWatcher<bool>(&m_network);
    QObject::connect(
        watcher, &QFutureWatcher<bool>::finished, watcher, [watcher, done = std::move(done)] {
            watcher->deleteLater();
            done(watcher->result());
        });
    watcher->setFuture(QtConcurrent::run(startHelper, helperPath(), language));
#endif
}

bool SuiteUpdates::openDownloadPage() const
{
    return QDesktopServices::openUrl(QUrl(u"https://omanoloneto.pro/voges/click/"_s));
}

} // namespace click::infrastructure
