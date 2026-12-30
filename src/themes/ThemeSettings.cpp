#include "ThemeSettings.h"

#include "platform/FileQuery.h"
#include "support/Exception.h"
#include "support/PathToQString.h"
#include "support/QStringToPath.h"
#include <QColor>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <format>
#include <limits>
#include <utility>
#include <spdlog/spdlog.h>

namespace themes {
struct SettingRules
{
    QVariantHash defaults;
    struct FileTypeProperty
    {
        QString path;
        QStringList filters;
    };
    QHash<QString, FileTypeProperty> fileTypeProperties;
    struct FontTypeProperty
    {
        QString path;
        bool monospaceOnly = false;
        bool tabularDigitsOnly = false;
    };
    QHash<QString, FontTypeProperty> fontTypeProperties;
    QHash<QString, QSet<QString>> choiceTypeProperties;
    QSet<QString> hiddenProperties;
    QSet<QString> colorProperties;
    QHash<QString, QPair<double, double>> ranges;
};

namespace {
auto
jsonValueToString(const QJsonValue& value) -> std::string
{
    return QJsonDocument(value.toObject()).toJson().toStdString();
}

auto
fileFilters(const QJsonObject& object) -> QStringList
{
    const auto filtersValue = object["filters"];
    if (filtersValue.isUndefined()) {
        return {};
    }
    if (!filtersValue.isArray()) {
        throw support::Exception(
          std::format("filters field of property of type file is not an array: "
                      "{}",
                      jsonValueToString(object)));
    }

    auto filters = QStringList{};
    for (const auto& filter : filtersValue.toArray()) {
        if (!filter.isString() || filter.toString().isEmpty()) {
            throw support::Exception(
              std::format("filters field of property of type file contains an "
                          "empty or non-string filter: {}",
                          jsonValueToString(object)));
        }
        filters.append(filter.toString());
    }
    return filters;
}

void
createFileProperty(SettingRules& rules,
                   const QJsonObject& object,
                   const std::filesystem::path& themePath)
{
    if (!object["path"].isString()) {
        throw support::Exception(
          std::format("path field of property of type file is undefined or not "
                      "a string: {}",
                      jsonValueToString(object)));
    }
    const auto stdPath = support::qStringToPath(object["path"].toString());
    if (!stdPath.is_relative()) {
        throw support::Exception(
          std::format("default field of property of type file is not a "
                      "relative path: {}",
                      jsonValueToString(object)));
    }
    if (object.contains("default") && !object["default"].isString()) {
        throw support::Exception(std::format(
          "default field of property of type file is not a string: {}",
          jsonValueToString(object)));
    }
    const auto filters = fileFilters(object);
    const auto id = object["id"].toString();
    rules.fileTypeProperties.insert(id, { object["path"].toString(), filters });
    const auto files = platform::FileQuery().getSelectableFilesForDirectory(
      support::pathToQString(themePath / stdPath), filters);
    if (object["default"].isString()) {
        const auto defaultPath =
          support::qStringToPath(object["default"].toString());
        if (!defaultPath.is_relative()) {
            throw support::Exception(
              std::format("default field of property of type file is not a "
                          "relative path: {}",
                          jsonValueToString(object)));
        }
        const auto defaultMatchesFilters =
          filters.isEmpty() ||
          files.contains(support::pathToQString(defaultPath),
                         Qt::CaseInsensitive);
        if (!exists(themePath / stdPath / defaultPath) ||
            !defaultMatchesFilters) {
            spdlog::debug("default file of property of type file does not "
                          "exist or does not match its filters, will pick the "
                          "first available matching file instead: {}",
                          jsonValueToString(object));
        } else {
            rules.defaults[id] = QVariant(support::pathToQString(defaultPath));
            return;
        }
    }
    if (!files.empty()) {
        rules.defaults[id] = QVariant(files.first());
    } else {
        spdlog::debug("No files found for property of type file: {}",
                      jsonValueToString(object));
        rules.defaults[id] = QVariant();
    }
}

auto
fontFileName(const QString& fontValue) -> QString
{
    if (fontValue.startsWith(QStringLiteral("file:"))) {
        return fontValue.sliced(5);
    }
    return {};
}

auto
fontValueIsSystemFont(const QString& fontValue) -> bool
{
    return fontValue.startsWith(QStringLiteral("system:")) &&
           fontValue.size() > 7;
}

auto
fontValueFileExists(const QString& fontValue,
                    const std::filesystem::path& themePath,
                    const std::filesystem::path& fontDirectory) -> bool
{
    if (fontDirectory.empty()) {
        return false;
    }
    const auto fileName = fontFileName(fontValue);
    if (fileName.isEmpty()) {
        return false;
    }
    const auto stdFileName = support::qStringToPath(fileName);
    return stdFileName.is_relative() &&
           exists(themePath / fontDirectory / stdFileName);
}

auto
fontValueIsValid(const QVariant& value,
                 const std::filesystem::path& themePath,
                 const QString& fontPath,
                 const bool monospaceOnly,
                 const bool tabularDigitsOnly) -> bool
{
    if (value.typeId() != QMetaType::QString) {
        return false;
    }
    const auto fontValue = value.toString();
    if (fontValueIsSystemFont(fontValue)) {
        if (!monospaceOnly && !tabularDigitsOnly) {
            return true;
        }
        return platform::FileQuery()
          .getSystemFontFamilies(monospaceOnly, tabularDigitsOnly)
          .contains(fontValue.sliced(7));
    }
    if (!fontValueFileExists(
          fontValue, themePath, support::qStringToPath(fontPath))) {
        return false;
    }
    return (!monospaceOnly && !tabularDigitsOnly) ||
           platform::FileQuery()
             .getSelectableFontFilesForDirectory(
               support::pathToQString(themePath /
                                      support::qStringToPath(fontPath)),
               monospaceOnly,
               tabularDigitsOnly)
             .contains(fontFileName(fontValue));
}

auto
defaultSystemFontValue(const bool monospaceOnly, const bool tabularDigitsOnly)
  -> QVariant
{
    const auto family = platform::FileQuery().getDefaultSystemFontFamily(
      monospaceOnly, tabularDigitsOnly);
    if (family.isEmpty()) {
        return {};
    }
    return QStringLiteral("system:") + family;
}

void
createFontProperty(QHash<QString, QVariant>& screenVars,
                   const QJsonObject& object,
                   const std::filesystem::path& themePath)
{
    if (object.contains("path") && !object["path"].isString()) {
        throw support::Exception(
          std::format("path field of property of type font is not a string: {}",
                      jsonValueToString(object)));
    }
    const auto fontPath = object["path"].toString();
    const auto stdPath = support::qStringToPath(fontPath);
    if (!fontPath.isEmpty() && !stdPath.is_relative()) {
        throw support::Exception(
          std::format("path field of property of type font is not a relative "
                      "path: {}",
                      jsonValueToString(object)));
    }
    if (object.contains("default") && !object["default"].isString()) {
        throw support::Exception(std::format(
          "default field of property of type font is not a string: {}",
          jsonValueToString(object)));
    }
    if (object.contains("monospaceOnly") && !object["monospaceOnly"].isBool()) {
        throw support::Exception(std::format(
          "monospaceOnly field of property of type font is not a boolean: {}",
          jsonValueToString(object)));
    }
    if (object.contains("tabularDigitsOnly") &&
        !object["tabularDigitsOnly"].isBool()) {
        throw support::Exception(std::format(
          "tabularDigitsOnly field of property of type font is not a boolean: "
          "{}",
          jsonValueToString(object)));
    }
    const auto monospaceOnly = object["monospaceOnly"].toBool(false);
    const auto tabularDigitsOnly = object["tabularDigitsOnly"].toBool(false);
    if (!object.contains("default")) {
        screenVars[object["id"].toString()] =
          defaultSystemFontValue(monospaceOnly, tabularDigitsOnly);
        return;
    }
    if (object["default"].isString()) {
        const auto defaultValue = object["default"].toString();
        if (fontValueIsValid(defaultValue,
                             themePath,
                             fontPath,
                             monospaceOnly,
                             tabularDigitsOnly)) {
            screenVars[object["id"].toString()] = QVariant(defaultValue);
            return;
        }
        spdlog::debug(
          "default value of property of type font is not a known bundled font "
          "or system font, will pick the first theme font available instead: "
          "{}",
          jsonValueToString(object));
    }
    if (!fontPath.isEmpty()) {
        if (const auto files =
              platform::FileQuery().getSelectableFontFilesForDirectory(
                support::pathToQString(themePath / stdPath),
                monospaceOnly,
                tabularDigitsOnly);
            !files.empty()) {
            screenVars[object["id"].toString()] =
              QVariant(QStringLiteral("file:") + files.first());
            return;
        }
    }
    if (const auto fallback =
          defaultSystemFontValue(monospaceOnly, tabularDigitsOnly);
        fallback.isValid()) {
        screenVars[object["id"].toString()] = fallback;
    } else {
        spdlog::debug("No matching fonts found for property of type "
                      "font with constraints: {}",
                      jsonValueToString(object));
        screenVars[object["id"].toString()] = QVariant();
    }
}

void
createColorProperty(QHash<QString, QVariant>& screenVars,
                    const QJsonObject& object)
{
    if (!object["default"].isString()) {
        throw support::Exception(
          std::format("default field of property of type color is undefined or "
                      "not a string: {}",
                      jsonValueToString(object)));
    }
    if (!QColor::isValidColorName(object["default"].toString())) {
        throw support::Exception(
          std::format("default field of property of type color is not a valid "
                      "color name: {}",
                      jsonValueToString(object)));
    }
    screenVars[object["id"].toString()] = object["default"].toString();
}

auto
choiceValues(const QJsonObject& object) -> QSet<QString>
{
    if (!object["default"].isString()) {
        throw support::Exception(std::format(
          "default field of property of type choice is undefined or "
          "not a string: {}",
          jsonValueToString(object)));
    }
    if (!object["choices"].isArray()) {
        throw support::Exception(std::format(
          "choices field of property of type choice is undefined or "
          "not an array: {}",
          jsonValueToString(object)));
    }
    QSet<QString> values;
    for (const auto& choice : object["choices"].toArray()) {
        if (!choice.isObject()) {
            throw support::Exception(std::format("a choice of property of type "
                                                 "choice is not an object: {}",
                                                 jsonValueToString(choice)));
        }
        if (!choice.toObject()["value"].isString()) {
            throw support::Exception(
              std::format("a choice of property of type choice has no value "
                          "(or not a string): {}",
                          jsonValueToString(choice)));
        }
        if (!choice.toObject()["name"].isObject()) {
            throw support::Exception(
              std::format("a choice of property of type choice has no name "
                          "(or not an object): {}",
                          jsonValueToString(choice)));
        }
        values.insert(choice.toObject()["value"].toString());
        for (const auto& value : choice.toObject()["name"].toObject()) {
            if (!value.isString()) {
                throw support::Exception(std::format(
                  "a choice name of property of type choice is not a "
                  "string: {}",
                  jsonValueToString(choice)));
            }
        }
    }
    if (values.isEmpty()) {
        throw support::Exception(
          std::format("choices field of property of type choice is empty: {}",
                      jsonValueToString(object)));
    }
    if (!values.contains(object["default"].toString())) {
        throw support::Exception(
          std::format("default field of property of type choice is not one "
                      "of the choices: "
                      "{}",
                      jsonValueToString(object)));
    }
    return values;
}

void
createStringProperty(QHash<QString, QVariant>& screenVars,
                     const QJsonObject& object)
{
    if (!object["default"].isString()) {
        throw support::Exception(std::format(
          "default field of property of type string is undefined or "
          "not a string: {}",
          jsonValueToString(object)));
    }
    screenVars[object["id"].toString()] = object["default"].toString();
}

void
createRangeProperty(QHash<QString, QVariant>& screenVars,
                    const QJsonObject& object)
{
    if (!object["default"].isDouble()) {
        throw support::Exception(
          std::format("default field of property of type range is undefined or "
                      "not a number: {}",
                      jsonValueToString(object)));
    }
    if (object.contains("min") && !object["min"].isDouble()) {
        throw support::Exception(
          std::format("min field of property of type range is "
                      "not a number: {}",
                      jsonValueToString(object)));
    }
    if (object.contains("max") && !object["max"].isDouble()) {
        throw support::Exception(
          std::format("max field of property of type range is "
                      "not a number: {}",
                      jsonValueToString(object)));
    }
    screenVars[object["id"].toString()] = object["default"].toDouble();
}

void
createBooleanProperty(QHash<QString, QVariant>& screenVars,
                      const QJsonObject& object)
{
    if (!object["default"].isBool()) {
        throw support::Exception(
          std::format("default field of property of type boolean is undefined "
                      "or not a boolean: {}",
                      jsonValueToString(object)));
    }
    screenVars[object["id"].toString()] = object["default"].toBool();
}

void
createHiddenProperty(QHash<QString, QVariant>& screenVars,
                     const QJsonObject& object,
                     int level)
{
    if (level != 0) {
        throw support::Exception(
          std::format("Hidden properties are not allowed in groups: {}",
                      jsonValueToString(object)));
    }
    screenVars[object["id"].toString()] =
      object["default"].isUndefined() ? QJsonValue::Null : object["default"];
}

void
createProperty(SettingRules& result,
               const std::filesystem::path& themePath,
               const QJsonObject& object,
               const int level)
{
    if (!object["id"].isString()) {
        throw support::Exception(
          std::format("Property has no id (or not a string): {}",
                      jsonValueToString(object)));
    }
    if (!object["type"].isString()) {
        throw support::Exception(
          std::format("Property has no type (or not a string): {}",
                      jsonValueToString(object)));
    }
    if (!object["name"].isObject()) {
        throw support::Exception(
          std::format("Property has no name (or not an object): {}",
                      jsonValueToString(object)));
    }
    if (!object["description"].isUndefined() &&
        !object["description"].isObject()) {
        throw support::Exception(
          std::format("Property has no description (or not an object): {}",
                      jsonValueToString(object)));
    }
    const auto id = object["id"].toString();
    const auto type = object["type"].toString();
    if (type == "file") {
        createFileProperty(result, object, themePath);
    } else if (type == "font") {
        createFontProperty(result.defaults, object, themePath);
        result.fontTypeProperties.insert(
          id,
          { object["path"].toString(),
            object["monospaceOnly"].toBool(false),
            object["tabularDigitsOnly"].toBool(false) });
    } else if (type == "color") {
        createColorProperty(result.defaults, object);
        result.colorProperties.insert(id);
    } else if (type == "choice") {
        result.defaults[id] = object["default"].toVariant();
        result.choiceTypeProperties.insert(id, choiceValues(object));
    } else if (type == "string") {
        createStringProperty(result.defaults, object);
    } else if (type == "range") {
        createRangeProperty(result.defaults, object);
        result.ranges.insert(
          id,
          { object["min"].toDouble(std::numeric_limits<double>::lowest()),
            object["max"].toDouble(std::numeric_limits<double>::max()) });
    } else if (type == "boolean" || type == "checkbox") {
        createBooleanProperty(result.defaults, object);
    } else if (type == "hidden") {
        createHiddenProperty(result.defaults, object, level);
        result.hiddenProperties.insert(id);
    } else {
        throw support::Exception(std::format("Property has unknown type: {}",
                                             jsonValueToString(object)));
    }
}

void
populateScreenVarsRecursive( // NOLINT(*-no-recursion)
  SettingRules& screenVars,
  const std::filesystem::path& themePath,
  const QJsonArray& array,
  const int level = 0)
{
    for (const auto& property : array) {
        const auto object = property.toObject();
        if (!object["type"].isString()) {
            throw support::Exception(
              std::format("Property has no type (or not a string): {}",
                          jsonValueToString(object)));
        }
        if (object["type"] == "group") {
            if (!object["items"].isArray() ||
                object["items"].toArray().empty()) {
                throw support::Exception(
                  std::format("Property group has no items (or items is "
                              "not an array): {}",
                              jsonValueToString(object)));
            }
            populateScreenVarsRecursive(
              screenVars, themePath, object["items"].toArray(), level + 1);
        } else {
            createProperty(screenVars, themePath, object, level);
        }
    }
}

} // namespace

auto
ThemeSettings::parse(const std::filesystem::path& themePath,
                     const QJsonObject& definition) -> ThemeSettings
{
    if (!definition["items"].isArray()) {
        throw support::Exception("Settings object has no items array");
    }
    auto parsed = std::make_shared<SettingRules>();
    populateScreenVarsRecursive(
      *parsed, themePath, definition["items"].toArray());
    ThemeSettings result;
    result.document = definition;
    result.rules = std::move(parsed);
    return result;
}

auto
ThemeSettings::fromFile(const std::filesystem::path& themePath,
                        const std::filesystem::path& settingsPath)
  -> ThemeSettings
{
    QFile file(settingsPath);
    if (!file.open(QIODevice::ReadOnly)) {
        throw support::Exception("Could not read settings: " +
                                 settingsPath.string());
    }
    const auto contents = file.readAll();
    const auto document = QJsonDocument::fromJson(contents);
    if (!document.isObject()) {
        throw support::Exception("Settings file is not an object: " +
                                 settingsPath.string());
    }
    return parse(themePath, document.object());
}

auto
ThemeSettings::definition() const -> QJsonObject
{
    return document;
}

bool
ThemeSettings::operator==(const ThemeSettings& other) const
{
    return rules == other.rules ||
           (rules && other.rules && document == other.document &&
            rules->defaults == other.rules->defaults);
}

auto
ThemeSettings::values(const std::filesystem::path& themePath,
                      const QString& screen,
                      const QJsonObject& saved,
                      bool liveEdit) const -> QVariantHash
{
    static const SettingRules empty;
    const auto& schema = rules ? *rules : empty;
    auto result = schema.defaults;
    for (const auto& [key, value] : saved.toVariantHash().asKeyValueRange()) {
        if (liveEdit && !result.contains(key) &&
            !key.startsWith("arenaOverlay")) {
            continue;
        }
        if (const auto file = schema.fileTypeProperties.constFind(key);
            file != schema.fileTypeProperties.cend()) {
            if (value.typeId() != QMetaType::QString ||
                value.toString().isEmpty()) {
                continue;
            }
            const auto& fileProperty = *file;
            const auto selectableFiles =
              platform::FileQuery().getSelectableFilesForDirectory(
                support::pathToQString(
                  themePath / support::qStringToPath(fileProperty.path)),
                fileProperty.filters);
            if (exists(themePath / support::qStringToPath(fileProperty.path) /
                       support::qStringToPath(value.toString())) &&
                (fileProperty.filters.isEmpty() ||
                 selectableFiles.contains(value.toString(),
                                          Qt::CaseInsensitive))) {
                result[key] = value;
            } else {
                spdlog::debug(
                  "The saved file property {} of screen {} of theme {} "
                  "({}) does not point to an existing file matching its "
                  "filters, will use the default instead ({}).",
                  key.toStdString(),
                  screen.toStdString(),
                  themePath.string(),
                  (themePath / support::qStringToPath(fileProperty.path) /
                   support::qStringToPath(value.toString()))
                    .string(),
                  result[key].toString().toStdString());
            }
        } else if (schema.choiceTypeProperties.contains(key)) {
            if (value.typeId() == QMetaType::QString &&
                schema.choiceTypeProperties[key].contains(value.toString())) {
                result[key] = value;
            } else {
                spdlog::debug(
                  "The saved choice property {} of screen {} of theme {} "
                  "is not one of the available choices, will use the "
                  "default instead ({}).",
                  key.toStdString(),
                  screen.toStdString(),
                  themePath.string(),
                  result[key].toString().toStdString());
            }
        } else if (const auto font = schema.fontTypeProperties.constFind(key);
                   font != schema.fontTypeProperties.cend()) {
            const auto& property = *font;
            if (fontValueIsValid(value,
                                 themePath,
                                 property.path,
                                 property.monospaceOnly,
                                 property.tabularDigitsOnly)) {
                result[key] = value;
            } else {
                spdlog::debug(
                  "The saved font property {} of screen {} of theme {} "
                  "is not a valid theme font or system font, will use the "
                  "default instead ({}).",
                  key.toStdString(),
                  screen.toStdString(),
                  themePath.string(),
                  result[key].toString().toStdString());
            }
        } else if (schema.colorProperties.contains(key)) {
            if (QColor::isValidColorName(value.toString())) {
                result[key] = value;
            }
        } else if (liveEdit && schema.ranges.contains(key)) {
            const auto bounds = schema.ranges.value(key);
            bool ok = false;
            const auto number = value.toDouble(&ok);
            if (ok && number >= bounds.first && number <= bounds.second) {
                result[key] = number;
            }
        } else if (!liveEdit || !result.contains(key) ||
                   schema.hiddenProperties.contains(key) ||
                   result.value(key).typeId() == value.typeId() ||
                   (result.value(key).typeId() == QMetaType::Double &&
                    value.typeId() == QMetaType::LongLong)) {
            result[key] = value;
        }
    }
    return result;
}
} // namespace themes
