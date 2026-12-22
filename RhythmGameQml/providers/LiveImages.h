#pragma once

#include <QStringList>

class QQmlEngine;

namespace qml::providers {
void
enableLiveImages(QQmlEngine& engine,
                 const QStringList& themeRoots,
                 const QStringList& avatarRoots);
}
