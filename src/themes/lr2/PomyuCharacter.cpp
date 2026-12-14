#include "PomyuCharacter.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QImageReader>
#include <QRegularExpression>
#include <QUrl>
#include <algorithm>

namespace themes::lr2 {
namespace {
auto
findCharacter(const QString& path) -> QString
{
    if (path.isEmpty()) {
        return {};
    }
    const QFileInfo file(path);
    const bool direct = file.suffix().compare("chp", Qt::CaseInsensitive) == 0;
    if (direct && file.isFile()) {
        return path;
    }
    QDirIterator files(
      direct ? file.absolutePath() : path, { "*.chp" }, QDir::Files);
    return files.hasNext() ? files.next() : QString{};
}

auto
rect(const QStringList& row) -> QRect
{
    return { row.value(1).toInt(),
             row.value(2).toInt(),
             row.value(3).toInt(),
             row.value(4).toInt() };
}

// A pair of dashes interpolates the destination, alpha or angle between
// surrounding keys. Missing columns instead retain their default value.
template<typename Value, typename Decode, typename Mix>
auto
expand(const QString& column,
       int count,
       int steps,
       Value fallback,
       Value initial,
       Decode decode,
       Mix mix) -> QList<Value>
{
    QList<Value> result(count * steps, fallback);
    if (column.isEmpty()) {
        return result;
    }
    int start = 0;
    auto previous = initial;
    for (int i = 0; i < count; ++i) {
        const auto code = column.mid(i * 2LL, 2);
        if (code == "--") {
            continue;
        }
        auto next = decode(code);
        const int end = i * steps;
        for (int j = start; j < end; ++j) {
            result[j] = mix(previous, next, j - start + 1, end - start + 1);
        }
        std::fill_n(result.begin() + end, steps, next);
        previous = next;
        start = end + steps;
    }
    std::fill(result.begin() + start, result.end(), previous);
    return result;
}

auto
interpolate(int a, int b, int n, int d) -> int
{
    return static_cast<int>(a + (static_cast<qint64>(b) - a) * n / d);
}
} // namespace

auto
PomyuCharacter::choices(const QString& directory) -> QStringList
{
    const QDir dir(directory);
    QStringList choices;
    for (const auto& entry :
         dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        if ((entry.isFile() &&
             entry.suffix().compare("chp", Qt::CaseInsensitive) == 0) ||
            (entry.isDir() && !findCharacter(entry.filePath()).isEmpty())) {
            choices.append(entry.fileName());
        }
    }
    return choices;
}

PomyuCharacter::PomyuCharacter(const QString& path, Decoder decode)
{
    QFile file(findCharacter(path));
    if (file.fileName().isEmpty() || !file.open(QIODevice::ReadOnly) ||
        file.size() > 8LL * 1024 * 1024) {
        return;
    }
    const auto dir = QFileInfo(file).absoluteDir();
    const QStringList names{
        "charbmp",  "charbmp2p",  "chartex",  "chartex2p",
        "charface", "charface2p", "selectcg", "selectcg2p"
    };
    static const QRegularExpression whitespace("\\s+");
    static const QRegularExpression invalid("[^0-9A-Za-z-]");
    for (const auto& line : decode(file.readAll()).split('\n')) {
        if (!line.startsWith('#')) {
            continue;
        }
        const auto text = line.section("//", 0, 0).mid(1).trimmed();
        const auto row = text.split(whitespace, Qt::SkipEmptyParts);
        if (row.size() < 2) {
            continue;
        }
        const auto key = row[0].toLower();
        const auto index = names.indexOf(key);
        if (index >= 0) {
            const auto name = QDir::cleanPath(
              text.mid(key.size()).trimmed().replace('\\', '/'));
            if (!QDir::isRelativePath(name) || name.startsWith("../")) {
                continue;
            }
            const auto filename = dir.filePath(name);
            if (QFileInfo(filename).isFile()) {
                paths[static_cast<size_t>(index)] = filename;
            }
        } else if (key == "size") {
            size = QSize(row[1].toInt(), row.value(2).toInt());
        } else if (key == "anime") {
            interval = row[1].toInt();
        } else if (key == "flame" || key == "frame") {
            intervals[row[1].toInt()] = row.value(2).toInt();
        } else if (key == "loop") {
            loops[row[1].toInt()] = row.value(2).toInt();
        } else if (key == "charfaceuppersize") {
            upper = rect(row);
        } else if (key == "charfaceallsize") {
            full = rect(row);
        } else if (key.size() == 2 && row.size() >= 5) {
            bool ok{};
            const auto id = key.toInt(&ok, 36);
            if (ok) {
                regions[id] = rect(row);
            }
        } else if (key == "patern" || key == "pattern" || key == "texture" ||
                   key == "layer") {
            const int plane = key == "texture" ? 1 : key == "layer" ? 2 : 0;
            auto columns = row.mid(2, 4);
            for (auto& column : columns) {
                column.remove(invalid);
            }
            if (columns.empty() || columns.first().isEmpty() ||
                ((columns.first().size() % 2) != 0) ||
                !std::ranges::all_of(columns, [&](const auto& c) {
                    return c.size() == columns.first().size();
                })) {
                continue;
            }
            hasTextures |= plane == 1;
            tracks.append({ row[1].toInt(), plane, columns });
        }
    }
    std::ranges::stable_sort(
      tracks, [](const Track& a, const Track& b) { return a.plane < b.plane; });
}

auto
PomyuCharacter::palette(int color) const -> int
{
    if (paths[0].isEmpty()) {
        return -1;
    }
    if (color == 2 && !paths[1].isEmpty() &&
        (!hasTextures || !paths[3].isEmpty())) {
        return 1;
    }
    return hasTextures && paths[2].isEmpty() ? -1 : 0;
}

auto
PomyuCharacter::sheet(int index) const -> QVariantMap
{
    if (sheets.contains(index)) {
        return sheets.value(index);
    }
    if (paths[static_cast<size_t>(index)].isEmpty()) {
        return {};
    }
    const auto image = QImageReader(paths[static_cast<size_t>(index)]).read();
    if (image.isNull()) {
        return {};
    }
    QVariantMap info{
        { "url", QUrl::fromLocalFile(paths[static_cast<size_t>(index)]) },
        { "size", image.size() },
        { "key", image.pixelColor(image.width() - 1, image.height() - 1) },
        { "keyed", index < 6 }
    };
    sheets.insert(index, info);
    return info;
}

auto
PomyuCharacter::image(int kind, int color) const -> QVariantMap
{
    const int variant = palette(color);
    if (variant < 0 || kind < 0 || kind > 4) {
        return {};
    }
    int index = kind < 2 ? 0 : kind == 4 ? 6 : 4;
    if ((variant != 0) && !paths[static_cast<size_t>(index) + 1].isEmpty()) {
        ++index;
    }
    auto result = sheet(index);
    const QRect area = kind < 2    ? regions.value(1 - kind)
                       : kind == 2 ? upper
                       : kind == 3
                         ? full
                         : QRect(QPoint{}, result.value("size").toSize());
    if (result.isEmpty() || !area.isValid()) {
        return {};
    }
    result.insert("area", area);
    return result;
}

auto
PomyuCharacter::layers(int motion, int color) const -> QList<QVariantMap>
{
    QList<QVariantMap> result;
    const int variant = palette(color);
    if (variant < 0 || size.isEmpty()) {
        return result;
    }
    const int ms = intervals.value(motion, interval);
    const int period = ms > 0 && ms <= 60000 ? ms : 100;
    const QRect canvas(QPoint{}, size);
    for (const auto& track : tracks) {
        if (track.motion != motion) {
            continue;
        }
        auto layer = sheet((track.plane == 1 ? 2 : 0) + variant);
        if (layer.isEmpty()) {
            continue;
        }
        const auto& columns = track.columns;
        const int count = static_cast<int>(columns[0].size() / 2);
        int steps = 1;
        if (std::any_of(columns.begin() + 1,
                        columns.end(),
                        [](const QString& c) { return c.contains("--"); })) {
            // Match the subframes used for interpolated motion in beatoraja.
            while (steps < period &&
                   (period / steps >= 17 || period % steps != 0)) {
                ++steps;
            }
        }
        if (count > 32768 / steps) {
            continue;
        }
        auto positions = expand(
          columns.value(1),
          count,
          steps,
          canvas,
          canvas,
          [&](const QString& code) {
              return regions.value(code.toInt(nullptr, 36));
          },
          [](QRect a, QRect b, int n, int d) {
              return QRect(interpolate(a.x(), b.x(), n, d),
                           interpolate(a.y(), b.y(), n, d),
                           interpolate(a.width(), b.width(), n, d),
                           interpolate(a.height(), b.height(), n, d));
          });
        auto alpha = expand(
          columns.value(2),
          count,
          steps,
          255,
          0,
          [](const QString& code) { return code.toInt(nullptr, 16); },
          interpolate);
        auto angle = expand(
          columns.value(3),
          count,
          steps,
          0,
          0,
          [](const QString& code) {
              return qRound(code.toInt(nullptr, 16) * 360.0 / 256);
          },
          interpolate);
        QVariantList frames;
        for (int i = 0; i < count * steps; ++i) {
            const auto code = columns[0].mid(i / steps * 2LL, 2);
            const auto area =
              code == "--" ? QRect{} : regions.value(code.toInt(nullptr, 36));
            frames.append(QVariantMap{ { "area", area },
                                       { "position", positions[i] },
                                       { "alpha", alpha[i] },
                                       { "angle", angle[i] } });
        }
        layer.insert("frames", frames);
        layer.insert("canvas", size);
        layer.insert("interval", period / steps);
        layer.insert("loop",
                     (std::clamp(loops.value(motion, -1), -1, count - 2) + 1) *
                       steps);
        layer.insert("duration", count * period);
        result.append(layer);
    }
    return result;
}
} // namespace themes::lr2
