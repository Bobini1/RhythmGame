#pragma once

#include <QHash>
#include <QImage>
#include <QList>
#include <QRect>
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
    QList<QImage> textures;
    QHash<char32_t, Lr2FontGlyph> glyphs;
    QHash<int, int> imgMap; // file-declared ID -> index into textures
    int height = 0;
    int kerning = 0;
};

// Process-wide cache of parsed .lr2font files. Returned pointers stay valid
// for the lifetime of the process, including when providers load off-thread.
class Lr2FontCache
{
  public:
    static Lr2FontCache& instance();

    // Returns nullptr on load failure. Pointer is stable for the lifetime
    // of the process.
    const Lr2FontDict* load(const QString& path);
    void prefetch(const QString& path, QThreadPool& pool);

    ~Lr2FontCache() = default;
    Lr2FontCache(const Lr2FontCache&) = delete;
    Lr2FontCache& operator=(const Lr2FontCache&) = delete;

  private:
    Lr2FontCache() = default;

    std::mutex mutexValue;
    struct Entry
    {
        std::mutex mutex;
        std::unique_ptr<Lr2FontDict> dict;
    };
    QHash<QString, std::shared_ptr<Entry>> cache;
};

} // namespace themes::lr2
