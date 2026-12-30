//
// Created by bobini on 20.11.23.
//

#ifndef SKIN_H
#define SKIN_H
#include "ThemeSettings.h"
#include <QMap>
#include <QUrl>

namespace themes {
class Screen
{
    Q_GADGET
    Q_PROPERTY(QUrl script READ getScript CONSTANT)
    Q_PROPERTY(QUrl settings READ getSettings CONSTANT)
    Q_PROPERTY(QString settingsData READ getSettingsData CONSTANT)
    Q_PROPERTY(
      QJsonObject settingsDefinition READ getSettingsDefinition CONSTANT)
    Q_PROPERTY(QUrl settingsScript READ getSettingsScript CONSTANT)
    Q_PROPERTY(bool aliased READ isAliased CONSTANT)
    Q_PROPERTY(QString csvPath READ getCsvPath CONSTANT)
    QUrl script;
    QUrl settings;
    ThemeSettings settingsData;
    QUrl settingsScript;
    bool aliased{};
    QString csvPath;

  public:
    bool operator==(const Screen&) const = default;
    Screen() = default; // necessary for Qt
    Screen(QUrl initialScript,
           QUrl initialSettings,
           ThemeSettings initialSettingsData,
           QUrl initialSettingsScript,
           bool initialAliased = false,
           QString initialCsvPath = {});
    auto getScript() const -> QUrl;
    auto getSettings() const -> QUrl;
    auto getSettingsData() const -> QString;
    auto getSettingsDefinition() const -> QJsonObject;
    auto getThemeSettings() const -> const ThemeSettings&;
    auto getSettingsScript() const -> QUrl;
    auto isAliased() const -> bool;
    auto getCsvPath() const -> QString;
};
class ThemeFamily
{
    Q_GADGET
    Q_PROPERTY(QString path READ getPath CONSTANT)
    Q_PROPERTY(QString displayName MEMBER displayName CONSTANT)
    Q_PROPERTY(QVariantMap screens READ getScreensVariant CONSTANT)
    Q_PROPERTY(QMap<QString, QUrl> translations READ getTranslations CONSTANT)

  public:
    QString displayName;
    auto getPath() const -> QString;
    auto getScreensVariant() const -> QVariantMap;
    auto getScreens() const -> const QMap<QString, Screen>&;
    bool operator==(const ThemeFamily&) const = default;
    ThemeFamily() = default; // necessary for Qt
    ThemeFamily(QString pathArg,
                QMap<QString, Screen> initialScreens,
                QMap<QString, QUrl> initialTranslations);
    auto getTranslations() const -> QMap<QString, QUrl>;

  private:
    QString path;
    QMap<QString, Screen> screens;
    QMap<QString, QUrl> translations;
};
} // namespace themes
#endif // SKIN_H
