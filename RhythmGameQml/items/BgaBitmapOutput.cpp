#include "BgaBitmapOutput.h"

#include <QQuickWindow>
#include <QSGImageNode>
#include <algorithm>
#include <list>
#include <memory>
#include <utility>

namespace qml::items {
namespace {

// The chart keeps its decoded frames alive. Keep recently displayed textures
// on the render thread, scoped to this node and its scene graph.
class BitmapNode final : public QSGNode
{
    struct Entry
    {
        QVideoFrame frame;
        std::unique_ptr<QSGTexture> texture;
        qint64 bytes;
    };
    std::list<Entry> textures;
    qint64 bytes = 0;
    QSGImageNode* image;

  public:
    explicit BitmapNode(QQuickWindow* window)
      : image(window->createImageNode())
    {
        image->setFiltering(QSGTexture::Linear);
        appendChildNode(image);
    }

    ~BitmapNode() override { delete image; }

    bool display(QVideoFrame frame, QQuickWindow* window, const QRectF& rect)
    {
        const auto found = std::ranges::find(textures, frame, &Entry::frame);
        if (found != textures.end()) {
            textures.splice(textures.begin(), textures, found);
        } else {
            if (!frame.map(QVideoFrame::ReadOnly)) {
                return false;
            }
            const auto format = QVideoFrameFormat::imageFormatFromPixelFormat(
              frame.pixelFormat());
            const QImage pixels(std::as_const(frame).bits(0),
                                frame.width(),
                                frame.height(),
                                frame.bytesPerLine(0),
                                format);
            // The texture may upload on a later render pass, after unmap().
            auto texture = std::unique_ptr<QSGTexture>(
              window->createTextureFromImage(pixels.copy()));
            frame.unmap();
            if (!texture) {
                return false;
            }
            const auto cost =
              static_cast<qint64>(frame.width()) * frame.height() * 4;
            textures.push_front({ std::move(frame), std::move(texture), cost });
            bytes += cost;
        }
        if (image->texture() != textures.front().texture.get()) {
            image->setTexture(textures.front().texture.get());
        }
        image->setRect(rect);
        constexpr qint64 budget = 32LL * 1024 * 1024;
        while (bytes > budget && textures.size() > 1) {
            bytes -= textures.back().bytes;
            textures.pop_back();
        }
        return true;
    }
};
}

BgaBitmapOutput::BgaBitmapOutput(QQuickItem* parent)
  : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    connect(&sink,
            &QVideoSink::videoFrameChanged,
            this,
            [this](const QVideoFrame& next) {
                frame = next;
                setImplicitSize(next.isValid() ? next.width() : 0,
                                next.isValid() ? next.height() : 0);
                update();
            });
}

auto
BgaBitmapOutput::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*)
  -> QSGNode*
{
    auto* node = static_cast<BitmapNode*>(oldNode);
    if (frame.isValid() && !boundingRect().isEmpty()) {
        if (node == nullptr) {
            node = new BitmapNode(window());
        }
        if (node->display(frame, window(), boundingRect())) {
            return node;
        }
    }
    delete node;
    return nullptr;
}
} // namespace qml::items
