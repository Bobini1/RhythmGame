//
// Created by bobini on 20.11.23.
//

#include "ThemeFamily.h"

#include <QJsonDocument>
#include <utility>
#include <QVariant>
#include <QUrl>
namespace themes {
auto
ThemeFamily::getPath() const -> QString
{
    return path;
}
auto
ThemeFamily::getScreensVariant() const -> QVariantMap
{
    auto ret = QVariantMap{};
    for (const auto& [key, value] : screens.asKeyValueRange()) {
        ret.insert(key, QVariant::fromValue(value));
    }
    return ret;
}
auto
ThemeFamily::getScreens() const -> const QMap<QString, Screen>&
{
    return screens;
}
ThemeFamily::ThemeFamily(QString pathArg,
                         QMap<QString, Screen> initialScreens,
                         QMap<QString, QUrl> initialTranslations)
  : path(std::move(pathArg))
  , screens(std::move(initialScreens))
  , translations(std::move(initialTranslations))
{
}
Screen::Screen(QUrl initialScript,
               QUrl initialSettings,
               ThemeSettings initialSettingsData,
               QUrl initialSettingsScript,
               bool initialAliased,
               QString initialCsvPath)
  : script(std::move(initialScript))
  , settings(std::move(initialSettings))
  , settingsData(std::move(initialSettingsData))
  , settingsScript(std::move(initialSettingsScript))
  , aliased(initialAliased)
  , csvPath(std::move(initialCsvPath))
{
}
auto
Screen::getScript() const -> QUrl
{
    return script;
}
auto
Screen::getSettings() const -> QUrl
{
    return settings;
}
auto
Screen::getSettingsData() const -> QString
{
    // Keep the string property for external themes using the original API.
    const auto definition = getSettingsDefinition();
    return definition.isEmpty()
             ? QString{}
             : QString::fromUtf8(
                 QJsonDocument(definition).toJson(QJsonDocument::Compact));
}
auto
Screen::getSettingsDefinition() const -> QJsonObject
{
    return settingsData.definition();
}
auto
Screen::getThemeSettings() const -> const ThemeSettings&
{
    return settingsData;
}
auto
Screen::getSettingsScript() const -> QUrl
{
    return settingsScript;
}
auto
Screen::isAliased() const -> bool
{
    return aliased;
}
auto
Screen::getCsvPath() const -> QString
{
    return csvPath;
}
auto
ThemeFamily::getTranslations() const -> QMap<QString, QUrl>
{
    return translations;
}
} // namespace themes
