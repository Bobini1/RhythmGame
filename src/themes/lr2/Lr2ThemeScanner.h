#pragma once

#include "themes/ThemeFamily.h"

#include <QMap>
#include <filesystem>

namespace themes::lr2 {
auto
scanThemeDirectory(const std::filesystem::path& themeDirectory)
  -> QMultiMap<QString, themes::ThemeFamily>;
}
