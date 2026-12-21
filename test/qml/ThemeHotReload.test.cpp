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
    QSaveFile file(path);
    REQUIRE(file.open(QIODevice::WriteOnly));
    REQUIRE(file.write(contents) == contents.size());
    REQUIRE(file.commit());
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
