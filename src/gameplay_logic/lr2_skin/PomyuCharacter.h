#pragma once

#include <QHash>
#include <QRect>
#include <QVariant>
#include <array>

namespace gameplay_logic::lr2_skin {

class PomyuCharacter
{
  public:
    static auto choices(const QString& directory) -> QStringList;
    using Decoder = QString (*)(const QByteArray&);
    explicit PomyuCharacter(const QString& path, Decoder decode);
    auto image(int kind, int color) const -> QVariantMap;
    auto layers(int motion, int color) const -> QList<QVariantMap>;

  private:
    struct Track
    {
        int motion;
        int plane;
        QStringList columns;
    };
    auto palette(int color) const -> int;
    auto sheet(int index) const -> QVariantMap;
    std::array<QString, 8> paths;
    mutable QHash<int, QVariantMap> sheets;
    QHash<int, QRect> regions;
    QRect upper{ 0, 0, 256, 256 };
    QRect full{ 320, 0, 320, 480 };
    QSize size;
    int interval = 100;
    bool hasTextures = false;
    QHash<int, int> intervals;
    QHash<int, int> loops;
    QList<Track> tracks;
};

} // namespace gameplay_logic::lr2_skin
