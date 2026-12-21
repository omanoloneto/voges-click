#include "infrastructure/suite_updates.h"

#include <QTest>

using namespace click::application;
using namespace click::infrastructure;
using namespace Qt::StringLiterals;

class SuiteUpdatesTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void comparesStableVersionsByNumber()
    {
        const auto tag = "https://github.com/omanoloneto/voges-click/releases/tag/v2.10.0"_ba;
        QCOMPARE(SuiteUpdates::releaseAt(302, tag), releaseNumber("2.10.0"));
        QVERIFY(releaseNumber("2.10.0") > releaseNumber("2.9.9"));
        QVERIFY(!SuiteUpdates::releaseAt(200, tag));
        QVERIFY(!SuiteUpdates::releaseAt(302, "https://example.org/releases/tag/v2.10.0"_ba));
        QVERIFY(!SuiteUpdates::releaseAt(302, tag + "?another"_ba));
        QVERIFY(!SuiteUpdates::releaseAt(302, tag + ", "_ba + tag));
    }

    void rejectsUnexpectedVersionStrings()
    {
        for (const auto *text : {"", "v2.0.1", "1", "2.0", "2..0", "1.02.3", "1.-2.3", "1.2.3.4",
                 "2.0.0-beta", "10000.0.0", "1.0.2\n", "1.0.0+build", "-1.0.0"}) {
            QVERIFY2(!releaseNumber(text), text);
        }
    }
};

QTEST_APPLESS_MAIN(SuiteUpdatesTest)
#include "tst_suite_updates.moc"
