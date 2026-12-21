#ifndef RHYTHMGAME_THEMEHOTRELOAD_H
#define RHYTHMGAME_THEMEHOTRELOAD_H

#include <QList>
#include <QUrl>

class QQmlEngine;

namespace themes {
void
enableHotReload(QQmlEngine& engine, QList<QUrl> themeRoots);
} // namespace themes

#endif
