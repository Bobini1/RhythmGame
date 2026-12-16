//
// Created by bobini on 04.09.23.
//

#ifndef RHYTHMGAME_INIIMAGEPROVIDER_H
#define RHYTHMGAME_INIIMAGEPROVIDER_H

#include <QCache>
#include <QDateTime>
#include <QQuickImageProvider>
#include <mutex>
namespace qml::providers {

class IniImageProvider final : public QQuickImageProvider
{
    struct Sheet
    {
        QImage image;
        QHash<QString, QRect> frames;
        QDateTime imageModified;
        QDateTime iniModified;
    };
    QCache<QString, Sheet> sheets{ 96LL * 1024 * 1024 };
    std::mutex sheetsMutex;

  public:
    IniImageProvider();
    auto requestPixmap(const QString& id,
                       QSize* size,
                       const QSize& requestedSize) -> QPixmap override;
};

} // namespace qml::providers

#endif // RHYTHMGAME_INIIMAGEPROVIDER_H
