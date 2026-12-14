//
// Created by bobini on 27.11.23.
//

#ifndef THEMECONFIG_H
#define THEMECONFIG_H
#include "ThemeFamily.h"

#include <QVariantMap>

namespace themes {

class Themes final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap availableThemeFamilies READ getAvailableThemeFamilies
                 CONSTANT FINAL)

    QVariantMap themes;

  public:
    auto getAvailableThemeFamilies() const -> const QVariantMap&;

    explicit Themes(QMap<QString, ThemeFamily> initialThemes);
};

} // namespace themes

#endif // THEMECONFIG_H
