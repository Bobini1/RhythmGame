#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <algorithm>
#include <vector>

namespace themes::lr2 {
// Translate declarative play skins to the same commands used by the CSV
// renderer. Keep fields separate so names and paths can contain commas.
inline auto
popnSkinCommands(const QByteArray& bytes, bool headerOnly = false)
  -> std::vector<QStringList>
{
    auto skin = QJsonDocument::fromJson(bytes).object();
    auto note = skin.value("note").toObject();
    auto lanes = note.value("dst").toArray();
    if (skin.value("type").toInt(-1) != 4 || lanes.size() != 9 ||
        note.value("note").toArray().size() != 9) {
        return {};
    }
    auto n = [](int x) { return QString::number(x); };
    auto id = [](const QJsonValue& x) { return x.toVariant().toString(); };
    auto field = [&](const QJsonObject& o, const char* key, int fallback = 0) {
        return n(o.value(key).toInt(fallback));
    };
    int height = skin.value("h").toInt(720);
    std::vector<QStringList> out{
        { "#INFORMATION", "4", skin.value("name").toString() },
        { "#CUSTOMOPTION_ADDITION_SETTING" },
        { "#JSONSIZE", field(skin, "w", 1280), n(height) },
        { "#JUDGETIMER", field(skin, "judgetimer", 1) },
        { "#PLAYSTART", field(skin, "playstart") },
        { "#STARTINPUT", field(skin, "input") },
        { "#SCENETIME", field(skin, "scene", 3600000) },
        { "#FADEOUT", field(skin, "fadeout") },
        { "#FINISHMARGIN", field(skin, "finishmargin") }
    };
    for (auto v : skin.value("property").toArray()) {
        auto prop = v.toObject();
        auto items = prop.value("item").toArray();
        if (items.empty()) {
            continue;
        }
        QStringList row{ "#CUSTOMOPTION",
                         prop.value("name").toString(),
                         field(items.first().toObject(), "op") };
        for (auto item : items) {
            row << item.toObject().value("name").toString();
        }
        out.push_back(row);
    }
    for (auto v : skin.value("filepath").toArray()) {
        auto o = v.toObject();
        out.push_back({ "#CUSTOMFILE",
                        o.value("name").toString(),
                        o.value("path").toString(),
                        o.value("def").toString() });
    }
    if (headerOnly) {
        return out;
    }
    if (note.contains("dst2")) {
        out.push_back({ "#DST_NOTE2", n(height - note.value("dst2").toInt()) });
    }
    const auto expansion = note.value("expansionrate").toArray();
    if (expansion.size() >= 2) {
        out.push_back({ "#DST_NOTE_EXPANSION_RATE",
                        n(expansion.at(0).toInt(100)),
                        n(expansion.at(1).toInt(100)) });
    }
    QHash<QString, int> files;
    QHash<QString, QString> paths;
    int index = 0;
    for (auto v : skin.value("source").toArray()) {
        auto o = v.toObject();
        files.insert(id(o.value("id")), index++);
        paths.insert(id(o.value("id")), o.value("path").toString());
        out.push_back({ "#IMAGE", o.value("path").toString() });
    }
    QHash<QString, QJsonObject> objects;
    for (auto type : { "image",
                       "value",
                       "text",
                       "imageset",
                       "pmchara",
                       "judge",
                       "slider",
                       "graph",
                       "hiddenCover",
                       "liftCover" }) {
        for (auto v : skin.value(type).toArray()) {
            auto o = v.toObject();
            o.insert("kind", QString::fromLatin1(type));
            objects.insert(id(o.value("id")), o);
        }
    }
    auto source = [&](const QString& kind, int lane, const QJsonObject& o) {
        QStringList row{ kind == "IMAGESET" ? "#IMAGESET" : "#SRC_" + kind,
                         n(lane),
                         n(files.value(id(o.value("src")), -1)),
                         field(o, "x"),
                         field(o, "y"),
                         field(o, "w", -1),
                         field(o, "h", -1),
                         field(o, "divx", 1),
                         field(o, "divy", 1),
                         field(o, "cycle"),
                         field(o, "timer") };
        if (kind == "NUMBER" || kind.startsWith("NOWCOMBO_")) {
            const auto frames = static_cast<qint64>(o.value("divx").toInt(1)) *
                                o.value("divy").toInt(1);
            row << field(o, "ref") << field(o, "align") << field(o, "digit")
                << (frames % 24 == 0   ? field(o, "zeropadding")
                    : frames % 11 == 0 ? n(2)
                                       : field(o, "padding"));
        }
        if (kind == "SLIDER") {
            row << field(o, "angle") << field(o, "range") << field(o, "type");
        }
        if (kind == "BARGRAPH") {
            row << field(o, "type") << field(o, "angle", 1);
        }
        if (kind == "HIDDEN" || kind == "LIFT") {
            const int line = o.value("disapearLine").toInt(-1);
            row
              << n(line < 0 ? -1 : height - line)
              << n(o.value("isDisapearLineLinkLift").toBool(kind == "HIDDEN"));
        }
        out.push_back(row);
    };
    auto destination = [&](const QString& kind,
                           int lane,
                           const QJsonObject& dest,
                           bool verticalGraph = false) {
        auto ops = dest.value("op").toArray();
        QJsonObject frame;
        for (auto v : dest.value("dst").toArray()) {
            const auto changes = v.toObject();
            for (auto it = changes.begin(); it != changes.end(); ++it) {
                frame.insert(it.key(), it.value());
            }
            // LR2 graphs grow upward from their bottom edge with a negative
            // height.
            const int h = frame.value("h").toInt();
            const int top = (kind.startsWith("NOWCOMBO_") ? 0 : height) -
                            frame.value("y").toInt() - (verticalGraph ? 0 : h);
            QStringList row{ "#DST_" + kind,
                             n(lane),
                             field(frame, "time"),
                             field(frame, "x"),
                             n(top),
                             field(frame, "w"),
                             n(verticalGraph ? -h : h),
                             field(frame, "acc"),
                             field(frame, "a", 255),
                             field(frame, "r", 255),
                             field(frame, "g", 255),
                             field(frame, "b", 255),
                             field(dest, "blend"),
                             field(dest, "filter"),
                             field(frame, "angle"),
                             field(dest, "center"),
                             field(dest, "loop"),
                             field(dest, "timer") };
            for (int i = 0; i < 3; ++i) {
                row << n(ops.at(i).toInt());
            }
            row << field(dest, "offset");
            for (auto offset : dest.value("offsets").toArray()) {
                row << n(offset.toInt());
            }
            out.push_back(row);
        }
    };
    auto gauge = skin.value("gauge").toObject();
    int setIndex = 0;
    for (auto v : skin.value("destination").toArray()) {
        auto dest = v.toObject();
        auto key = id(dest.value("id"));
        auto o = objects.value(key);
        auto type = o.value("kind").toString();
        if (key == id(note.value("id"))) {
            for (int i = 0; i < 9; ++i) {
                auto lane = lanes.at(i).toObject();
                for (auto [name, command] : { std::pair{ "note", "NOTE" },
                                              { "lnstart", "LN_START" },
                                              { "lnend", "LN_END" },
                                              { "lnbody", "LN_BODY" },
                                              { "lnactive", "LN_BODY_ACTIVE" },
                                              { "mine", "MINE" } }) {
                    auto sprite =
                      objects.value(id(note.value(name).toArray().at(i)));
                    if (!sprite.isEmpty()) {
                        source(command, i + 1, sprite);
                    }
                }
                auto sprite =
                  objects.value(id(note.value("note").toArray().at(i)));
                int size = note.value("size").toArray().at(i).toInt(
                  sprite.value("h").toInt(16) /
                  std::max(1, sprite.value("divy").toInt(1)));
                lane.insert("h", size);
                destination(
                  "NOTE", i + 1, QJsonObject{ { "dst", QJsonArray{ lane } } });
            }
            for (auto group : note.value("group").toArray()) {
                auto line = group.toObject();
                source("LINE", 0, objects.value(id(line.value("id"))));
                destination("LINE", 0, line);
            }
        } else if (type == "pmchara") {
            const auto path = paths.value(id(o.value("src")));
            const int kind = o.value("type").toInt();
            const auto color = field(o, "color", 1);
            const auto frames = dest.value("dst").toArray();
            if (frames.isEmpty() || path.isEmpty() || kind < 0 || kind > 15) {
                continue;
            }
            if (kind >= 1 && kind <= 5) {
                out.push_back(
                  { "#SRC_PM_CHARA_IMAGE", color, n(kind - 1), path });
                destination("PM_CHARA_IMAGE", 0, dest);
                continue;
            }
            const auto frame = frames.first().toObject();
            const auto top =
              height - frame.value("y").toInt() - frame.value("h").toInt();
            QStringList row{ (kind != 0) ? "#DST_PM_CHARA_ANIMATION"
                             : o.value("side").toInt() == 2
                               ? "#DST_PM_CHARA_2P"
                               : "#DST_PM_CHARA_1P",
                             field(frame, "x"),
                             n(top),
                             field(frame, "w"),
                             field(frame, "h"),
                             color };
            if (kind != 0) {
                row << n(kind - 6) << field(dest, "timer");
                const auto ops = dest.value("op").toArray();
                for (int i = 0; i < 3; ++i) {
                    row << n(ops.at(i).toInt());
                }
            }
            row << field(dest, "offset") << path;
            out.push_back(row);
        } else if (type == "imageset") {
            auto images = o.value("images").toArray();
            QStringList row{ "#SRC_IMAGESET",
                             "0",
                             "0",
                             field(o, "ref"),
                             n(static_cast<int>(images.size())) };
            for (auto image : images) {
                source("IMAGESET", 0, objects.value(id(image)));
                row << n(setIndex++);
            }
            out.push_back(row);
            destination("IMAGE", 0, dest);
        } else if (type == "judge") {
            const int region = o.value("index").toInt();
            if (region < 0 || region > 2) {
                continue;
            }
            for (auto name : { "images", "numbers" }) {
                auto entries = o.value(name).toArray();
                QString kind = QString::fromLatin1(name) == "images"
                                 ? "NOWJUDGE_"
                                 : "NOWCOMBO_";
                kind += n(region + 1) + "P";
                for (int i = 0; i < entries.size() && i < 7; ++i) {
                    auto entry = entries.at(i).toObject();
                    int judge = i == 6 ? 6 : 5 - i;
                    auto sprite = objects.value(id(entry.value("id")));
                    if (kind.startsWith("NOWCOMBO_")) {
                        // JSON judge numbers are centered, regardless of the
                        // alignment used by the same value elsewhere.
                        sprite.insert("align", 2);
                        sprite.insert("timer", 446 + region);
                    }
                    source(kind, judge, sprite);
                    if (kind.startsWith("NOWJUDGE_")) {
                        out.back() << n(o.value("shift").toBool() ? 0 : 1);
                    }
                    destination(kind, judge, entry);
                }
            }
        } else if (!gauge.empty() && key == id(gauge.value("id"))) {
            const auto nodes = gauge.value("nodes").toArray();
            if (nodes.size() != 4 && nodes.size() != 8 && nodes.size() != 12 &&
                nodes.size() != 36) {
                continue;
            }
            QStringList row{ "#SRC_GAUGENODES",
                             field(gauge, "parts", 50),
                             field(gauge, "type"),
                             field(gauge, "range", 3),
                             field(gauge, "cycle", 33) };
            for (auto node : nodes) {
                source("IMAGESET", 0, objects.value(id(node)));
                row << n(setIndex++);
            }
            out.push_back(row);
            destination("GROOVEGAUGE", 0, dest);
        } else if (type == "text") {
            out.push_back(
              { "#SRC_TEXT", "0", "0", field(o, "ref"), field(o, "align") });
            destination("TEXT", 0, dest);
        } else if (skin.contains("bga") &&
                   key == id(skin.value("bga").toObject().value("id"))) {
            out.push_back({ "#SRC_BGA", "0" });
            destination("BGA", 0, dest);
        } else if (!type.isEmpty()) {
            QString kind = type == "value"         ? "NUMBER"
                           : type == "slider"      ? "SLIDER"
                           : type == "graph"       ? "BARGRAPH"
                           : type == "hiddenCover" ? "HIDDEN"
                           : type == "liftCover"   ? "LIFT"
                                                   : "IMAGE";
            source(kind, 0, o);
            destination(
              kind, 0, dest, type == "graph" && o.value("angle").toInt(1) == 1);
        }
    }
    return out;
}
}
