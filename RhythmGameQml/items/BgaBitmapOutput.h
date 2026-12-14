#ifndef BGABITMAPOUTPUT_H
#define BGABITMAPOUTPUT_H

#include <QQuickItem>
#include <QVideoFrame>
#include <QVideoSink>

namespace qml::items {
class BgaBitmapOutput : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVideoSink* videoSink READ videoSink CONSTANT)

    QVideoSink sink;
    QVideoFrame frame;

  public:
    explicit BgaBitmapOutput(QQuickItem* parent = nullptr);
    auto videoSink() -> QVideoSink* { return &sink; }

    Q_INVOKABLE void clearOutput() { sink.setVideoFrame({}); }

  protected:
    auto updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*)
      -> QSGNode* override;
};
} // namespace qml::items

#endif
