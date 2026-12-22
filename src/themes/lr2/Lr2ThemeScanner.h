#pragma once

#include "themes/ThemeFamily.h"

#include <QMap>
#include <QSet>
#include <filesystem>

namespace themes::lr2 {
auto
scanThemeDirectory(const std::filesystem::path& themeDirectory,
                   QSet<QString>* dependencies = nullptr)
  -> QMultiMap<QString, themes::ThemeFamily>;
}
