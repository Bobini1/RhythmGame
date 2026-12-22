#pragma once

#include "themes/AssetWatcher.h"
#include <qqmlintegration.h>

namespace qml {
// Watch only the file selected by this binding. An empty path releases it.
class FileWatch : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString path MEMBER path NOTIFY pathChanged FINAL)

  public:
    explicit FileWatch(QObject* parent = nullptr)
      : QObject(parent)
    {
        auto& watcher = themes::AssetWatcher::instance();
        connect(this, &FileWatch::pathChanged, this, [this, &watcher] {
            watcher.replace(this, { path });
            emit changed();
        });
        connect(&watcher,
                &themes::AssetWatcher::changed,
                this,
                [this](const QSet<QString>& paths) {
                    if (paths.contains(path)) {
                        emit changed();
                    }
                });
    }

  signals:
    void pathChanged();
    void changed();

  private:
    QString path;
};
} // namespace qml
