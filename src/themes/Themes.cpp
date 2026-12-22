//
// Created by bobini on 27.11.23.
//

#include "Themes.h"
#include "AssetWatcher.h"
#include "ScanThemes.h"
#include <QDir>
#include <QTimer>
#include "support/PathToQString.h"
#include <QtConcurrentRun>

#include <utility>

namespace themes {
auto
Themes::getAvailableThemeFamilies() const -> const QVariantMap&
{
    return themes;
}
Themes::Themes(QMap<QString, ThemeFamily> initialThemes)
  : families(initialThemes)
{
    for (const auto& [key, value] : initialThemes.asKeyValueRange()) {
        this->themes.insert(key, QVariant::fromValue(value));
    }
}
void
Themes::watch(std::filesystem::path bundledRoot,
              std::filesystem::path userRoot,
              QSet<QString> paths)
{
    bundled = std::move(bundledRoot);
    user = std::move(userRoot);
    dependencies = std::move(paths);
    auto& watcher = AssetWatcher::instance();
    watcher.replace(this, dependencies);
    connect(&watcher,
            &AssetWatcher::changed,
            this,
            [this](const QSet<QString>& changed) {
                if (!dependencies.intersects(changed)) {
                    return;
                }
                bool translation = false;
                bool removed = false;
                for (const auto& file : changed) {
                    if (!dependencies.contains(file)) {
                        continue;
                    }
                    if (file.endsWith(".qm", Qt::CaseInsensitive)) {
                        translation |= QFileInfo::exists(file);
                    } else if (file.endsWith("/theme.json")) {
                        removed |= !QFileInfo::exists(file);
                    }
                }
                if (translation) {
                    emit translationsChanged();
                }
                if (!removed) {
                    rescan();
                    return;
                }
                const auto request = ++generation;
                QTimer::singleShot(400, this, [this, request] {
                    if (generation == request) {
                        rescan();
                    }
                });
            });
}

void
Themes::rescan()
{
    struct Scan
    {
        QMap<QString, ThemeFamily> found;
        QSet<QString> paths;
        QString error;
    };
    const auto request = ++generation;
    auto task = QtConcurrent::run([root = bundled, overrideRoot = user] {
        Scan result;
        try {
            result.found = scanThemes(root, overrideRoot, &result.paths);
        } catch (const std::exception& e) {
            result.error = QString::fromUtf8(e.what());
        }
        return result;
    });
    task.then(this, [this, request](Scan result) {
        if (request != generation) {
            return;
        }
        if (!result.error.isEmpty()) {
            qWarning() << "Could not rescan themes" << result.error;
            return;
        }
        // Keep the last working family through incomplete saves. A missing
        // manifest has already had an additional grace period for renames.
        QHash<QString, QString> legacyKeys;
        for (const auto& [key, family] :
             std::as_const(result.found).asKeyValueRange()) {
            const auto& screens = family.getScreens();
            if (!screens.isEmpty() && !screens.first().getCsvPath().isEmpty()) {
                legacyKeys.insert(screens.first().getCsvPath(), key);
            }
        }
        const auto userRoot =
          user.empty() ? QString{} : support::pathToQString(user) + "/";
        for (const auto& [key, previous] : families.asKeyValueRange()) {
            const auto screens = previous.getScreens();
            if (screens.isEmpty()) {
                continue;
            }
            const auto csv = screens.first().getCsvPath();
            const auto path = previous.getPath();
            const auto candidate = result.found.constFind(key);
            if (candidate != result.found.cend() &&
                (userRoot.isEmpty() || !path.startsWith(userRoot) ||
                 candidate->getPath().startsWith(userRoot))) {
                continue;
            }
            if (csv.isEmpty()) {
                if (QFileInfo::exists(path + "/theme.json")) {
                    result.found.insert(key, previous);
                    for (const auto& dep : std::as_const(dependencies)) {
                        if (dep.startsWith(path + "/")) {
                            result.paths.insert(dep);
                        }
                    }
                }
            } else {
                if (const auto current = legacyKeys.value(csv);
                    !current.isEmpty()) {
                    // A changed title must not strand the selected profile
                    // or its settings file under a generated key.
                    result.found.insert(key, result.found.take(current));
                } else if (QFileInfo::exists(csv) &&
                           result.paths.contains(csv)) {
                    result.found.insert(key, previous);
                }
            }
        }
        dependencies = std::move(result.paths);
        AssetWatcher::instance().replace(this, dependencies);
        if (!result.found.isEmpty() && result.found != families) {
            families = std::move(result.found);
            themes.clear();
            for (const auto& [key, family] : families.asKeyValueRange()) {
                themes.insert(key, QVariant::fromValue(family));
            }
            emit availableThemeFamiliesChanged();
            emit translationsChanged();
        }
    });
}
} // namespace themes
