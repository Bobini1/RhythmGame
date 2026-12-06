#include "resource_managers/ScanThemes.h"
#include "resource_managers/SerializeConfig.h"

#include "support/CreateQmlPropertyMap.h"
#include "support/PathToQString.h"
#include "support/QStringToPath.h"

#include <catch2/catch_test_macros.hpp>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QString>

#include <filesystem>
#include <memory>

namespace {

void
writeLr2Skin(const std::filesystem::path& path,
             const int type,
             const QString& title)
{
    std::filesystem::create_directories(path.parent_path());

    QFile file(support::pathToQString(path));
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Text));
    file.write(QString("#INFORMATION,%1,%2,Tester\n#ENDOFHEADER\n")
                 .arg(type)
                 .arg(title)
                 .toUtf8());
}

void
writeLr2SkinBytes(const std::filesystem::path& path, const QByteArray& data)
{
    std::filesystem::create_directories(path.parent_path());

    QFile file(support::pathToQString(path));
    REQUIRE(file.open(QIODevice::WriteOnly));
    REQUIRE(file.write(data) == data.size());
}

auto
makeThemesRoot(QTemporaryDir& tempDir) -> std::filesystem::path
{
    REQUIRE(tempDir.isValid());
    return support::qStringToPath(tempDir.path());
}

} // namespace

TEST_CASE("A chart result theme does not replace the configured course result",
          "[themes]")
{
    QTemporaryDir tempDir;
    const auto themesRoot = makeThemesRoot(tempDir);
    writeLr2SkinBytes(themesRoot / "Default" / "Result.qml",
                      "import QtQuick\n");
    writeLr2SkinBytes(themesRoot / "Default" / "CourseResult.qml",
                      "import QtQuick\n");
    writeLr2SkinBytes(themesRoot / "Default" / "theme.json", R"({
        "scripts": { "result": "Result.qml", "courseResult": "CourseResult.qml" }
    })");
    writeLr2SkinBytes(themesRoot / "ChartResult" / "Result.qml",
                      "import QtQuick\n");
    writeLr2SkinBytes(themesRoot / "ChartResult" / "theme.json", R"({
        "scripts": { "result": "Result.qml" }
    })");
    const auto themes = resource_managers::scanThemes(themesRoot);
    auto config =
      std::unique_ptr<QQmlPropertyMap>(support::createQmlPropertyMap());
    resource_managers::fillWithDefaults(*config, themes);
    const auto configPath = themesRoot / "profile.json";
    writeLr2SkinBytes(configPath, R"({
        "result": "ChartResult", "courseResult": "ChartResult"
    })");
    resource_managers::readConfig(configPath, *config, themes);
    CHECK(config->value("result").toString() == "ChartResult");
    CHECK(config->value("courseResult").toString() == "Default");
}

TEST_CASE("Theme scanner preserves source languages and canonicalizes locales",
          "[themes][translations]")
{
    QTemporaryDir tempDir;
    const auto themesRoot = makeThemesRoot(tempDir);
    const auto themeRoot = themesRoot / "ScriptLocaleTheme";

    writeLr2SkinBytes(themeRoot / "main.qml", QByteArray("import QtQuick\n"));
    writeLr2SkinBytes(themeRoot / "zh_Hant_TW.qm", QByteArray("translation"));
    writeLr2SkinBytes(themeRoot / "theme.json", QByteArray(R"({
        "scripts": { "main": "main.qml" },
        "translations": { "en": "", "fr_CA": "", "zh_Hant_TW": "zh_Hant_TW.qm" }
      })"));

    const auto themes = resource_managers::scanThemes(themesRoot);

    REQUIRE(themes.contains(QStringLiteral("ScriptLocaleTheme")));
    const auto translations =
      themes[QStringLiteral("ScriptLocaleTheme")].getTranslations();
    REQUIRE(translations.contains(QStringLiteral("en")));
    CHECK(translations.value(QStringLiteral("en")).isEmpty());
    CHECK_FALSE(translations.value(QStringLiteral("en")).isValid());
    REQUIRE(translations.contains(QStringLiteral("fr-CA")));
    CHECK(translations.value(QStringLiteral("fr-CA")).isEmpty());
    CHECK(translations.contains(QStringLiteral("zh-Hant-TW")));
    CHECK(translations.value(QStringLiteral("zh-Hant-TW")).toLocalFile() ==
          support::pathToQString(themeRoot / "zh_Hant_TW.qm"));
    CHECK_FALSE(translations.contains(QStringLiteral("zh_Hant_TW")));
}

TEST_CASE("Theme discovery isolates invalid settings", "[themes]")
{
    QTemporaryDir directory;
    const auto root = makeThemesRoot(directory);
    writeLr2SkinBytes(root / "Default" / "theme.json",
                      R"({"scripts":{"main":"main.qml"}})");
    writeLr2SkinBytes(
      root / "Broken" / "theme.json",
      R"({"scripts":{"main":"main.qml"},"settings":{"main":"settings.json"}})");
    SECTION("missing settings items")
    {
        writeLr2SkinBytes(root / "Broken" / "settings.json", "{}");
    }
    SECTION("invalid choice default")
    {
        writeLr2SkinBytes(
          root / "Broken" / "settings.json",
          R"({"items":[{"id":"choice","name":{"en":"Choice"},"type":"choice","default":"absent","choices":[{"name":{"en":"Present"},"value":"present"}]}]})");
    }
    const auto themes = resource_managers::scanThemes(root);
    REQUIRE(themes.contains("Default"));
    CHECK(themes.size() == 1);
}

TEST_CASE("Imported skins with matching titles and filenames retain separate "
          "selections",
          "[themes][lr2]")
{
    QTemporaryDir tempDir;
    const auto root = makeThemesRoot(tempDir);
    const auto installed = root / "installed";
    const auto user = root / "user";
    writeLr2Skin(
      installed / "Classic" / "Blue" / "Play" / "game.lr2skin", 4, "Nine");
    writeLr2Skin(
      installed / "Classic" / "Red" / "Play" / "game.lr2skin", 4, "Nine");
    writeLr2Skin(user / "Gold" / "game.lr2skin", 4, "Nine");
    writeLr2Skin(user / "Silver" / "game.lr2skin", 4, "Nine");

    const auto themes = resource_managers::scanThemes(installed, user);
    REQUIRE(themes.size() == 4);
    const QString oldKey = "Nine (game.lr2skin)";
    REQUIRE(themes.contains(oldKey));
    CHECK(themes[oldKey].displayName == "Nine (Gold)");
    QStringList labels;
    const auto configPath = root / "profile.json";
    for (const auto& [key, family] : themes.asKeyValueRange()) {
        labels.append(family.displayName);
        CHECK_FALSE(key.contains('/'));
        CHECK_FALSE(key.contains('\\'));
        auto config =
          std::unique_ptr<QQmlPropertyMap>(support::createQmlPropertyMap());
        config->insert("k9", key);
        resource_managers::writeConfig(configPath, *config);
        const auto rescanned = resource_managers::scanThemes(installed, user);
        config->insert("k9", "Default");
        resource_managers::readConfig(configPath, *config, rescanned);
        const auto restored = config->value("k9").toString();
        REQUIRE(restored == key);
        CHECK(rescanned[restored].getScreens()["k9"].getCsvPath() ==
              family.getScreens()["k9"].getCsvPath());
    }
    labels.sort();
    const QStringList expected{
        "Nine (Blue/Play)", "Nine (Gold)", "Nine (Red/Play)", "Nine (Silver)"
    };
    CHECK(labels == expected);
}

TEST_CASE("A user PMS JSON skin overrides the bundled copy at the same relative path",
          "[themes][lr2]")
{
    QTemporaryDir tempDir;
    const auto root = makeThemesRoot(tempDir);
    const auto json =
      R"({"type":4,"name":"beatoraja default","note":{"dst":[{},{},{},{},{},{},{},{},{}],"note":[0,1,2,3,4,5,6,7,8]}})";
    for (const auto* origin : { "bundled", "user" })
        writeLr2SkinBytes(root / origin / "Default9" / "play9.json", json);

    const auto single = resource_managers::scanThemes(root / "bundled");
    const QString key = "beatoraja default (play9.json)";
    REQUIRE(single.contains(key));
    CHECK(single[key].displayName == "beatoraja default");
    const auto themes =
      resource_managers::scanThemes(root / "bundled", root / "user");
    REQUIRE(themes.size() == 1);
    REQUIRE(themes.contains(key));
    CHECK(themes[key].displayName == "beatoraja default");
    CHECK(support::qStringToPath(themes[key].getScreens()["k9"].getCsvPath()) ==
          root / "user" / "Default9" / "play9.json");
}

TEST_CASE("LR2 skin scanner skips unsupported beatoraja keymodes",
          "[themes][lr2]")
{
    QTemporaryDir tempDir;
    const auto themesRoot = makeThemesRoot(tempDir);
    const auto skinRoot = themesRoot / "MixedSkin";

    writeLr2Skin(skinRoot / "play7.lr2skin", 0, QStringLiteral("Seven"));
    writeLr2Skin(
      skinRoot / "play7battle.lr2skin", 12, QStringLiteral("Seven Battle"));
    writeLr2Skin(skinRoot / "play9.lr2skin", 4, QStringLiteral("Nine"));
    writeLr2Skin(
      skinRoot / "play9battle.lr2skin", 14, QStringLiteral("Nine Battle"));
    writeLr2Skin(
      skinRoot / "play24.lr2skin", 16, QStringLiteral("Twenty Four"));
    writeLr2Skin(
      skinRoot / "play48.lr2skin", 17, QStringLiteral("Forty Eight"));
    writeLr2Skin(skinRoot / "play24battle.lr2skin",
                 18,
                 QStringLiteral("Twenty Four Battle"));

    const auto themes = resource_managers::scanThemes(themesRoot);

    REQUIRE(themes.contains(QStringLiteral("Seven (play7.lr2skin)")));
    CHECK(themes[QStringLiteral("Seven (play7.lr2skin)")].getScreens().contains(
      QStringLiteral("k7")));
    CHECK(themes[QStringLiteral("Seven (play7.lr2skin)")].getScreens().contains(
      QStringLiteral("k5")));

    REQUIRE(
      themes.contains(QStringLiteral("Seven Battle (play7battle.lr2skin)")));
    CHECK(themes[QStringLiteral("Seven Battle (play7battle.lr2skin)")]
            .getScreens()
            .contains(QStringLiteral("k7battle")));
    CHECK(themes[QStringLiteral("Seven Battle (play7battle.lr2skin)")]
            .getScreens()
            .contains(QStringLiteral("k5battle")));

    REQUIRE(themes.contains(QStringLiteral("Nine (play9.lr2skin)")));
    CHECK(themes[QStringLiteral("Nine (play9.lr2skin)")].getScreens().contains(
      QStringLiteral("k9")));
    CHECK_FALSE(
      themes.contains(QStringLiteral("Nine Battle (play9battle.lr2skin)")));
    CHECK_FALSE(
      themes.contains(QStringLiteral("Twenty Four (play24.lr2skin)")));
    CHECK_FALSE(
      themes.contains(QStringLiteral("Forty Eight (play48.lr2skin)")));
    CHECK_FALSE(themes.contains(
      QStringLiteral("Twenty Four Battle (play24battle.lr2skin)")));
}

TEST_CASE("LR2 skin scanner reads no-BOM headers as CP932",
          "[themes][lr2][encoding]")
{
    QTemporaryDir tempDir;
    const auto themesRoot = makeThemesRoot(tempDir);
    const auto skinRoot = themesRoot / "Cp932Skin";

    writeLr2SkinBytes(
      skinRoot / "play7.lr2skin",
      QByteArray("#INFORMATION,0,\x87\x40,Tester\n"
                 "#CUSTOMOPTION,\x87\x40(Custom),900,\x82\xa0(Default),"
                 "\x82\xa2(Alt)\n"
                 "#ENDOFHEADER\n"));

    const auto themes = resource_managers::scanThemes(themesRoot);

    const auto familyName =
      QString(QChar(0x2460)) + QStringLiteral(" (play7.lr2skin)");
    REQUIRE(themes.contains(familyName));

    const auto screens = themes[familyName].getScreens();
    REQUIRE(screens.contains(QStringLiteral("k7")));

    const auto settingsData = screens[QStringLiteral("k7")].getSettingsData();
    const auto settings =
      QJsonDocument::fromJson(settingsData.toUtf8()).object();
    const auto items = settings[QStringLiteral("items")].toArray();
    REQUIRE(items.size() == 1);

    const auto item = items[0].toObject();
    CHECK(item[QStringLiteral("name")]
            .toObject()[QStringLiteral("en")]
            .toString() == QString(QChar(0x2460)) + QStringLiteral("(Custom)"));

    const auto choices = item[QStringLiteral("choices")].toArray();
    REQUIRE(choices.size() == 2);
    CHECK(choices[0]
            .toObject()[QStringLiteral("name")]
            .toObject()[QStringLiteral("en")]
            .toString() ==
          QString(QChar(0x3042)) + QStringLiteral("(Default)"));
    CHECK(choices[1]
            .toObject()[QStringLiteral("name")]
            .toObject()[QStringLiteral("en")]
            .toString() == QString(QChar(0x3044)) + QStringLiteral("(Alt)"));
}

TEST_CASE("LR2 skin scanner falls back to first custom file when default stem "
          "is missing",
          "[themes][lr2][settings]")
{
    QTemporaryDir tempDir;
    const auto themesRoot = makeThemesRoot(tempDir);
    const auto skinRoot = themesRoot / "MissingDefaultSkin";

    writeLr2SkinBytes(skinRoot / "cover" / "Default.png",
                      QByteArray("image", 5));
    writeLr2SkinBytes(skinRoot / "play7.lr2skin",
                      QByteArray("#INFORMATION,0,Missing Default,Tester\n"
                                 "#CUSTOMFILE,Cover,cover/*.png,Random\n"
                                 "#ENDOFHEADER\n"));

    const auto themes = resource_managers::scanThemes(themesRoot);

    const auto familyName = QStringLiteral("Missing Default (play7.lr2skin)");
    REQUIRE(themes.contains(familyName));

    const auto settingsData =
      themes[familyName].getScreens()[QStringLiteral("k7")].getSettingsData();
    const auto settings =
      QJsonDocument::fromJson(settingsData.toUtf8()).object();
    const auto items = settings[QStringLiteral("items")].toArray();
    REQUIRE(items.size() == 1);

    const auto item = items[0].toObject();
    CHECK(item[QStringLiteral("type")].toString() == QStringLiteral("file"));
    CHECK(item[QStringLiteral("default")].toString() ==
          QStringLiteral("Default.png"));
}

TEST_CASE("LR2 skin scanner matches custom file default stems case "
          "insensitively",
          "[themes][lr2][settings]")
{
    QTemporaryDir tempDir;
    const auto themesRoot = makeThemesRoot(tempDir);
    const auto skinRoot = themesRoot / "CaseInsensitiveDefaultSkin";

    writeLr2SkinBytes(skinRoot / "lane" / "dark.png", QByteArray("dark", 4));
    writeLr2SkinBytes(skinRoot / "lane" / "default.png",
                      QByteArray("default", 7));
    writeLr2SkinBytes(
      skinRoot / "play7.lr2skin",
      QByteArray("#INFORMATION,0,Case-insensitive Default,Tester\n"
                 "#CUSTOMFILE,Lane,lane/*.png,Default\n"
                 "#ENDOFHEADER\n"));

    const auto themes = resource_managers::scanThemes(themesRoot);

    const auto familyName =
      QStringLiteral("Case-insensitive Default (play7.lr2skin)");
    REQUIRE(themes.contains(familyName));

    const auto settingsData =
      themes[familyName].getScreens()[QStringLiteral("k7")].getSettingsData();
    const auto settings =
      QJsonDocument::fromJson(settingsData.toUtf8()).object();
    const auto items = settings[QStringLiteral("items")].toArray();
    REQUIRE(items.size() == 1);

    CHECK(items[0].toObject()[QStringLiteral("default")].toString() ==
          QStringLiteral("default.png"));
}

TEST_CASE("LR2 skin scanner keeps custom option and file ids distinct",
          "[themes][lr2][settings]")
{
    QTemporaryDir tempDir;
    const auto themesRoot = makeThemesRoot(tempDir);
    const auto skinRoot = themesRoot / "CollidingIdsSkin";

    writeLr2SkinBytes(skinRoot / "cover" / "LR2.png", QByteArray("image", 5));
    writeLr2SkinBytes(
      skinRoot / "play7.lr2skin",
      QByteArray("#INFORMATION,0,Colliding IDs,Tester\n"
                 "#CUSTOMOPTION,SUDDEN+ Lane(SUDDEN+ Lane),970,Default,"
                 "Customize\n"
                 "#CUSTOMFILE,SUDDEN Lane(SUDDEN Lane),cover/*.png,LR2\n"
                 "#ENDOFHEADER\n"));

    const auto themes = resource_managers::scanThemes(themesRoot);

    const auto familyName = QStringLiteral("Colliding IDs (play7.lr2skin)");
    REQUIRE(themes.contains(familyName));

    const auto settingsData =
      themes[familyName].getScreens()[QStringLiteral("k7")].getSettingsData();
    const auto settings =
      QJsonDocument::fromJson(settingsData.toUtf8()).object();
    const auto items = settings[QStringLiteral("items")].toArray();
    REQUIRE(items.size() == 2);

    const auto optionItem = items[0].toObject();
    CHECK(optionItem[QStringLiteral("type")].toString() ==
          QStringLiteral("choice"));
    CHECK(optionItem[QStringLiteral("id")].toString() ==
          QStringLiteral("opt_970"));
    CHECK(optionItem[QStringLiteral("default")].toString() ==
          QStringLiteral("Default"));

    const auto fileItem = items[1].toObject();
    CHECK(fileItem[QStringLiteral("type")].toString() ==
          QStringLiteral("file"));
    CHECK(fileItem[QStringLiteral("id")].toString() ==
          QStringLiteral("sudden_lane_sudden_lane"));
    CHECK(fileItem[QStringLiteral("default")].toString() ==
          QStringLiteral("LR2.png"));
}

TEST_CASE("LR2 screen discovery preserves roles and CSV paths", "[themes][lr2]")
{
    QTemporaryDir tempDir;
    const auto themesRoot = makeThemesRoot(tempDir);
    const auto skinRoot = themesRoot / "Legacy";
    struct Role
    {
        int type;
        QString key;
    };
    const Role roles[] = {
        { 0, "k7" },        { 1, "k5" },
        { 2, "k14" },       { 3, "k10" },
        { 5, "select" },    { 6, "decide" },
        { 7, "result" },    { 12, "k7battle" },
        { 13, "k5battle" }, { 15, "courseResult" },
    };
    for (const auto& role : roles) {
        writeLr2Skin(skinRoot / support::qStringToPath(role.key + ".lr2skin"),
                     role.type,
                     role.key);
    }
    const auto themes = resource_managers::scanThemes(themesRoot);
    for (const auto& role : roles) {
        INFO(role.key.toStdString());
        const auto familyName = role.key + " (" + role.key + ".lr2skin)";
        REQUIRE(themes.contains(familyName));
        const auto& screens = themes.constFind(familyName).value().getScreens();
        REQUIRE(screens.contains(role.key));
        const auto& screen = screens[role.key];
        CHECK(screen.getScript().isValid());
        CHECK_FALSE(screen.getScript().isEmpty());
        CHECK(screen.getCsvPath() ==
              support::pathToQString(std::filesystem::absolute(
                skinRoot / support::qStringToPath(role.key + ".lr2skin"))));
        CHECK(QJsonDocument::fromJson(screen.getSettingsData().toUtf8())["type"]
                .toInt() == role.type);
        for (const auto& alias : screens.asKeyValueRange()) {
            CHECK(alias.second.getScript() == screen.getScript());
            CHECK(alias.second.getCsvPath() == screen.getCsvPath());
        }
    }
}
