#include "support/PendingReply.h"

#include <catch2/catch_test_macros.hpp>

#include <QCoreApplication>
#include <QEventLoop>
#include <QJSEngine>
#include <QMetaObject>
#include <QObject>
#include <QPoint>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QUrl>

#include <memory>
#include <optional>

namespace {

void
ensureCoreApplication()
{
    static int argc = 1;
    static char appName[] = "RhythmGame_test";
    static char* argv[] = { appName, nullptr };
    if (QCoreApplication::instance() == nullptr) {
        [[maybe_unused]] static auto* app = new QCoreApplication(argc, argv);
    }
}

class ReplyFactory final : public QObject
{
    Q_OBJECT

  public:
    Q_INVOKABLE support::PendingReply* start()
    {
        source.emplace(this);
        return source->reply();
    }

    std::optional<support::PendingReplySource<int>> source;
};

class DestructionProbe final : public QObject
{
  public:
    explicit DestructionProbe(bool* initialDestroyed)
      : destroyed(initialDestroyed)
    {
    }

    ~DestructionProbe() override { *destroyed = true; }

  private:
    bool* destroyed;
};

} // namespace

TEST_CASE("PendingReply exposes one terminal result", "[PendingReply]")
{
    ensureCoreApplication();
    QObject owner;
    support::PendingReplySource<int> source(&owner);
    auto* reply = source.reply();
    REQUIRE(reply);
    int finishedCount = 0;
    QObject::connect(
      reply, &support::PendingReply::finished, [&] { ++finishedCount; });

    CHECK_FALSE(reply->isResultAvailable());
    CHECK_FALSE(reply->isSuccessful());
    CHECK_FALSE(reply->value().isValid());

    REQUIRE(source.succeed(42));
    CHECK(reply->isResultAvailable());
    CHECK(reply->isSuccessful());
    CHECK(reply->value().toInt() == 42);
    CHECK(finishedCount == 1);
    CHECK_FALSE(source.fail());
    reply->cancel();
    CHECK(finishedCount == 1);
    delete reply;
}

TEST_CASE("Owned reply values survive independent QML references",
          "[PendingReply][ownership]")
{
    ensureCoreApplication();
    QJSEngine engine;
    support::PendingReplySource<QObject*> source(nullptr);
    QPointer<support::PendingReply> reply = source.reply();
    auto object = std::make_unique<QObject>();
    object->setObjectName("retained score");
    QPointer<QObject> result = object.get();

    SECTION("reply is exposed before settlement")
    {
        engine.globalObject().setProperty("request", engine.newQObject(reply));
        REQUIRE(source.succeed(std::move(object)));
    }
    SECTION("reply is exposed after settlement")
    {
        REQUIRE(source.succeed(std::move(object)));
        engine.globalObject().setProperty("request", engine.newQObject(reply));
    }
    auto* settled = reply.data();
    REQUIRE(settled != nullptr);
    CHECK(settled->value().value<QObject*>() == result);
    CHECK(engine.evaluate("request.value.objectName").toString() ==
          "retained score");
    engine.collectGarbage();
    CHECK(result);
    const auto delivered = engine.evaluate(
      "var score; request.then(value => score = value); score.objectName");
    INFO(delivered.toString().toStdString());
    REQUIRE_FALSE(delivered.isError());
    CHECK(delivered.toString() == "retained score");
    engine.evaluate("request = null;");
    for (int i = 0; i < 3; ++i) {
        engine.collectGarbage();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    CHECK(reply.isNull());
    REQUIRE(result);
    CHECK(engine.evaluate("score.objectName").toString() == "retained score");
    engine.evaluate("score = null;");
    for (int i = 0; i < 3; ++i) {
        engine.collectGarbage();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    CHECK(result.isNull());
}

TEST_CASE("Unconsumed and rejected owned reply values are reclaimed",
          "[PendingReply][ownership]")
{
    ensureCoreApplication();
    support::PendingReplySource<QObject*> source(nullptr);
    auto* reply = source.reply();
    auto object = std::make_unique<QObject>();
    QPointer<QObject> result = object.get();
    SECTION("native reply owns an unconsumed result")
    {
        REQUIRE(source.succeed(std::move(object)));
        delete reply;
    }
    SECTION("cancellation rejects and destroys the result")
    {
        reply->cancel();
        CHECK_FALSE(source.succeed(std::move(object)));
        delete reply;
    }
    SECTION("a finished handler destroys the reply")
    {
        QObject::connect(
          reply, &support::PendingReply::finished, [reply] { delete reply; });
        REQUIRE(source.succeed(std::move(object)));
    }
    CHECK(result.isNull());
}

TEST_CASE("PendingReply accepts queued producer completion",
          "[PendingReply][async]")
{
    ensureCoreApplication();

    SECTION("success")
    {
        QObject owner;
        support::PendingReplySource<int> source(&owner);
        auto* reply = source.reply();
        QEventLoop loop;
        QObject::connect(
          reply, &support::PendingReply::finished, &loop, &QEventLoop::quit);
        QMetaObject::invokeMethod(
          QCoreApplication::instance(),
          [source] { (void)source.succeed(17); },
          Qt::QueuedConnection);

        loop.exec();

        CHECK(reply->isSuccessful());
        CHECK(reply->value().toInt() == 17);
        delete reply;
    }

    SECTION("failure")
    {
        QObject owner;
        support::PendingReplySource<int> source(&owner);
        auto* reply = source.reply();
        QEventLoop loop;
        QObject::connect(
          reply, &support::PendingReply::finished, &loop, &QEventLoop::quit);
        QMetaObject::invokeMethod(
          QCoreApplication::instance(),
          [source] { (void)source.fail(); },
          Qt::QueuedConnection);

        loop.exec();

        CHECK_FALSE(reply->isSuccessful());
        CHECK_FALSE(reply->value().isValid());
        delete reply;
    }
}

TEST_CASE("PendingReply converts gadget and object values for JavaScript",
          "[PendingReply][qml]")
{
    ensureCoreApplication();

    SECTION("registered gadget")
    {
        QObject owner;
        support::PendingReplySource<QPoint> source(&owner);
        auto* reply = source.reply();
        QJSEngine engine;
        engine.globalObject().setProperty("reply", engine.newQObject(reply));
        engine.evaluate(
          "var received = -1;"
          "reply.then(function(value) { received = value.x + value.y; });");

        REQUIRE(source.succeed(QPoint(4, 7)));
        CHECK(engine.globalObject().property("received").toInt() == 11);
    }

    SECTION("QObject pointer")
    {
        QObject owner;
        QObject payload;
        payload.setObjectName(QStringLiteral("payload"));
        support::PendingReplySource<QObject*> source(&owner);
        auto* reply = source.reply();
        QJSEngine engine;
        engine.globalObject().setProperty("reply", engine.newQObject(reply));
        engine.evaluate(
          "var received = '';"
          "reply.then(function(value) { received = value.objectName; });");

        REQUIRE(source.succeed(&payload));
        CHECK(engine.globalObject().property("received").toString() ==
              QStringLiteral("payload"));
    }
}

TEST_CASE("PendingReply invokes callbacks registered after completion",
          "[PendingReply][qml]")
{
    ensureCoreApplication();
    QObject owner;
    support::PendingReplySource<int> source(&owner);
    auto* reply = source.reply();
    REQUIRE(source.succeed(9));

    QJSEngine engine;
    engine.globalObject().setProperty("reply", engine.newQObject(reply));
    engine.evaluate("var received = -1;"
                    "reply.then(function(value) { received = value; });");

    CHECK(engine.globalObject().property("received").toInt() == 9);
}

TEST_CASE("PendingReply failure works before or after callback registration",
          "[PendingReply][qml]")
{
    ensureCoreApplication();

    SECTION("callback registered before failure")
    {
        QObject owner;
        support::PendingReplySource<int> source(&owner);
        auto* reply = source.reply();
        QJSEngine engine;
        engine.globalObject().setProperty("reply", engine.newQObject(reply));
        engine.evaluate(
          "var failureCount = 0;"
          "reply.then(undefined, function() { ++failureCount; });");

        REQUIRE(source.fail());
        CHECK(engine.globalObject().property("failureCount").toInt() == 1);
        reply->cancel();
        CHECK(engine.globalObject().property("failureCount").toInt() == 1);
    }

    SECTION("callback registered after failure")
    {
        QObject owner;
        support::PendingReplySource<int> source(&owner);
        auto* reply = source.reply();
        REQUIRE(source.fail());
        QJSEngine engine;
        engine.globalObject().setProperty("reply", engine.newQObject(reply));
        engine.evaluate(
          "var failureCount = 0;"
          "reply.then(undefined, function() { ++failureCount; });");

        CHECK(engine.globalObject().property("failureCount").toInt() == 1);
    }
}

TEST_CASE("PendingReply replaces callbacks registered while pending",
          "[PendingReply][qml]")
{
    ensureCoreApplication();
    QObject owner;
    support::PendingReplySource<int> source(&owner);
    auto* reply = source.reply();
    QJSEngine engine;
    engine.globalObject().setProperty("reply", engine.newQObject(reply));
    engine.evaluate("var first = 0;"
                    "var second = 0;"
                    "reply.then(function() { ++first; });"
                    "reply.then(function() { ++second; });");

    REQUIRE(source.succeed(1));
    CHECK(engine.globalObject().property("first").toInt() == 0);
    CHECK(engine.globalObject().property("second").toInt() == 1);
}

TEST_CASE("PendingReply leaves callback exceptions on the script engine",
          "[PendingReply][qml]")
{
    ensureCoreApplication();
    QObject owner;
    support::PendingReplySource<int> source(&owner);
    auto* reply = source.reply();
    QJSEngine engine;
    engine.globalObject().setProperty("reply", engine.newQObject(reply));
    engine.evaluate(
      "reply.then(function() { throw new Error('callback failed'); });");

    REQUIRE(source.succeed(1));
    REQUIRE(engine.hasError());
    static_cast<void>(engine.catchError());
}

TEST_CASE("PendingReply cancellation is terminal and uses failure callback",
          "[PendingReply][cancel]")
{
    ensureCoreApplication();
    QObject owner;
    support::PendingReplySource<int> source(&owner);
    auto* reply = source.reply();
    int cancellationCount = 0;
    source.setCancellationHandler([&] { ++cancellationCount; });

    QJSEngine engine;
    engine.globalObject().setProperty("reply", engine.newQObject(reply));
    engine.evaluate("var successCount = 0;"
                    "var failureCount = 0;"
                    "reply.then(function() { ++successCount; },"
                    "           function() { ++failureCount; });");

    reply->cancel();
    reply->cancel();

    CHECK(source.stopToken().stop_requested());
    CHECK(reply->isResultAvailable());
    CHECK_FALSE(reply->isSuccessful());
    CHECK_FALSE(reply->value().isValid());
    CHECK(cancellationCount == 1);
    CHECK(engine.globalObject().property("successCount").toInt() == 0);
    CHECK(engine.globalObject().property("failureCount").toInt() == 1);
    CHECK_FALSE(source.succeed(42));
    CHECK_FALSE(source.fail());
}

TEST_CASE("PendingReply invokes a late cancellation handler immediately",
          "[PendingReply][cancel]")
{
    ensureCoreApplication();
    QObject owner;
    support::PendingReplySource<int> source(&owner);
    source.reply()->cancel();
    int cancellationCount = 0;

    source.setCancellationHandler([&] { ++cancellationCount; });

    CHECK(cancellationCount == 1);
    delete source.reply();
}

TEST_CASE("PendingReply cancellation uses the latest stage handler",
          "[PendingReply][cancel]")
{
    ensureCoreApplication();
    QObject owner;
    support::PendingReplySource<int> source(&owner);
    int firstStageCount = 0;
    int secondStageCount = 0;
    source.setCancellationHandler([&] { ++firstStageCount; });
    source.setCancellationHandler([&] { ++secondStageCount; });

    source.reply()->cancel();

    CHECK(firstStageCount == 0);
    CHECK(secondStageCount == 1);
    delete source.reply();
}

TEST_CASE("PendingReply detaches before cancellation destroys its producer",
          "[PendingReply][cancel][lifetime]")
{
    ensureCoreApplication();
    auto owner = std::make_unique<QObject>();
    support::PendingReplySource<int> source(owner.get());
    auto* reply = source.reply();
    source.setCancellationHandler([&] { owner.reset(); });

    reply->cancel();

    CHECK_FALSE(owner);
    CHECK(source.reply() == reply);
    CHECK(reply->isResultAvailable());
    CHECK_FALSE(reply->isSuccessful());
    delete reply;
}

TEST_CASE("PendingReply detaches before a stop callback destroys its producer",
          "[PendingReply][cancel][lifetime]")
{
    ensureCoreApplication();
    auto owner = std::make_unique<QObject>();
    support::PendingReplySource<int> source(owner.get());
    auto* reply = source.reply();
    std::stop_callback cancellation(source.stopToken(), [&] { owner.reset(); });

    reply->cancel();

    CHECK_FALSE(owner);
    CHECK(source.reply() == reply);
    CHECK(reply->isResultAvailable());
    CHECK_FALSE(reply->isSuccessful());
    delete reply;
}

TEST_CASE("PendingReply producer destruction requests cancellation",
          "[PendingReply][lifetime]")
{
    ensureCoreApplication();
    std::optional<support::PendingReplySource<int>> source;
    int cancellationCount = 0;
    {
        auto owner = std::make_unique<QObject>();
        source.emplace(owner.get());
        source->setCancellationHandler([&] { ++cancellationCount; });
        REQUIRE(source->reply() != nullptr);
    }

    CHECK(source->reply() == nullptr);
    CHECK(source->stopToken().stop_requested());
    CHECK(cancellationCount == 1);
}

TEST_CASE(
  "PendingReply preserves its terminal callback across finished reentry",
  "[PendingReply][qml]")
{
    ensureCoreApplication();
    QObject owner;
    support::PendingReplySource<int> source(&owner);
    auto* reply = source.reply();
    QJSEngine engine;
    engine.globalObject().setProperty("reply", engine.newQObject(reply));
    engine.evaluate("var first = 0;"
                    "var second = 0;"
                    "reply.then(function() { ++first; });");
    QObject::connect(reply, &support::PendingReply::finished, [&] {
        engine.evaluate("reply.then(function() { ++second; });");
    });

    REQUIRE(source.succeed(1));

    CHECK(engine.globalObject().property("first").toInt() == 1);
    CHECK(engine.globalObject().property("second").toInt() == 1);
}

TEST_CASE("PendingReply lets producers clean up rejected pointer results",
          "[PendingReply][lifetime]")
{
    ensureCoreApplication();
    QObject owner;
    support::PendingReplySource<QObject*> source(&owner);
    source.reply()->cancel();
    bool destroyed = false;
    auto* value = new DestructionProbe(&destroyed);

    if (!source.succeed(value)) {
        delete value;
    }

    CHECK(destroyed);
    delete source.reply();
}

TEST_CASE("PendingReply is returned to JavaScript as a cancellable object",
          "[PendingReply][qml]")
{
    ensureCoreApplication();
    ReplyFactory factory;
    QJSEngine engine;
    QQmlEngine::setObjectOwnership(&factory, QQmlEngine::CppOwnership);
    engine.globalObject().setProperty("factory", engine.newQObject(&factory));

    const auto result = engine.evaluate(
      "var reply = factory.start();"
      "var failed = 0;"
      "reply.then(undefined, function() { ++failed; });"
      "reply.cancel();"
      "reply.resultAvailable && !reply.success && failed === 1;");

    REQUIRE_FALSE(result.isError());
    CHECK(result.toBool());
    REQUIRE(factory.source.has_value());
    CHECK(factory.source->stopToken().stop_requested());
}

TEST_CASE("PendingReplyGroup owns replies through one QML lifetime",
          "[PendingReply][qml][group]")
{
    ensureCoreApplication();
    auto engine = QQmlEngine{};
    const auto sourcePath =
      QString::fromUtf8(RHYTHMGAME_SOURCE_DIR) +
      QStringLiteral("/RhythmGameQml/PendingReplyGroup.qml");
    auto component = QQmlComponent{ &engine, QUrl::fromLocalFile(sourcePath) };
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    auto group = std::unique_ptr<QObject>{ component.create() };
    REQUIRE(group);
    engine.globalObject().setProperty("group", engine.newQObject(group.get()));

    SECTION("finished replies are forgotten")
    {
        ReplyFactory factory;
        auto* reply = factory.start();
        QQmlEngine::setObjectOwnership(reply, QQmlEngine::CppOwnership);
        engine.globalObject().setProperty("reply", engine.newQObject(reply));

        CHECK(
          engine.evaluate("group.track(reply); group.count === 1;").toBool());
        REQUIRE(factory.source->succeed(5));
        CHECK(engine.evaluate("group.count === 0;").toBool());
        delete reply;
    }

    SECTION("cancelling the group cancels every reply")
    {
        ReplyFactory firstFactory;
        ReplyFactory secondFactory;
        auto* first = firstFactory.start();
        auto* second = secondFactory.start();
        QQmlEngine::setObjectOwnership(first, QQmlEngine::CppOwnership);
        QQmlEngine::setObjectOwnership(second, QQmlEngine::CppOwnership);
        engine.globalObject().setProperty("first", engine.newQObject(first));
        engine.globalObject().setProperty("second", engine.newQObject(second));

        CHECK(engine
                .evaluate(
                  "group.track(first); group.track(second); group.count === 2;")
                .toBool());
        CHECK(
          engine
            .evaluate("group.cancelAll(); group.count === 0"
                      " && first.resultAvailable && second.resultAvailable;")
            .toBool());
        REQUIRE(firstFactory.source.has_value());
        REQUIRE(secondFactory.source.has_value());
        CHECK(firstFactory.source->stopToken().stop_requested());
        CHECK(secondFactory.source->stopToken().stop_requested());
        delete first;
        delete second;
    }
}

TEST_CASE("Late QML exposure preserves an explicitly transferred native owner",
          "[PendingReply][ownership]")
{
    ensureCoreApplication();
    QObject owner;
    support::PendingReplySource<QObject*> source(nullptr);
    QPointer<QObject> result = new QObject;
    REQUIRE(source.succeed(std::unique_ptr<QObject>(result)));
    result->setParent(&owner);
    QJSEngine engine;
    auto* reply = source.reply();
    QQmlEngine::setObjectOwnership(reply, QQmlEngine::CppOwnership);
    engine.globalObject().setProperty("request", engine.newQObject(reply));
    REQUIRE_FALSE(engine.evaluate("request.value.objectName").isError());
    CHECK(result->parent() == &owner);
    delete result;
    CHECK_FALSE(reply->value().isValid());
    delete reply;
}

#include "PendingReply.test.moc"
