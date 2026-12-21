#pragma once

#include <QObject>
#include <QPointer>
#include <QStringList>

class QCoreApplication;

namespace click::ui {

class MainWindow;

// Os argumentos vêm sem o executável. O Finder pode pedir arquivos antes de a janela existir.
class SystemOpen final : public QObject {
public:
    SystemOpen(QCoreApplication &app, const QStringList &arguments);
    void deliverTo(MainWindow &window);
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QStringList m_pending;
    QPointer<MainWindow> m_window;
};

} // namespace click::ui
