//
// Created by bobini on 29.11.23.
//

#ifndef CONFIGSERIALIZER_H
#define CONFIGSERIALIZER_H
#include "themes/ThemeFamily.h"

#include <QQmlPropertyMap>
#include <filesystem>
#include <QJsonObject>
#include <QThreadPool>
#include <mutex>
#include <optional>

namespace profiles {

auto
readJsonConfig(const std::filesystem::path& path) -> QJsonObject;
auto
writeJsonConfig(const std::filesystem::path& path,
                QJsonObject values,
                bool merge = false) -> QJsonObject;

// Keeps at most one pending snapshot per file while a write is in progress.
class ConfigWriter
{
    struct PendingWrite
    {
        QJsonObject values;
        bool merge{};
    };
    std::mutex mutex;
    QHash<QString, PendingWrite> pending;
    QHash<QString, QJsonObject> committed;
    QString activePath;
    bool running{};
    QThreadPool pool;

  public:
    ~ConfigWriter();
    void write(const std::filesystem::path& path,
               QJsonObject values,
               bool merge = false);
    auto isWriting(const std::filesystem::path& path) -> bool;
    auto readExternalChange(const QString& path) -> std::optional<QJsonObject>;
};

auto
themeSelections(const QQmlPropertyMap& object) -> QJsonObject;
void
applyThemeSelections(const QJsonObject& values,
                     QQmlPropertyMap& object,
                     const QMap<QString, themes::ThemeFamily>& themeFamilies);
auto
writeConfig(const std::filesystem::path& path, QQmlPropertyMap& object) -> void;
auto
readConfig(const std::filesystem::path& path,
           QQmlPropertyMap& object,
           const QMap<QString, themes::ThemeFamily>& themeFamilies) -> void;

} // namespace profiles

#endif // CONFIGSERIALIZER_H
