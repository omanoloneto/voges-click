#include "ui/update_button.h"

#include <QCoreApplication>
#include <QEvent>
#include <QPointer>

using namespace Qt::StringLiterals;

namespace click::ui {

UpdateButton::UpdateButton(application::Updates &updates, QWidget *parent)
    : QToolButton(parent)
    , m_updates(updates)
{
    setObjectName(u"updateStatus"_s);
    setAutoRaise(true);
    connect(this, &QToolButton::clicked, this, &UpdateButton::activate);
    check();
}

void UpdateButton::changeEvent(QEvent *event)
{
    QToolButton::changeEvent(event);
    if (event->type() == QEvent::LanguageChange) {
        showState(m_state);
    }
}

void UpdateButton::check()
{
    showState(State::Checking);
    m_updates.check([self = QPointer(this)](std::optional<application::Release> latest) {
        if (!self) {
            return;
        }
        const auto current =
            application::releaseNumber(QCoreApplication::applicationVersion().toStdString());
        if (!latest || !current) {
            self->showState(State::Offline);
        } else if (*latest <= *current) {
            self->showState(State::Current);
        } else {
            const auto [major, minor, patch] = *latest;
            self->m_version = u"%1.%2.%3"_s.arg(major).arg(minor).arg(patch);
            self->showState(self->m_updates.installed() ? State::Available : State::Download);
        }
    });
}

void UpdateButton::activate()
{
    if (m_state == State::Available) {
        Q_EMIT updateRequested();
    } else if (m_state == State::Download) {
        if (!m_updates.openDownloadPage()) {
            showState(State::Offline);
        }
    } else {
        check();
    }
}

void UpdateButton::launch(application::InterfaceLanguage language)
{
    showState(State::Opening);
    m_updates.launch(language, [self = QPointer(this)](bool started) {
        if (self) {
            self->showState(started ? State::Available : State::Download);
            Q_EMIT self->launched(started);
        }
    });
}

void UpdateButton::showState(State state)
{
    m_state = state;
    setEnabled(state != State::Checking && state != State::Opening);
    setToolTip(QString());
    switch (state) {
    case State::Checking:
        setText(tr("Checking for updates…"));
        break;
    case State::Opening:
        setText(tr("Opening Voges Updater…"));
        break;
    case State::Current:
        setText(tr("Up to date"));
        setToolTip(tr("Voges Click %1. Check again.").arg(QCoreApplication::applicationVersion()));
        break;
    case State::Offline:
        setText(tr("Check for updates"));
        setToolTip(tr("Could not check for updates. Try again."));
        break;
    case State::Available:
        setText(tr("Update to %1").arg(m_version));
        setToolTip(tr("Close the editor and open Voges Updater"));
        break;
    case State::Download:
        setText(tr("Download %1").arg(m_version));
        setToolTip(tr("Open the Voges Click download page"));
        break;
    }
}

} // namespace click::ui
