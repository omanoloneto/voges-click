#pragma once

#include "application/updates.h"

#include <QToolButton>

#include <cstdint>

namespace click::ui {

class UpdateButton final : public QToolButton {
    Q_OBJECT

public:
    explicit UpdateButton(application::Updates &updates, QWidget *parent);
    void launch(application::InterfaceLanguage language);

Q_SIGNALS:
    void updateRequested();
    void launched(bool started);

protected:
    void changeEvent(QEvent *event) override;

private:
    enum class State : std::uint8_t { Checking, Current, Offline, Available, Download, Opening };
    void check();
    void showState(State state);
    void activate();

    application::Updates &m_updates;
    State m_state = State::Checking;
    QString m_version;
};

} // namespace click::ui
