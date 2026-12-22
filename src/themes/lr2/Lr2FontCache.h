#pragma once

#include <QHash>
#include <QImage>
#include <QList>
#include <QRect>
#include <QSet>
#include <QObject>
#include <QString>
#include <QThreadPool>
#include <memory>
#include <mutex>

namespace themes::lr2 {

struct Lr2FontGlyph
{
    int imgIdx = -1;
    QRect rect;
};

struct Lr2FontDict
{
    QSet<QString> dependencies;
    QList<QImage> textures;
    QHash<char32_t, Lr2FontGlyph> glyphs;
    QHash<int, int> imgMap; // file-declared ID -> index into textures
    int height = 0;
    int kerning = 0;
};

// Renderers keep a shared snapshot while a font or its pages are replaced.
class Lr2FontCache final : public QObject
{
    Q_OBJECT
  public:
    static Lr2FontCache& instance();

    using Font = std::shared_ptr<const Lr2FontDict>;
    Font load(const QString& path);
    void enableReload();
    void prefetch(const QString& path, QThreadPool& pool);

    ~Lr2FontCache() override = default;
    Lr2FontCache(const Lr2FontCache&) = delete;
    Lr2FontCache& operator=(const Lr2FontCache&) = delete;

  signals:
    void fontChanged(const QString& path);
    void loaded(const QString& path, const QSet<QString>& files);

  private:
    Lr2FontCache() = default;
    static Font read(const QString& path);
    void refresh(const QSet<QString>& files);
    void watch(const QString& path, const QSet<QString>& files);
    QHash<QString, QSet<QString>> dependencies;
    QHash<QString, quint64> generations;

    std::mutex mutexValue;
    struct Entry
    {
        std::mutex mutex;
        Font dict;
    };
    QHash<QString, std::shared_ptr<Entry>> cache;
};

} // namespace themes::lr2
