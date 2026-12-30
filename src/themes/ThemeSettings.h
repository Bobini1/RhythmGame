#pragma once

#include <QJsonObject>
#include <QVariant>
#include <filesystem>
#include <memory>

namespace themes {
struct SettingRules;

// One validated definition per screen, shared by aliases and all profiles.
class ThemeSettings
{
  public:
    static auto fromFile(const std::filesystem::path& themePath,
                         const std::filesystem::path& settingsPath)
      -> ThemeSettings;
    static auto parse(const std::filesystem::path& themePath,
                      const QJsonObject& definition) -> ThemeSettings;
    auto definition() const -> QJsonObject;
    auto values(const std::filesystem::path& themePath,
                const QString& screen,
                const QJsonObject& saved,
                bool liveEdit) const -> QVariantHash;
    bool operator==(const ThemeSettings& other) const;

  private:
    QJsonObject document;
    std::shared_ptr<const SettingRules> rules;
};
} // namespace themes
