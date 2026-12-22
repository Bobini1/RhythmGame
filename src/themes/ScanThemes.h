//
// Created by bobini on 25.11.23.
//

#ifndef SCANSKINS_H
#define SCANSKINS_H
#include "themes/ThemeFamily.h"

#include <QMap>
#include <QSet>
#include <QQmlPropertyMap>
#include <filesystem>

namespace themes {
auto
scanThemes(const std::filesystem::path& themesFolder,
           const std::filesystem::path& userThemesFolder = {},
           QSet<QString>* dependencies = nullptr)
  -> QMap<QString, themes::ThemeFamily>;
void
fillWithDefaults(QQmlPropertyMap& object,
                 const QMap<QString, themes::ThemeFamily>& themes);
} // namespace themes

#endif // SCANSKINS_H
