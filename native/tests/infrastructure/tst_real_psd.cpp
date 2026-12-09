#include "domain/compositor.h"
#include "infrastructure/psd_reader.h"

#include <QDir>
#include <QFile>
#include <QTest>

#include <cstdint>
#include <vector>

using namespace click::application;
using namespace click::domain;
using namespace click::infrastructure;
using namespace Qt::StringLiterals;

namespace {

// Os PSD reais ficam fora do repositório, que é público: arte de quem os salvou
// não é publicada. O teste lê a pasta que esta variável apontar.
constexpr const char *folderVariable = "CLICK_REAL_PSD_DIR";

std::vector<std::uint8_t> bytesOf(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray data = file.readAll();
    return {data.begin(), data.end()};
}

} // namespace

class RealPsdTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void everyFileOpensWithItsLayers_data()
    {
        QTest::addColumn<QString>("path");
        const QString folder = qEnvironmentVariable(folderVariable);
        if (folder.isEmpty()) {
            QSKIP("CLICK_REAL_PSD_DIR is not set");
        }
        const auto files = QDir(folder).entryInfoList({u"*.psd"_s}, QDir::Files, QDir::Name);
        if (files.isEmpty()) {
            QSKIP("no PSD in CLICK_REAL_PSD_DIR");
        }
        for (const QFileInfo &file : files) {
            QTest::newRow(qPrintable(file.fileName())) << file.absoluteFilePath();
        }
    }

    void everyFileOpensWithItsLayers()
    {
        QFETCH(QString, path);
        const auto bytes = bytesOf(path);
        QVERIFY(!bytes.empty());
        const auto read = readPsd(bytes);
        QVERIFY2(read.has_value(), "the file did not open");
        // um PSD em RGB ou cinza abre camada a camada; só o CMYK abre achatado
        const bool cmyk = bytes.size() > 25 && bytes[25] == 4;
        QCOMPARE(read->loss == ReadLoss::Flattened, cmyk);
        QVERIFY(!read->document.layers().empty());
        // a figura toda se compõe sem sair dos limites
        const RgbaImage shown = flattened(read->document);
        QCOMPARE(shown.width(), read->document.width());
        QCOMPARE(shown.height(), read->document.height());
    }
};

QTEST_GUILESS_MAIN(RealPsdTest)
#include "tst_real_psd.moc"
