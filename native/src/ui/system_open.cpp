#include "ui/system_open.h"

#include "ui/main_window.h"

#include <QCoreApplication>
#include <QFileOpenEvent>
#include <QUrl>

#include <utility>

namespace click::ui {

SystemOpen::SystemOpen(QCoreApplication &app, const QStringList &arguments)
    : QObject(&app)
{
    for (const QString &argument : arguments) {
        if (!argument.isEmpty() && !argument.startsWith(u'-')) {
            m_pending.append(argument);
        }
    }
    app.installEventFilter(this);
}

void SystemOpen::deliverTo(MainWindow &window)
{
    m_window = &window;
    window.openFiles(std::exchange(m_pending, {}));
}

bool SystemOpen::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::FileOpen || watched != parent()) {
        return false;
    }
    const auto *request = dynamic_cast<QFileOpenEvent *>(event);
    if (request == nullptr) {
        return false;
    }
    const QString path = request->url().toLocalFile();
    if (path.isEmpty()) {
        return false;
    }
    if (m_window) {
        m_window->openFile(path);
    } else {
        m_pending.append(path);
    }
    return true;
}

} // namespace click::ui
