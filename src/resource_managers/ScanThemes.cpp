//
// Created by bobini on 25.11.23.
//

#include "ScanThemes.h"

#include "Languages.h"
#include "Vars.h"

#include "resource_managers/lr2_skin/Lr2ThemeScanner.h"
#include "support/PathToQString.h"
#include "support/QStringToPath.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QVariant>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <exception>
#include <utility>

namespace {
using Families = QMap<QString, qml_components::ThemeFamily>;
using Imports = QMap<QString, Families>;

void
scanFolder(const std::filesystem::path& themesFolder,
           Families& themeFamilies,
           Imports& imports)
{
    const QDir root(support::pathToQString(themesFolder));
    for (const auto& entry :
         std::filesystem::directory_iterator(themesFolder)) {
        if (!entry.is_directory()) {
            continue;
        }
        const auto& path = entry.path();
        auto configPath = path / "theme.json";
        if (!exists(configPath)) {
            const auto skins =
              resource_managers::lr2_skin::scanThemeDirectory(path);
            for (const auto& [key, skin] : skins.asKeyValueRange()) {
                // A user skin at the same relative location overrides the
                // bundled copy.
                imports[key].insert(root.relativeFilePath(skin.getPath()),
                                    skin);
            }
            continue;
        }

        auto file = QFile(configPath);
        try {
            if (!file.open(QIODevice::ReadOnly)) {
                continue;
            }
            const auto config = QJsonDocument::fromJson(file.readAll());
            const auto& scripts = config["scripts"];
            if (!scripts.isObject() || scripts.toObject().isEmpty()) {
                continue;
            }
            auto settings = config["settings"];
            if (!settings.isObject() || settings.toObject().isEmpty()) {
                settings = QJsonObject();
            }
            auto settingsScripts = config["settingsScripts"];
            if (!settingsScripts.isObject() ||
                settingsScripts.toObject().isEmpty()) {
                settingsScripts = QJsonObject();
            }

            auto themeMap = QMap<QString, qml_components::Screen>();
            auto scriptObj = scripts.toObject().toVariantMap();
            for (const auto& [key, value] : scriptObj.asKeyValueRange()) {
                auto settingsUrl =
                  settings.toObject().contains(key)
                    ? QUrl::fromLocalFile(support::pathToQString(
                        path / support::qStringToPath(
                                 settings.toObject()[key].toString())))
                    : QUrl("");
                auto settingsScriptUrl =
                  settingsScripts.toObject().contains(key)
                    ? QUrl::fromLocalFile(support::pathToQString(
                        path / support::qStringToPath(
                                 settingsScripts.toObject()[key].toString())))
                    : QUrl("");

                if (!settingsUrl.isEmpty()) {
                    resource_managers::validateThemeSettings(
                      path, support::qStringToPath(settingsUrl.toLocalFile()));
                }

                auto screen = qml_components::Screen{
                    QUrl::fromLocalFile(support::pathToQString(
                      path / support::qStringToPath(value.toString()))),
                    settingsUrl,
                    QString{},
                    settingsScriptUrl,
                };
                themeMap[key] = screen;
                auto aliasedScreen = qml_components::Screen{ screen.getScript(),
                                                             settingsUrl,
                                                             QString{},
                                                             settingsScriptUrl,
                                                             true };
                if (key == "k7" && !scriptObj.contains("k5")) {
                    themeMap["k5"] = aliasedScreen;
                }
                if (key == "k7battle" && !scriptObj.contains("k5battle")) {
                    themeMap["k5battle"] = aliasedScreen;
                }
                if (key == "k14" && !scriptObj.contains("k10")) {
                    themeMap["k10"] = aliasedScreen;
                }
            }

            auto translations = QMap<QString, QUrl>{};
            if (config["translations"].isObject()) {
                for (const auto& [language, translation] :
                     config["translations"]
                       .toObject()
                       .toVariantHash()
                       .asKeyValueRange()) {
                    const auto fileName = translation.toString();
                    const auto translationPath =
                      path / support::qStringToPath(fileName);
                    if (fileName.isEmpty() || exists(translationPath)) {
                        const auto canonicalLanguage =
                          resource_managers::Languages::canonicalLanguageTag(
                            language);
                        if (canonicalLanguage.isEmpty()) {
                            spdlog::warn(
                              "Ignoring invalid translation locale {} in "
                              "theme {}",
                              language.toStdString(),
                              path.string());
                            continue;
                        }
                        if (translations.contains(canonicalLanguage)) {
                            spdlog::warn(
                              "Translation locale {} is declared more than "
                              "once in theme {} after normalization",
                              canonicalLanguage.toStdString(),
                              path.string());
                        }
                        translations.insert(
                          canonicalLanguage,
                          fileName.isEmpty()
                            ? QUrl{}
                            : QUrl::fromLocalFile(
                                support::pathToQString(translationPath)));
                    } else {
                        spdlog::warn(
                          "Translation file {} does not exist for theme {}",
                          translationPath.string(),
                          path.string());
                    }
                }
            }
            auto themeName = support::pathToQString(path.filename());
            auto themeFamily = qml_components::ThemeFamily{
                support::pathToQString(path),
                std::move(themeMap),
                translations,
            };
            themeFamilies.insert(themeName, themeFamily);
        } catch (const std::exception& e) {
            spdlog::error(
              "Failed to load theme {}: {}", path.string(), e.what());
        }
    }
}

auto
directoryLabel(const Families& copies, const QString& path) -> QString
{
    for (int depth = 1;; ++depth) {
        const auto suffix = path.section('/', -depth);
        if (suffix == path ||
            std::ranges::none_of(copies.keys(), [&](const QString& other) {
                return other != path &&
                       (other == suffix || other.endsWith("/" + suffix));
            })) {
            return suffix;
        }
    }
}
} // namespace

auto
resource_managers::scanThemes(const std::filesystem::path& themesFolder,
                              const std::filesystem::path& userThemesFolder)
  -> Families
{
    Families families;
    Imports imports;
    scanFolder(themesFolder, families, imports);
    if (!userThemesFolder.empty())
        scanFolder(userThemesFolder, families, imports);

    // Preserve the old key for one copy, preferring the user's installation.
    // Sorting paths also makes the choice independent of directory iteration.
    const auto userRoot =
      QDir(support::pathToQString(userThemesFolder)).absolutePath() + "/";
    for (auto&& [name, copies] : imports.asKeyValueRange()) {
        auto preferred = copies.begin();
        if (!userThemesFolder.empty()) {
            const auto user =
              std::find_if(copies.begin(), copies.end(), [&](const auto& skin) {
                  return QDir::fromNativeSeparators(skin.getPath())
                    .startsWith(userRoot);
              });
            if (user != copies.end())
                preferred = user;
        }
        const bool reserved = families.contains(name);
        for (auto it = copies.begin(); it != copies.end(); ++it) {
            auto key = name;
            if (copies.size() > 1 || reserved) {
                const auto folder = directoryLabel(copies, it.key());
                it->displayName += " (" + folder + ")";
                if (it != preferred || reserved) {
                    // Profile settings are stored in files named after the key.
                    const auto base =
                      name + " [" + QString(folder).replace("/", " - ") + "]";
                    key = base;
                    for (int n = 2;
                         families.contains(key) || imports.contains(key);
                         ++n)
                        key = base + " " + QString::number(n);
                }
            }
            families.insert(key, *it);
        }
    }
    return families;
}

void
resource_managers::fillWithDefaults(
  QQmlPropertyMap& object,
  const QMap<QString, qml_components::ThemeFamily>& themes)
{
    for (const auto& [name, themeFamily] : themes.asKeyValueRange()) {
        for (const auto& [screen, path] :
             themeFamily.getScreens().asKeyValueRange()) {
            if (name == QStringLiteral("Default") || !object.contains(screen)) {
                object.insert(screen, name);
            }
        }
    }
    if (!object.contains("k5") && object.contains("k7")) {
        object.insert("k5", object.value("k7"));
    }
    if (!object.contains("k5battle") && object.contains("k7battle")) {
        object.insert("k5battle", object.value("k7battle"));
    }
    if (!object.contains("k14") && object.contains("k14battle")) {
        object.insert("k14", object.value("k14battle"));
    }
}
