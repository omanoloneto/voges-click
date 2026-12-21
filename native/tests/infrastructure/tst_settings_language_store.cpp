#include "infrastructure/settings_language_store.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace click::application;
using namespace click::infrastructure;
using namespace Qt::StringLiterals;

class SettingsLanguageStoreTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        QVERIFY(m_folder.isValid());
        m_file = m_folder.filePath(u"settings.ini"_s);
        QFile::remove(m_file);
    }

    void importsTheLegacyJsonOnlyOnce()
    {
        QSettings settings(m_file, QSettings::IniFormat);
        SettingsLanguageStore store(settings);
        QFile file(m_folder.filePath(u"shared_preferences.json"_s));
        QVERIFY(file.open(QIODevice::WriteOnly));
        const auto json = R"({"flutter.app_language":"pt","anotherKey":"en"})"_ba;
        QCOMPARE(file.write(json), json.size());
        file.close();
        store.migrateFrom(file.fileName());
        QCOMPARE(store.chosenLanguage(), std::optional {InterfaceLanguage::Portuguese});
        store.setChosenLanguage(std::nullopt);
        store.migrateFrom(file.fileName());
        QCOMPARE(store.chosenLanguage(), std::nullopt);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), json);
    }

    void importsAppleDefaultsWithoutOverwritingQtPreferences()
    {
        QSettings settings(m_file, QSettings::IniFormat);
        SettingsLanguageStore store(settings);
        settings.setValue(u"flutter.app_language"_s, u"es"_s);
        store.migrateFrom({});
        QCOMPARE(store.chosenLanguage(), std::optional {InterfaceLanguage::Spanish});
        settings.clear();
        settings.setValue(u"flutter.app_language"_s, u"en"_s);
        store.setChosenLanguage(InterfaceLanguage::Portuguese);
        store.migrateFrom({});
        QCOMPARE(store.chosenLanguage(), std::optional {InterfaceLanguage::Portuguese});
    }

    void rejectsInvalidAndOversizedPreferences()
    {
        QSettings settings(m_file, QSettings::IniFormat);
        SettingsLanguageStore store(settings);
        QFile file(m_folder.filePath(u"shared_preferences.json"_s));
        for (const auto &bytes : {R"({"flutter.app_language":"xx"})"_ba, "{"_ba,
                 R"({"flutter.app_language":"en"})"_ba + QByteArray(65536, ' ')}) {
            settings.clear();
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(bytes), bytes.size());
            file.close();
            store.migrateFrom(file.fileName());
            QCOMPARE(store.chosenLanguage(), std::nullopt);
        }
    }

    void nothingStoredMeansNoChoice()
    {
        QSettings settings(m_file, QSettings::IniFormat);
        const SettingsLanguageStore store(settings);
        QCOMPARE(store.chosenLanguage(), std::nullopt);
    }

    void aChoiceSurvivesClosingTheSettings()
    {
        {
            QSettings settings(m_file, QSettings::IniFormat);
            SettingsLanguageStore store(settings);
            store.setChosenLanguage(InterfaceLanguage::Portuguese);
        }
        QSettings settings(m_file, QSettings::IniFormat);
        const SettingsLanguageStore store(settings);
        QCOMPARE(store.chosenLanguage(), std::optional {InterfaceLanguage::Portuguese});
    }

    void clearingTheChoiceRemovesTheKey()
    {
        QSettings settings(m_file, QSettings::IniFormat);
        SettingsLanguageStore store(settings);
        store.setChosenLanguage(InterfaceLanguage::Spanish);

        store.setChosenLanguage(std::nullopt);

        QCOMPARE(store.chosenLanguage(), std::nullopt);
        QVERIFY(!settings.contains(u"app_language"_s));
    }

    void usesTheKeyAndTheCodesOfVersion1()
    {
        QSettings settings(m_file, QSettings::IniFormat);
        settings.setValue(u"app_language"_s, u"es"_s);
        const SettingsLanguageStore store(settings);
        QCOMPARE(store.chosenLanguage(), std::optional {InterfaceLanguage::Spanish});
    }

    void aValueThatIsNotALanguageMeansNoChoice()
    {
        QSettings settings(m_file, QSettings::IniFormat);
        settings.setValue(u"app_language"_s, u"klingon"_s);
        const SettingsLanguageStore store(settings);
        QCOMPARE(store.chosenLanguage(), std::nullopt);
    }

private:
    QTemporaryDir m_folder;
    QString m_file;
};

QTEST_APPLESS_MAIN(SettingsLanguageStoreTest)
#include "tst_settings_language_store.moc"
