//
// Created by bobini on 27.11.23.
//

#ifndef THEMECONFIG_H
#define THEMECONFIG_H
#include "ThemeFamily.h"

#include <QVariantMap>
#include <QSet>
#include <filesystem>

namespace themes {

class Themes final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap availableThemeFamilies READ getAvailableThemeFamilies
                 NOTIFY availableThemeFamiliesChanged FINAL)

    QVariantMap themes;
    QMap<QString, ThemeFamily> families;
    QSet<QString> dependencies;
    std::filesystem::path bundled;
    std::filesystem::path user;
    quint64 generation = 0;
    void rescan();

  public:
    auto getAvailableThemeFamilies() const -> const QVariantMap&;

    explicit Themes(QMap<QString, ThemeFamily> initialThemes);
    void watch(std::filesystem::path bundledRoot,
               std::filesystem::path userRoot,
               QSet<QString> paths);
    const QMap<QString, ThemeFamily>& catalog() const { return families; }
  signals:
    void availableThemeFamiliesChanged();
    void translationsChanged();
};

} // namespace themes

#endif // THEMECONFIG_H
