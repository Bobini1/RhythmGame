//
// Created by bobini on 29.11.23.
//

#include "SerializeConfig.h"

#include "support/PathToQString.h"
#include "support/QStringToPath.h"

#include <QJsonDocument>
#include <QFile>
#include <QSaveFile>
#include <QThread>
#include <QUuid>
#include <fmt/format.h>
#include <spdlog/spdlog.h>
#include <QJsonObject>
#include <utility>

namespace profiles {
namespace {
auto
readDocument(const std::filesystem::path& path) -> QJsonDocument
{
    QFile file(path);
    if (!file.exists()) {
        return QJsonDocument(QJsonObject{});
    }
    if (!file.open(QIODevice::ReadOnly)) {
        throw std::runtime_error(file.errorString().toStdString());
    }
    const auto contents = file.readAll();
    if (file.error() != QFile::NoError) {
        throw std::runtime_error(file.errorString().toStdString());
    }
    return QJsonDocument::fromJson(contents);
}
}

auto
readJsonConfig(const std::filesystem::path& path) -> QJsonObject
{
    const auto document = readDocument(path);
    if (!document.isObject()) {
        throw std::runtime_error("Invalid JSON configuration: " +
                                 path.string());
    }
    return document.object();
}

namespace {
// Theme documents group settings by screen. Treat each setting, including a
// structured layout value, as one edit. Omitted keys keep their live values.
void
applyEdits(QJsonObject& target,
           const QJsonObject& before,
           const QJsonObject& after,
           bool byScreen)
{
    for (auto it = after.begin(); it != after.end(); ++it) {
        const auto key = it.key();
        const auto old = before.value(key);
        if (old == it.value()) {
            continue;
        }
        if (byScreen) {
            auto values = target.value(key).toObject();
            applyEdits(values, old.toObject(), it.value().toObject(), false);
            target.insert(key, values);
        } else {
            target.insert(key, it.value());
        }
    }
}

auto
saveConfig(const std::filesystem::path& path,
           QJsonObject values,
           bool merge,
           const std::optional<QJsonObject>& lastSeen) -> QJsonObject
{
    const auto previous = readDocument(path);
    if (!previous.isObject()) {
        const auto filename = support::pathToQString(path);
        const auto backup = filename + ".invalid-" +
                            QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (!QFile::copy(filename, backup)) {
            throw std::runtime_error(
              "Could not preserve invalid configuration: " + path.string());
        }
        spdlog::warn("Saved invalid configuration to {}", backup.toStdString());
    } else if (merge) {
        auto merged = previous.object();
        for (auto it = values.begin(); it != values.end(); ++it) {
            merged[it.key()] = it.value();
        }
        values = std::move(merged);
    }
    // An editor can save between a UI change and its deferred write, before
    // the watch fires. Preserve those fields in the file but acknowledge
    // only the game's snapshot so the next notification still delivers them.
    const auto own = values;
    if (lastSeen && previous.isObject()) {
        applyEdits(values, *lastSeen, previous.object(), merge);
    }
    const auto contents = QJsonDocument(values).toJson();
    for (int attempt = 0;; ++attempt) {
        QSaveFile file(support::pathToQString(path));
        if (file.open(QIODevice::WriteOnly) &&
            file.write(contents) == contents.size()) {
            if (file.commit()) {
                return own;
            }
#ifdef Q_OS_WIN
            // A reader may briefly prevent an atomic replacement. Retry
            // the rename on the writer thread without blocking the UI.
            if (!QThread::isMainThread() && attempt < 5) {
                QThread::msleep(5U << attempt);
                continue;
            }
#endif
        }
        throw std::runtime_error("Could not save configuration " +
                                 path.string() + ": " +
                                 file.errorString().toStdString());
    }
}

} // namespace

auto
writeJsonConfig(const std::filesystem::path& path,
                QJsonObject values,
                bool merge) -> QJsonObject
{
    return saveConfig(path, std::move(values), merge, std::nullopt);
}

ConfigWriter::~ConfigWriter()
{
    pool.waitForDone();
}

void
ConfigWriter::write(const std::filesystem::path& path,
                    QJsonObject values,
                    bool merge)
{
    const auto lock = std::lock_guard(mutex);
    pending.insert(support::pathToQString(path), { std::move(values), merge });
    if (running) {
        return;
    }
    running = true;
    pool.start([this] {
        while (true) {
            QString filePath;
            PendingWrite write;
            std::optional<QJsonObject> lastSeen;
            {
                const auto localLock = std::lock_guard(mutex);
                if (pending.isEmpty()) {
                    activePath.clear();
                    running = false;
                    return;
                }
                auto first = pending.begin();
                filePath = first.key();
                activePath = filePath;
                write = std::move(first.value());
                pending.erase(first);
                if (const auto it = committed.constFind(filePath);
                    it != committed.cend()) {
                    lastSeen = it.value();
                }
            }
            try {
                auto saved = saveConfig(support::qStringToPath(filePath),
                                        std::move(write.values),
                                        write.merge,
                                        lastSeen);
                const auto localLock = std::lock_guard(mutex);
                committed.insert(filePath, std::move(saved));
            } catch (const std::exception& error) {
                spdlog::error("Failed to save {}: {}",
                              filePath.toStdString(),
                              error.what());
            }
        }
    });
}

auto
ConfigWriter::isWriting(const std::filesystem::path& path) -> bool
{
    const auto key = support::pathToQString(path);
    const auto lock = std::lock_guard(mutex);
    return activePath == key || pending.contains(key);
}

auto
ConfigWriter::readExternalChange(const QString& path)
  -> std::optional<QJsonObject>
{
    const auto values = readJsonConfig(support::qStringToPath(path));
    QJsonObject previous;
    {
        const auto lock = std::lock_guard(mutex);
        previous = std::exchange(committed[path], values);
    }
    if (previous == values) {
        return std::nullopt;
    }

    QJsonObject edits;
    applyEdits(edits, previous, values, path.endsWith("-vars.json"));
    return edits;
}

auto
themeSelections(const QQmlPropertyMap& object) -> QJsonObject
{
    QJsonObject values;
    for (const auto& key : object.keys()) {
        values.insert(key, QJsonValue::fromVariant(object.value(key)));
    }
    return values;
}

void
applyThemeSelections(const QJsonObject& values,
                     QQmlPropertyMap& object,
                     const QMap<QString, themes::ThemeFamily>& themeFamilies)
{
    // C++ insert updates bindings without emitting the QML-only valueChanged
    // signal that persists screen selections.
    for (auto it = values.begin(); it != values.end(); ++it) {
        const auto key = it.key();
        const auto name = it.value().toString();
        const auto family = themeFamilies.constFind(name);
        if (object.contains(key) && object.value(key) != name &&
            family != themeFamilies.cend() &&
            family->getScreens().contains(key)) {
            object.insert(key, name);
        }
    }
}

auto
writeConfig(const std::filesystem::path& path, QQmlPropertyMap& object) -> void
{
    writeJsonConfig(path, themeSelections(object));
}

auto
readConfig(const std::filesystem::path& path,
           QQmlPropertyMap& object,
           const QMap<QString, themes::ThemeFamily>& themeFamilies) -> void
{
    try {
        applyThemeSelections(readJsonConfig(path), object, themeFamilies);
    } catch (const std::exception& exception) {
        spdlog::error("{}", exception.what());
    }
}
} // namespace profiles
