//
// Created by PC on 08/10/2023.
//

#ifndef RHYTHMGAME_FILEQUERY_H
#define RHYTHMGAME_FILEQUERY_H

#include <QList>
#include <functional>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
namespace library {
class SongAssetStore;
} // namespace library
namespace platform {
class DirectoryListing final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList files READ files NOTIFY filesChanged FINAL)
  public:
    DirectoryListing(const QString& path,
                     std::function<QStringList()> query,
                     QObject* parent);
    auto files() const -> QStringList { return entries; }
  signals:
    void filesChanged();

  private:
    QStringList entries;
};

class FileQuery : public QObject
{
    Q_OBJECT

    library::SongAssetStore* assetStore;
    QHash<QStringList, DirectoryListing*> listings;

  public:
    explicit FileQuery(library::SongAssetStore* initialAssetStore = nullptr,
                       QObject* parent = nullptr);
    Q_INVOKABLE DirectoryListing* files(const QString& directory,
                                        const QStringList& filters = {});
    Q_INVOKABLE DirectoryListing* fonts(const QString& directory,
                                        bool fixedPitchOnly,
                                        bool tabularDigitsOnly);
    Q_INVOKABLE bool openFolder(const QString& path) const;
    Q_INVOKABLE QString localFileUrl(const QString& path) const;
    /** Reads local or virtual text, honoring a BOM. The fallback is UTF-8;
     * legacy chart readmes can request CP932 explicitly. */
    Q_INVOKABLE QString readTextFile(const QString& path,
                                     const QString& encoding = "UTF-8") const;
    /** Returns the direct keys of a local INI section, or an empty map if
     * absent. */
    Q_INVOKABLE QVariantMap readIniSection(const QString& path,
                                           const QString& section) const;
    /**
     * @brief Get a list of all files in a directory EXCLUDING ini files.
     * @param directory The directory to search.
     * @return A list of all files in the directory EXCLUDING ini files.
     */
    Q_INVOKABLE QList<QString> getSelectableFilesForDirectory(
      const QString& directory) const;
    Q_INVOKABLE QList<QString> getSelectableFilesForDirectory(
      const QString& directory,
      const QStringList& filters) const;
    Q_INVOKABLE QList<QString> getSelectableFontFilesForDirectory(
      const QString& directory,
      bool fixedPitchOnly,
      bool tabularDigitsOnly) const;
    Q_INVOKABLE QList<QString> getSystemFontFamilies(
      bool fixedPitchOnly,
      bool tabularDigitsOnly) const;
    Q_INVOKABLE QString
    getDefaultSystemFontFamily(bool fixedPitchOnly,
                               bool tabularDigitsOnly) const;

  protected:
    virtual bool openUrl(const QUrl& url) const;
};
} // namespace platform

#endif // RHYTHMGAME_FILEQUERY_H
