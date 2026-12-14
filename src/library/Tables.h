//
// Created by PC on 05/03/2025.
//

#ifndef TABLEMANAGER_H
#define TABLEMANAGER_H

#include <QAbstractListModel>
#include <QDir>
#include <QNetworkReply>
#include <QPointer>
#include <qthreadpool.h>
#include <functional>
namespace db {
class SqliteCppDb;
} // namespace db
namespace library {

struct Entry
{
    Q_GADGET
    Q_PROPERTY(QString title MEMBER title CONSTANT)
    Q_PROPERTY(QString artist MEMBER artist CONSTANT)
    Q_PROPERTY(QString subtitle MEMBER subtitle CONSTANT)
    Q_PROPERTY(QString subartist MEMBER subartist CONSTANT)
    Q_PROPERTY(QString md5 MEMBER md5 CONSTANT)
    Q_PROPERTY(QString sha256 MEMBER sha256 CONSTANT)
    Q_PROPERTY(QString url MEMBER url CONSTANT)
    Q_PROPERTY(QString urlDiff MEMBER urlDiff CONSTANT)
    Q_PROPERTY(QString level MEMBER level CONSTANT)
    Q_PROPERTY(QString comment MEMBER comment CONSTANT)
  public:
    QString title;
    QString artist{};
    QString subtitle{};
    QString subartist{};
    QString md5{};
    QString sha256{};
    QString url{};
    QString urlDiff{};
    QString level{};
    QString comment{};
    QString path{};
    bool exactPath = false;
};

struct Level
{
    Q_GADGET
    Q_PROPERTY(QString name MEMBER name CONSTANT)
    Q_PROPERTY(QVariantList entries READ getEntries CONSTANT)
  public:
    db::SqliteCppDb* db{};
    QString name;
    QList<Entry> entries{};
    // for searching
    QHash<QString, Entry> entriesById{};
    void addEntry(Entry entry);
    auto getEntries() const -> QVariantList;
    Q_INVOKABLE QVariantList loadCharts() const;
};

struct Trophy
{
    Q_GADGET
    Q_PROPERTY(QString name MEMBER name CONSTANT)
    Q_PROPERTY(double missRate MEMBER missRate CONSTANT)
    Q_PROPERTY(double scoreRate MEMBER scoreRate CONSTANT)
  public:
    QString name;
    double missRate{};
    double scoreRate{};

    static auto fromJson(const QJsonObject& json) -> Trophy;
    auto toJson() const -> QJsonObject;
};

struct Course
{
    Q_GADGET
    Q_PROPERTY(QString name MEMBER name CONSTANT)
    /** Stage identifiers, each an MD5 or sha256/<hash>, in course order. */
    Q_PROPERTY(QStringList chartIds READ getChartIds CONSTANT)
    Q_PROPERTY(QVariantList trophies READ getTrophies CONSTANT)
    Q_PROPERTY(QStringList constraints MEMBER constraints CONSTANT)
    Q_PROPERTY(QString identifier READ getIdentifier STORED false CONSTANT)
    Q_PROPERTY(QString unavailableReason MEMBER unavailableReason CONSTANT)
  public:
    db::SqliteCppDb* db{};
    QString name{};
    QString originalUrl{};
    QStringList md5s{};
    QList<Trophy> trophies{};
    QStringList constraints{};
    QStringList sha256s{};
    QStringList paths{};
    QString unavailableReason{};
    auto getTrophies() const -> QVariantList;
    auto getChartIds() const -> QStringList;
    auto getIdentifier() const -> QString;
    auto chartPath(qsizetype index) const -> QString;
    Q_INVOKABLE QVariantList loadCharts() const;
};

struct TableInfo
{
    Q_GADGET
    Q_PROPERTY(QString tableName MEMBER tableName CONSTANT)
    Q_PROPERTY(QString levelName MEMBER levelName CONSTANT)
    Q_PROPERTY(QString symbol MEMBER symbol CONSTANT)
    Q_PROPERTY(QUrl tableUrl MEMBER tableUrl CONSTANT)
    Q_PROPERTY(Entry entry MEMBER entry CONSTANT)
  public:
    QString tableName;
    QString levelName;
    QString symbol;
    QUrl tableUrl;
    Entry entry;
};

struct Table
{
    Q_GADGET

  public:
    enum Status
    {
        Loading,
        Loaded,
        Error
    };
    Q_ENUM(Status)
  private:
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(QString tag MEMBER tag)
    Q_PROPERTY(QVariant keymode MEMBER keymode)
    Q_PROPERTY(QVariantList levels READ getLevels CONSTANT)
    Q_PROPERTY(QVariantList courses READ getCourses CONSTANT)
    Q_PROPERTY(QUrl url MEMBER url)
    Q_PROPERTY(Status status MEMBER status)
    Q_PROPERTY(QString symbol MEMBER symbol)
    Q_PROPERTY(QString identifier READ getIdentifier CONSTANT)

  public:
    QString name{};
    QString tag{};
    QVariant keymode{};
    QString symbol{};
    QList<Level> levels{};
    QList<QList<Course>> courses{};
    QUrl url;
    Status status{ Loading };
    bool managedExternally = false;
    auto getIdentifier() const -> QString;
    auto getLevels() const -> QVariantList;
    auto getCourses() const -> QVariantList;
};

/**
 * @brief Manages the download and storage of tables from given URLs.
 * @details The Tables class handles downloading table data from specified
 * URLs, storing it in a local cache file, and parsing the data for use in QML.
 * It provides methods to add, remove, reload, and reorder tables, as well as
 * search for entries by MD5 or sha256/<hash> identifier.
 */
class Tables final : public QAbstractListModel
{
    Q_OBJECT
    QNetworkAccessManager* networkManager;
    QDir tableLocation;
    db::SqliteCppDb* db;
    QList<Table> tables;
    QList<Table> externalTables;
    QThreadPool fileOperationThreadPool;
    QHash<QUrl, QPointer<QNetworkReply>> requests;

    void request(const QUrl& tableUrl,
                 const QUrl& requestUrl,
                 std::function<void(QNetworkReply*)> finished);
    void cancelRequest(const QUrl& url);
    void handleInitialReply(QNetworkReply* reply, const QUrl& url);
    void setErrorFlag(const QUrl& url);
    void readHeader(Table& table, const QJsonObject& header) const;
    void readData(Table& table, const QJsonArray& data) const;
    void handleHeaderReply(const QUrl& url,
                           const QUrl& headerUrl,
                           const QByteArray& reply);
    auto findTable(const Table& table) const -> const Table*;

  public:
    explicit Tables(QNetworkAccessManager* initialNetworkManager,
                    const QDir& initialTableLocation,
                    db::SqliteCppDb* dbArg,
                    QObject* parent = nullptr);
    ~Tables() override;
    auto rowCount(const QModelIndex& parent) const -> int override;
    auto data(const QModelIndex& index, int role) const -> QVariant override;
    /**
     * @brief Removes the table at the specified index.
     * @param index The index of the table to remove.
     */
    Q_INVOKABLE void removeAt(int index);
    /**
     * @brief Adds a new table from the specified URL.
     * @param url The URL of the table to add.
     * @note If the URL is already present, the table will be reloaded and moved
     * to the end of the list.
     */
    Q_INVOKABLE void add(const QUrl& url);
    /**
     * @brief Reloads the table at the specified index.
     * @details This will re-download and parse the table data from its URL.
     * @param index The index of the table to reload.
     */
    Q_INVOKABLE void reload(int index);
    /** Reloads a collection through the provider that owns it. */
    Q_INVOKABLE bool reloadTable(const Table& table);
    /** Resolves a retained table or level against the current catalog. */
    Q_INVOKABLE QVariant resolveTable(const Table& table) const;
    Q_INVOKABLE QVariant resolveLevel(const Table& table,
                                      const Level& level) const;
    /**
     * @brief Reorders a table from one index to another.
     * @param from The current index of the table.
     * @param to The new index to move the table to.
     */
    Q_INVOKABLE void reorder(int from, int to);
    /**
     * @brief Retrieves a list of all tables as QVariantList.
     * @return A QVariantList containing all tables.
     * @note The editable model excludes externally managed collections.
     */
    Q_INVOKABLE QVariantList getList();
    void setExternalTables(QList<Table> updated);
    /**
     * @brief Searches for a chart across downloaded and externally managed
     * tables.
     * @param identifier A plain MD5 hash or a `sha256/<hash>` identifier, as
     * returned for missing stages by Course::loadCharts(). Matching is
     * case-insensitive.
     * @return A list of TableInfo objects containing information about the
     * matching entries.
     */
    Q_INVOKABLE QList<TableInfo> search(const QString& identifier);

  signals:
    void contentsChanged();
    void externalReloadRequested();
};
} // namespace library

#endif // TABLEMANAGER_H
