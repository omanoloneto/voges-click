#pragma once

#include "application/updates.h"

#include <QByteArray>
#include <QNetworkAccessManager>

namespace click::infrastructure {

class SuiteUpdates final : public application::Updates {
public:
    void check(std::function<void(std::optional<application::Release>)> done) override;
    [[nodiscard]] bool installed() const override;
    void launch(application::InterfaceLanguage language, std::function<void(bool)> done) override;
    [[nodiscard]] bool openDownloadPage() const override;

    [[nodiscard]] static std::optional<application::Release> releaseAt(
        int status, const QByteArray &location);

private:
    QNetworkAccessManager m_network;
};

} // namespace click::infrastructure
