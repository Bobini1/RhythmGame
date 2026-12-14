//
// Created by bobini on 27.11.23.
//

#include "Themes.h"

#include <utility>

namespace themes {
auto
Themes::getAvailableThemeFamilies() const -> const QVariantMap&
{
    return themes;
}
Themes::Themes(QMap<QString, ThemeFamily> initialThemes)
{
    for (const auto& [key, value] : initialThemes.asKeyValueRange()) {
        this->themes.insert(key, QVariant::fromValue(value));
    }
}
} // namespace themes