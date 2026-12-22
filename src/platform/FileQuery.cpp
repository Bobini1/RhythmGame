//
// Created by PC on 08/10/2023.
//

#include "FileQuery.h"
#include "themes/AssetWatcher.h"

#include "library/SongAssetStore.h"
#include "support/PathToQString.h"
#include "support/QStringToPath.h"
#include <QDesktopServices>
#include <QCache>
#include <QDateTime>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QRegularExpression>
#include <QSettings>
#include <QStringList>
#include <QUrl>
#include <QStringDecoder>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iconv.h>
#include <limits>
#include <spdlog/spdlog.h>
#include <vector>
namespace {

auto
fileNameStartsWithDot(const std::filesystem::path& path) -> bool
{
    const auto filename = path.filename();
    if (filename.empty()) {
        return false;
    }

    const auto& native = filename.native();
    return !native.empty() &&
           native.front() ==
             static_cast<std::filesystem::path::value_type>('.');
}

auto
fileNameMatchesFilters(const QString& fileName, const QStringList& filters)
  -> bool
{
    if (filters.isEmpty()) {
        return true;
    }

    return std::ranges::any_of(filters, [&fileName](const QString& filter) {
        const auto expression = QRegularExpression(
          QRegularExpression::wildcardToRegularExpression(filter),
          QRegularExpression::CaseInsensitiveOption);
        return expression.isValid() && expression.match(fileName).hasMatch();
    });
}

auto
getSelectableFilesForDirectory(const std::filesystem::path& path,
                               const QStringList& filters = {})
  -> QList<QString>
{
    auto files = QList<QString>{};
    std::error_code ec;
    if (!std::filesystem::is_directory(path, ec)) {
        return files;
    }

    for (auto iterator = std::filesystem::directory_iterator(path, ec);
         iterator != std::filesystem::directory_iterator{};
         iterator.increment(ec)) {
        if (ec) {
            break;
        }
        const auto& file = *iterator;
        if (!file.is_regular_file() && !file.is_directory()) {
            continue;
        }
        if (file.path().extension() == ".ini") {
            continue;
        }
        if (fileNameStartsWithDot(file.path())) {
            continue;
        }
        const auto fileName = support::pathToQString(file.path().filename());
        if (fileNameMatchesFilters(fileName, filters)) {
            files.push_back(fileName);
        }
    }
    return files;
}

auto
fontFamilyHasTabularDigits(const QString& family) -> bool
{
    auto font = QFont(family);
    font.setPixelSize(32);
    font.setFeature(QFont::Tag("tnum"), 1);
    const auto metrics = QFontMetricsF(font);

    auto minAdvance = std::numeric_limits<qreal>::max();
    auto maxAdvance = qreal{ 0 };
    for (auto digit = QChar{ u'0' }; digit <= QChar{ u'9' };
         digit = QChar(digit.unicode() + 1)) {
        const auto advance = metrics.horizontalAdvance(QString(digit));
        minAdvance = std::min(minAdvance, advance);
        maxAdvance = std::max(maxAdvance, advance);
    }
    return std::abs(maxAdvance - minAdvance) < 0.01;
}

auto
fontFamilyMatchesConstraints(const QString& family,
                             const bool fixedPitchOnly,
                             const bool tabularDigitsOnly) -> bool
{
    if (fixedPitchOnly && !QFontDatabase::isFixedPitch(family)) {
        return false;
    }
    return !tabularDigitsOnly || fontFamilyHasTabularDigits(family);
}

auto
fontFileMatchesConstraints(const std::filesystem::path& path,
                           const bool fixedPitchOnly,
                           const bool tabularDigitsOnly) -> bool
{
    // The same bundled faces are validated for multiple screens and profiles.
    // Cache the checks, not the temporary application font registrations.
    struct Check
    {
        QDateTime modified;
        qint64 size;
        bool matches;
    };
    using Key = std::pair<QString, std::pair<bool, bool>>;
    static thread_local QCache<Key, Check> checks(256);
    const QFileInfo file(support::pathToQString(path));
    const Key key{ file.absoluteFilePath(),
                   { fixedPitchOnly, tabularDigitsOnly } };
    const auto modified = file.lastModified();
    const auto size = file.size();
    const auto* check = checks.object(key);
    if (check != nullptr && check->modified == modified &&
        check->size == size) {
        return check->matches;
    }
    const auto fontId = QFontDatabase::addApplicationFont(file.filePath());
    if (fontId < 0) {
        return false;
    }
    const auto families = QFontDatabase::applicationFontFamilies(fontId);
    const auto matches = std::ranges::any_of(
      families, [fixedPitchOnly, tabularDigitsOnly](const QString& family) {
          return fontFamilyMatchesConstraints(
            family, fixedPitchOnly, tabularDigitsOnly);
      });
    QFontDatabase::removeApplicationFont(fontId);
    checks.insert(key, new Check{ modified, size, matches });
    return matches;
}

auto
getSelectableFontFilesForDirectory(const std::filesystem::path& path,
                                   const bool fixedPitchOnly,
                                   const bool tabularDigitsOnly)
  -> QList<QString>
{
    auto files = getSelectableFilesForDirectory(path);
    if (!fixedPitchOnly && !tabularDigitsOnly) {
        return files;
    }

    auto matchingFiles = QList<QString>{};
    for (const auto& file : files) {
        if (fontFileMatchesConstraints(path / support::qStringToPath(file),
                                       fixedPitchOnly,
                                       tabularDigitsOnly)) {
            matchingFiles.push_back(file);
        }
    }
    return matchingFiles;
}

auto
getSystemFontFamilies(const bool fixedPitchOnly, const bool tabularDigitsOnly)
  -> QList<QString>
{
    auto families = QFontDatabase::families();
    families.erase(
      std::ranges::remove_if(
        families,
        [fixedPitchOnly, tabularDigitsOnly](const QString& family) {
            if (QFontDatabase::isPrivateFamily(family)) {
                return true;
            }
            return !fontFamilyMatchesConstraints(
              family, fixedPitchOnly, tabularDigitsOnly);
        })
        .begin(),
      families.end());
    return families;
}

auto
getDefaultSystemFontFamily(const bool fixedPitchOnly,
                           const bool tabularDigitsOnly) -> QString
{
    auto defaultFamily =
      QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
    if (!defaultFamily.isEmpty() &&
        fontFamilyMatchesConstraints(
          defaultFamily, fixedPitchOnly, tabularDigitsOnly)) {
        return defaultFamily;
    }

    const auto families =
      getSystemFontFamilies(fixedPitchOnly, tabularDigitsOnly);
    if (!families.empty()) {
        return families.first();
    }
    return {};
}

auto
decodeTextFile(const QByteArray& data, const QString& encoding) -> QString
{
    const auto startsWithBytes = [&data](QByteArrayView prefix) {
        return data.size() >= prefix.size() &&
               QByteArrayView(data.constData(), prefix.size()) == prefix;
    };
    const auto decode = [](QStringConverter::Encoding newEncoding,
                           QByteArrayView bytes) -> QString {
        QStringDecoder decoder(newEncoding);
        return decoder.decode(bytes);
    };

    if (startsWithBytes(QByteArrayView("\xEF\xBB\xBF", 3))) {
        return decode(QStringConverter::Utf8, data.sliced(3));
    }
    if (startsWithBytes(QByteArrayView("\x00\x00\xFE\xFF", 4))) {
        return decode(QStringConverter::Utf32BE, data.sliced(4));
    }
    if (startsWithBytes(QByteArrayView("\xFF\xFE\x00\x00", 4))) {
        return decode(QStringConverter::Utf32LE, data.sliced(4));
    }
    if (startsWithBytes(QByteArrayView("\xFE\xFF", 2))) {
        return decode(QStringConverter::Utf16BE, data.sliced(2));
    }
    if (startsWithBytes(QByteArrayView("\xFF\xFE", 2))) {
        return decode(QStringConverter::Utf16LE, data.sliced(2));
    }

    if (encoding.compare("CP932", Qt::CaseInsensitive) != 0) {
        QStringDecoder decoder(encoding.toUtf8().constData());
        if (!decoder.isValid()) {
            spdlog::warn("Unsupported text encoding: {}",
                         encoding.toStdString());
            return {};
        }
        return decoder.decode(data);
    }
    // LR2-era text files commonly omit a BOM and use Japanese Windows CP932.
    // Do not auto-detect UTF-8 for these files; ASCII survives unchanged.
    for (const auto* localEncoding : { "CP932",
                                       "windows-31j",
                                       "Shift-JIS",
                                       "Shift_JIS",
                                       "SJIS",
                                       "MS_Kanji" }) {
        QStringDecoder decoder(localEncoding);
        if (!decoder.isValid()) {
            continue;
        }
        const auto decoded = decoder.decode(data);
        if (!decoder.hasError()) {
            return decoded;
        }
    }

    const auto invalidIconv =
      // iconv_open specifies (iconv_t)-1 as its error sentinel.
      // NOLINTNEXTLINE(performance-no-int-to-ptr)
      reinterpret_cast<iconv_t>(static_cast<std::intptr_t>(-1));
    for (const auto* localEncoding :
         { "CP932", "Windows-31J", "SHIFT_JIS", "Shift-JIS" }) {
        iconv_t cd = iconv_open("UTF-8", localEncoding);
        if (cd == invalidIconv) {
            continue;
        }

        auto* srcPtr = const_cast<char*>(data.constData());
        auto srcLeft = static_cast<size_t>(data.size());
        const auto dstSize = static_cast<size_t>(data.size()) * 4 + 4;
        std::vector<char> dstBuf(dstSize);
        auto* dstPtr = dstBuf.data();
        auto dstLeft = dstSize;

        const auto result = iconv(cd, &srcPtr, &srcLeft, &dstPtr, &dstLeft);
        iconv_close(cd);
        if (result != static_cast<size_t>(-1)) {
            return QString::fromUtf8(dstBuf.data(),
                                     static_cast<qsizetype>(dstSize - dstLeft));
        }
    }

    return QString::fromLatin1(data);
}

auto
localPathFromUserPath(const QString& path) -> QString
{
    const auto url = QUrl(path);
    if (url.isLocalFile()) {
        return url.toLocalFile();
    }
    return path;
}
} // namespace

namespace platform {
FileQuery::FileQuery(library::SongAssetStore* initialAssetStore,
                     QObject* parent)
  : QObject(parent)
  , assetStore(initialAssetStore)
{
}

DirectoryListing::DirectoryListing(const QString& path,
                                   std::function<QStringList()> query,
                                   QObject* parent)
  : QObject(parent)
  , entries(query())
{
    auto& watcher = themes::AssetWatcher::instance();
    watcher.watch(this, path);
    connect(
      &watcher,
      &themes::AssetWatcher::changed,
      this,
      [this, path, query = std::move(query)](const QSet<QString>& changed) {
          if (changed.contains(path)) {
              auto next = query();
              if (next != entries) {
                  entries = std::move(next);
                  emit filesChanged();
              }
          }
      });
}

auto
FileQuery::files(const QString& directory, const QStringList& filters)
  -> DirectoryListing*
{
    const auto path = QDir::cleanPath(localPathFromUserPath(directory));
    auto& listing = listings[QStringList{ "files", path } + filters];
    if (listing == nullptr) {
        listing = new DirectoryListing(
          path,
          [this, path, filters] {
              return getSelectableFilesForDirectory(path, filters);
          },
          this);
    }
    return listing;
}

auto
FileQuery::fonts(const QString& directory,
                 bool fixedPitchOnly,
                 bool tabularDigitsOnly) -> DirectoryListing*
{
    const auto path = QDir::cleanPath(localPathFromUserPath(directory));
    auto& listing =
      listings[QStringList{ "fonts",
                            path,
                            fixedPitchOnly ? "fixed" : "any",
                            tabularDigitsOnly ? "tabular" : "any" }];
    if (listing == nullptr) {
        listing = new DirectoryListing(
          path,
          [this, path, fixedPitchOnly, tabularDigitsOnly] {
              return getSelectableFontFilesForDirectory(
                path, fixedPitchOnly, tabularDigitsOnly);
          },
          this);
    }
    return listing;
}

auto
FileQuery::localFileUrl(const QString& path) const -> QString
{
    return path.isEmpty() ? QString{} : QUrl::fromLocalFile(path).toString();
}

auto
FileQuery::openFolder(const QString& path) const -> bool
{
    return !path.isEmpty() && openUrl(QUrl::fromLocalFile(path));
}

auto
FileQuery::openUrl(const QUrl& url) const -> bool
{
    return QDesktopServices::openUrl(url);
}

auto
FileQuery::readTextFile(const QString& path, const QString& encoding) const
  -> QString
{
    if (assetStore != nullptr) {
        try {
            auto virtualPath = support::qStringToPath(path);
            if (library::SongAssetStore::isAudioUrl(path) ||
                path.startsWith(QStringLiteral("image://song-assets/"))) {
                virtualPath = library::SongAssetStore::pathFromUrl(path);
            }
            if (assetStore->isVirtual(virtualPath)) {
                return decodeTextFile(assetStore->read(virtualPath), encoding);
            }
        } catch (const std::exception& error) {
            spdlog::warn("Failed to read archived text file {}: {}",
                         path.toStdString(),
                         error.what());
            return {};
        }
    }
    QFile file(localPathFromUserPath(path));
    if (!file.open(QIODevice::ReadOnly)) {
        spdlog::warn("Failed to read text file {}", path.toStdString());
        return {};
    }
    return decodeTextFile(file.readAll(), encoding);
}

auto
FileQuery::readIniSection(const QString& path, const QString& section) const
  -> QVariantMap
{
    QSettings settings(localPathFromUserPath(path), QSettings::IniFormat);
    settings.beginGroup(section);
    QVariantMap values;
    for (const auto& key : settings.childKeys()) {
        values.insert(key, settings.value(key));
    }
    return values;
}

auto
FileQuery::getSelectableFilesForDirectory(const QString& directory) const
  -> QList<QString>
{
    try {
        return ::getSelectableFilesForDirectory(
          support::qStringToPath(directory));
    } catch (const std::exception& e) {
        spdlog::error("Error getting selectable files for directory {}: {}",
                      directory.toStdString(),
                      e.what());
        return {};
    }
}

auto
FileQuery::getSelectableFilesForDirectory(const QString& directory,
                                          const QStringList& filters) const
  -> QList<QString>
{
    try {
        return ::getSelectableFilesForDirectory(
          support::qStringToPath(directory), filters);
    } catch (const std::exception& e) {
        spdlog::error(
          "Error getting selectable files for directory {} with filters: {}",
          directory.toStdString(),
          e.what());
        return {};
    }
}

auto
FileQuery::getSelectableFontFilesForDirectory(
  const QString& directory,
  const bool fixedPitchOnly,
  const bool tabularDigitsOnly) const -> QList<QString>
{
    try {
        return ::getSelectableFontFilesForDirectory(
          support::qStringToPath(directory), fixedPitchOnly, tabularDigitsOnly);
    } catch (const std::exception& e) {
        spdlog::error("Error getting selectable font files for directory {}: "
                      "{}",
                      directory.toStdString(),
                      e.what());
        return {};
    }
}

auto
FileQuery::getSystemFontFamilies(const bool fixedPitchOnly,
                                 const bool tabularDigitsOnly) const
  -> QList<QString>
{
    return ::getSystemFontFamilies(fixedPitchOnly, tabularDigitsOnly);
}

auto
FileQuery::getDefaultSystemFontFamily(const bool fixedPitchOnly,
                                      const bool tabularDigitsOnly) const
  -> QString
{
    return ::getDefaultSystemFontFamily(fixedPitchOnly, tabularDigitsOnly);
}
} // namespace platform
