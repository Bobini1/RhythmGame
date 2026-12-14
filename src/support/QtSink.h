//
// Created by PC on 14/08/2025.
//

#ifndef RHYTHMGAME_QTSINK_H
#define RHYTHMGAME_QTSINK_H

#include <QObject>
#include <mutex>
#include <spdlog/logger.h>
#include <spdlog/sinks/base_sink.h>
#include <spdlog/details/log_msg.h>
#include <spdlog/details/synchronous_factory.h>

namespace support {

template<typename Mutex>
class QtSink : public spdlog::sinks::base_sink<Mutex>
{
  public:
    QtSink(QObject* qtObject, std::string metaMethod)
      : target(qtObject)
      , method(std::move(metaMethod))
    {
        if (target == nullptr) {
            spdlog::throw_spdlog_ex("qt_sink: qt_object is null");
        }
    }

    ~QtSink() override = default;

  protected:
    void sink_it_(const spdlog::details::log_msg& msg) override
    {
        spdlog::memory_buf_t formatted;
        spdlog::sinks::base_sink<Mutex>::formatter_->format(msg, formatted);
        const auto str =
          spdlog::string_view_t(formatted.data(), formatted.size());
        QMetaObject::invokeMethod(
          target,
          method.c_str(),
          Qt::AutoConnection,
          Q_ARG(QString,
                QString::fromUtf8(str.data(), static_cast<int>(str.size()))
                  .trimmed()));
    }

    void flush_() override {}

  private:
    QObject* target = nullptr;
    std::string method;
};

using QtSinkMt = QtSink<std::mutex>;

template<typename Factory = spdlog::synchronous_factory>
inline std::shared_ptr<spdlog::logger>
qtLoggerMt(const std::string& loggerName,
           QObject* qtObject,
           const std::string& metaMethod)
{
    return Factory::template create<QtSinkMt>(loggerName, qtObject, metaMethod);
}

} // namespace support

#endif // RHYTHMGAME_QTSINK_H
