#include "themes/AssetWatcher.h"
#include "themes/ThemeHotReload.h"

#include <catch2/catch_test_macros.hpp>
#include <QDir>
#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTest>
#include <memory>

namespace {
void
save(const QString& path, const QByteArray& contents)
{
    // On Windows a reader can briefly block an atomic replacement.
    QString error;
    const bool saved = QTest::qWaitFor(
      [&] {
          QSaveFile file(path);
          if (file.open(QIODevice::WriteOnly) &&
              file.write(contents) == contents.size() && file.commit()) {
              return true;
          }
          error = file.errorString();
          return false;
      },
      1000);
    INFO(path.toStdString() << " " << error.toStdString());
    REQUIRE(saved);
}
} // namespace

TEST_CASE("A theme can change bindings without recreating the open screen",
          "[ThemeHotReload]")
{
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const auto root = directory.filePath("My #1 theme");
    REQUIRE(QDir().mkpath(root));
    const auto screen = root + "/Screen.qml";
    const auto child = root + "/Caption.qml";
    const auto other = directory.filePath("Other.qml");
    save(screen, R"(
import QtQuick
Item {
    id: screen
    property int selection: 2
    property int result: selection + 1
    property alias caption: label.text
    Caption { id: label }
}
)");
    save(child, "import QtQuick\nText { text: \"first\" }");
    save(other, "import QtQuick\nItem { width: 10 }");

    QQmlEngine engine;
    themes::enableHotReload(engine, { QUrl::fromLocalFile(root) });
    QQmlComponent component(&engine, QUrl::fromLocalFile(screen));
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    auto item = std::unique_ptr<QObject>{ component.create() };
    REQUIRE(item);
    REQUIRE(item->setProperty("selection", 37));
    REQUIRE(item->property("result").toInt() == 38);
    QQmlComponent outside(&engine, QUrl::fromLocalFile(other));
    auto untouched = std::unique_ptr<QObject>{ outside.create() };
    REQUIRE(untouched);

    QCoreApplication::processEvents();
    save(other, "import QtQuick\nItem { width: 20 }");
    save(child, "import QtQuick\nText { text: \"second\" }");
    REQUIRE(QTest::qWaitFor(
      [&] { return item->property("caption").toString() == "second"; }, 5000));

    save(child, "import QtQuick\nText { text: }");
    REQUIRE(QTest::qWaitFor(
      [&] {
          return QQmlComponent(&engine, QUrl::fromLocalFile(child)).isError();
      },
      5000));
    REQUIRE(item->property("caption").toString() == "second");
    save(child, "import QtQuick\nText { text: \"third\" }");
    REQUIRE(QTest::qWaitFor(
      [&] { return item->property("caption").toString() == "third"; }, 5000));

    QFile file(screen);
    REQUIRE(file.open(QIODevice::ReadOnly));
    auto source = file.readAll();
    file.close();
    save(screen, source.replace("selection + 1", "selection * 2"));
    REQUIRE(QTest::qWaitFor(
      [&] { return item->property("result").toInt() == 74; }, 5000));
    REQUIRE(item->property("selection").toInt() == 37);
    REQUIRE(item->property("caption").toString() == "third");
    REQUIRE(untouched->property("width").toInt() == 10);

    QQmlComponent reopened(&engine, QUrl::fromLocalFile(screen));
    auto next = std::unique_ptr<QObject>{ reopened.create() };
    REQUIRE(next);
    REQUIRE(next->property("result").toInt() == 4);
    REQUIRE(next->property("caption").toString() == "third");
}

TEST_CASE("A cached screen component picks up changes to its children",
          "[ThemeHotReload]")
{
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const auto path = directory.filePath("Screen.qml");
    save(path, "import QtQuick\nItem {}");

    QQmlEngine engine;
    themes::enableHotReload(engine, { QUrl::fromLocalFile(directory.path()) });
    // Match ContentFrame's Qt.createComponent / createObject lifecycle.
    QQmlComponent host(&engine);
    host.setData(R"(
import QtQuick
Item {
    readonly property Component screen: Qt.createComponent("Screen.qml")
    property Item current: screen.createObject(this)
    function reopen() { current = screen.createObject(this) }
}
)",
                 QUrl::fromLocalFile(directory.filePath("Host.qml")));
    INFO(host.errorString().toStdString());
    REQUIRE(host.isReady());
    auto frame = std::unique_ptr<QObject>{ host.create() };
    REQUIRE(frame);
    const auto current = [&] {
        return frame->property("current").value<QObject*>();
    };
    REQUIRE(current());
    QCoreApplication::processEvents();

    save(path, R"(import QtQuick
Item { Item { objectName: "added" } }
)");
    REQUIRE(QTest::qWaitFor(
      [&] { return current()->findChild<QObject*>("added") != nullptr; },
      5000));
    REQUIRE(QMetaObject::invokeMethod(frame.get(), "reopen"));
    REQUIRE(current());
    REQUIRE(current()->findChild<QObject*>("added"));
}

TEST_CASE("Shared theme scripts update live while ordinary scripts keep "
          "their instance and QML scope",
          "[ThemeHotReload]")
{
    QTemporaryDir directory;
    const auto root = directory.filePath("Scripts #1");
    REQUIRE(QDir().mkpath(root));
    const auto screen = root + "/Screen.qml";
    const auto shared = root + "/palette.js";
    const auto local = root + "/logic.js";
    save(shared, ".pragma library\nconst offset = 1\n");
    save(local,
         "var count = 0\n"
         "function next() { return screen.selection + ++count; }\n");
    save(screen, R"(
import QtQuick
import "logic.js" as Logic
import "palette.js" as Palette
Item {
    id: screen
    property int selection: 2
    property int result: selection + Palette.offset
    function next(): int { return Logic.next() }
}
)");

    QQmlEngine engine;
    themes::enableHotReload(engine, { QUrl::fromLocalFile(root) });
    QQmlComponent cached(&engine, QUrl::fromLocalFile(screen));
    INFO(cached.errorString().toStdString());
    REQUIRE(cached.isReady());
    auto create = [&] { return std::unique_ptr<QObject>{ cached.create() }; };
    auto next = [](QObject* screenItem) {
        int value = 0;
        REQUIRE(QMetaObject::invokeMethod(
          screenItem, "next", Q_RETURN_ARG(int, value)));
        return value;
    };
    auto first = create();
    auto second = create();
    REQUIRE(first);
    REQUIRE(second);
    REQUIRE(first->setProperty("selection", 37));
    CHECK(first->property("result").toInt() == 38);
    CHECK(next(first.get()) == 38);
    CHECK(next(second.get()) == 3);
    QCoreApplication::processEvents();

    save(shared, ".pragma library\nconst offset = 5\n");
    REQUIRE(QTest::qWaitFor(
      [&] {
          return first->property("result").toInt() == 42 &&
                 second->property("result").toInt() == 7;
      },
      4000));
    CHECK(next(first.get()) == 39);
    CHECK(next(second.get()) == 4);

    save(local, "function next() { return screen.selection + 100; }\n");
    REQUIRE(QTest::qWaitFor(
      [&] {
          auto reopened = create();
          return reopened && next(reopened.get()) == 102;
      },
      4000));
    CHECK(next(first.get()) == 40);
    CHECK(next(second.get()) == 5);

    const auto rejectedEdit = [&](const QByteArray& contents) {
        bool seen = false;
        QObject observer;
        QObject::connect(
          &themes::AssetWatcher::instance(),
          &themes::AssetWatcher::changed,
          &observer,
          [&](const QSet<QString>& paths) { seen |= paths.contains(shared); });
        save(shared, contents);
        REQUIRE(QTest::qWaitFor([&] { return seen; }, 4000));
        CHECK(first->property("result").toInt() == 42);
    };
    rejectedEdit(".pragma library\nconst offset =\n");
    auto reopened = create();
    REQUIRE(reopened);
    CHECK(reopened->property("result").toInt() == 7);

    rejectedEdit(
      ".pragma library\nconst offset = 80\nthrow new Error('partial')\n");
    CHECK(reopened->property("result").toInt() == 7);

    save(shared, ".pragma library\nconst offset = 9\n");
    REQUIRE(QTest::qWaitFor(
      [&] {
          return first->property("result").toInt() == 46 &&
                 reopened->property("result").toInt() == 11;
      },
      4000));
    CHECK(first->property("selection").toInt() == 37);
    CHECK(next(first.get()) == 41);
    CHECK(next(reopened.get()) == 102);
}

TEST_CASE("A failed first import can be reopened after repairing the script",
          "[ThemeHotReload]")
{
    QTemporaryDir directory;
    const auto path = directory.filePath("palette.js");
    const auto screen = directory.filePath("Screen.qml");
    save(path, ".pragma library\nconst offset =\n");
    save(screen,
         "import QtQuick\nimport \"palette.js\" as Palette\n"
         "Item { property int result: Palette.offset }\n");
    QQmlEngine engine;
    themes::enableHotReload(engine, { QUrl::fromLocalFile(directory.path()) });
    const auto url = QUrl::fromLocalFile(screen);
    REQUIRE(QQmlComponent(&engine, url).isError());
    QCoreApplication::processEvents();

    save(path, ".pragma library\nconst offset = 123\n");
    REQUIRE(QTest::qWaitFor(
      [&] {
          QQmlComponent repaired(&engine, url);
          if (!repaired.isReady()) {
              return false;
          }
          const std::unique_ptr<QObject> item(repaired.create());
          return item && item->property("result").toInt() == 123;
      },
      4000));
}

TEST_CASE("A shared script and its QML consumers can change in either order",
          "[ThemeHotReload]")
{
    QTemporaryDir directory;
    const auto palette = directory.filePath("palette.js");
    const auto caption = directory.filePath("Caption.qml");
    const auto screen = directory.filePath("Screen.qml");
    save(palette, ".pragma library\nfunction color() { return 'red' }\n");
    save(caption,
         "import QtQuick\nimport \"palette.js\" as Palette\n"
         "Text { text: Palette.color() }\n");
    save(directory.filePath("Badge.qml"),
         "import QtQuick\nimport \"palette.js\" as Palette\n"
         "Text { text: Palette.color() }\n");
    save(screen, R"(
import QtQuick
import "palette.js" as Palette
Item {
    property string label: Palette.color()
    property alias text: caption.text
    property Component badge: Component { Badge {} }
    property Text opened
    function open() { opened = badge.createObject(this) }
    Caption { id: caption }
}
)");
    QQmlEngine engine;
    themes::enableHotReload(engine, { QUrl::fromLocalFile(directory.path()) });
    QQmlComponent cached(&engine, QUrl::fromLocalFile(screen));
    INFO(cached.errorString().toStdString());
    REQUIRE(cached.isReady());
    auto item = std::unique_ptr<QObject>{ cached.create() };
    REQUIRE(item);
    const auto matches = [&](const QString& label, const QString& text) {
        return item->property("label").toString() == label &&
               item->property("text").toString() == text;
    };
    REQUIRE(matches("red", "red"));
    QCoreApplication::processEvents();

    save(caption,
         "import QtQuick\nimport \"palette.js\" as Palette\n"
         "Text { text: Palette.color().toUpperCase() }\n");
    save(palette, ".pragma library\nfunction color() { return 'blue' }\n");
    REQUIRE(QTest::qWaitFor([&] { return matches("blue", "BLUE"); }, 4000));
    // Badge was compiled but had no live instance during the edit.
    REQUIRE(QMetaObject::invokeMethod(item.get(), "open"));
    auto* opened = item->property("opened").value<QObject*>();
    REQUIRE(opened);
    CHECK(opened->property("text").toString() == "blue");
    engine.collectGarbage();
    save(palette, ".pragma library\nfunction color() { return 'green' }\n");
    REQUIRE(QTest::qWaitFor([&] { return matches("green", "GREEN"); }, 4000));
    CHECK(opened->property("text").toString() == "green");
}
