#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <algorithm>
#include <vector>

namespace gameplay_logic::lr2_skin {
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
        note.value("note").toArray().size() != 9)
        return {};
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
        { "#PLAYSTART", field(skin, "playstart") },
        { "#STARTINPUT", field(skin, "input") },
        { "#SCENETIME", field(skin, "scene", 3600000) },
        { "#FADEOUT", field(skin, "fadeout") },
        { "#FINISHMARGIN", field(skin, "finishmargin") }
    };
    for (auto v : skin.value("property").toArray()) {
        auto prop = v.toObject();
        auto items = prop.value("item").toArray();
        if (items.empty())
            continue;
        QStringList row{ "#CUSTOMOPTION",
                         prop.value("name").toString(),
                         field(items.first().toObject(), "op") };
        for (auto item : items)
            row << item.toObject().value("name").toString();
        out.push_back(row);
    }
    for (auto v : skin.value("filepath").toArray()) {
        auto o = v.toObject();
        out.push_back({ "#CUSTOMFILE",
                        o.value("name").toString(),
                        o.value("path").toString(),
                        o.value("def").toString() });
    }
    if (headerOnly)
        return out;
    QHash<QString, int> files;
    int index = 0;
    for (auto v : skin.value("source").toArray()) {
        auto o = v.toObject();
        files.insert(id(o.value("id")), index++);
        out.push_back({ "#IMAGE", o.value("path").toString() });
    }
    QHash<QString, QJsonObject> objects;
    for (auto type : { "image",
                       "value",
                       "text",
                       "imageset",
                       "judge",
                       "slider",
                       "graph",
                       "hiddenCover" }) {
        for (auto v : skin.value(type).toArray()) {
            auto o = v.toObject();
            o.insert("kind", QString::fromLatin1(type));
            objects.insert(id(o.value("id")), o);
        }
    }
    auto source = [&](QString kind, int lane, const QJsonObject& o) {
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
        if (kind == "NUMBER" || kind == "NOWCOMBO_1P")
            row << field(o, "ref") << field(o, "align") << field(o, "digit")
                << field(o, "padding");
        if (kind == "SLIDER")
            row << field(o, "angle") << field(o, "range") << field(o, "type");
        if (kind == "BARGRAPH")
            row << field(o, "type") << field(o, "angle");
        if (kind == "HIDDEN")
            row << field(o, "disapearLine");
        out.push_back(row);
    };
    auto destination = [&](QString kind, int lane, const QJsonObject& dest) {
        auto ops = dest.value("op").toArray();
        QJsonObject frame;
        for (auto v : dest.value("dst").toArray()) {
            const auto changes = v.toObject();
            for (auto it = changes.begin(); it != changes.end(); ++it)
                frame.insert(it.key(), it.value());
            const int top = (kind == "NOWCOMBO_1P" ? 0 : height) -
                            frame.value("y").toInt() - frame.value("h").toInt();
            QStringList row{ "#DST_" + kind,
                             n(lane),
                             field(frame, "time"),
                             field(frame, "x"),
                             n(top),
                             field(frame, "w"),
                             field(frame, "h"),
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
            for (int i = 0; i < 3; ++i)
                row << n(ops.at(i).toInt());
            row << field(dest, "offset");
            for (auto offset : dest.value("offsets").toArray())
                row << n(offset.toInt());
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
                    if (!sprite.isEmpty())
                        source(command, i + 1, sprite);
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
        } else if (type == "imageset") {
            auto images = o.value("images").toArray();
            QStringList row{
                "#SRC_IMAGESET", "0", "0", field(o, "ref"), n(images.size())
            };
            for (auto image : images) {
                source("IMAGESET", 0, objects.value(id(image)));
                row << n(setIndex++);
            }
            out.push_back(row);
            destination("IMAGE", 0, dest);
        } else if (type == "judge") {
            // The shared renderer has one judgement display per player.
            if (o.value("index").toInt() != 0)
                continue;
            for (auto name : { "images", "numbers" }) {
                auto entries = o.value(name).toArray();
                QString kind = QString::fromLatin1(name) == "images"
                                 ? "NOWJUDGE_1P"
                                 : "NOWCOMBO_1P";
                for (int i = 0; i < entries.size() && i < 7; ++i) {
                    auto entry = entries.at(i).toObject();
                    int judge = i == 6 ? 6 : 5 - i;
                    source(kind, judge, objects.value(id(entry.value("id"))));
                    destination(kind, judge, entry);
                }
            }
        } else if (!gauge.empty() && key == id(gauge.value("id"))) {
            const auto nodes = gauge.value("nodes").toArray();
            if (nodes.size() != 4 && nodes.size() != 8 && nodes.size() != 12 &&
                nodes.size() != 36)
                continue;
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
                                                   : "IMAGE";
            source(kind, 0, o);
            destination(kind, 0, dest);
        }
    }
    return out;
}
}
