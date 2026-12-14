//
// Created by bobini on 10.10.23.
//

#include "Bga.h"
#include <QVideoFrameFormat>
gameplay::Bga::Bga(
  std::vector<std::pair<std::chrono::nanoseconds, QMediaPlayer*>>
    initialVideoFiles,
  std::vector<std::pair<std::chrono::nanoseconds, QVideoFrame*>> initialImages,
  QObject* parent)
  : QObject(parent)
  , videoFiles(std::move(initialVideoFiles))
  , images(std::move(initialImages))
{
}

auto
getEmptyVideoFrame() -> QVideoFrame*
{
    static auto frame = []() {
        auto format = QVideoFrameFormat{ QSize{ 256, 256 },
                                         QVideoFrameFormat::Format_RGBA8888 };
        auto currentFrame = QVideoFrame{ format };
        currentFrame.map(QVideoFrame::WriteOnly);
        auto* data = currentFrame.bits(0);
        for (int i = 0; i < 256 * 256; i++) {
            data[i * 4 + 0] = 0;
            data[i * 4 + 1] = 0;
            data[i * 4 + 2] = 0;
            data[i * 4 + 3] = 255;
        }
        currentFrame.unmap();
        return currentFrame;
    }();
    return &frame;
}

auto
gameplay::Bga::getVideoSink() const -> QVideoSink*
{
    return videoSink;
}
void
gameplay::Bga::setVideoSink(QVideoSink* newVideoSink)
{
    if (videoSink != newVideoSink) {
        if (playedVideo != nullptr) {
            playedVideo->setVideoOutput(newVideoSink);
        } else if (newVideoSink != nullptr) {
            newVideoSink->setVideoFrame(displayedFrame);
        }
        videoSink = newVideoSink;
        emit videoSinkChanged();
    }
}
// LR2 skins can draw the same layer in several destinations. Keep the
// decoder attached to one sink while individual destinations come and go.
void
gameplay::Bga::addVideoSink(QVideoSink* output)
{
    if ((output == nullptr) || outputs.contains(output)) {
        return;
    }
    if (sharedSink == nullptr) {
        sharedSink = new QVideoSink(this);
    }
    if (outputs.isEmpty()) {
        setVideoSink(sharedSink);
    }
    outputs.insert(output,
                   connect(output, &QObject::destroyed, this, [this, output] {
                       outputs.remove(output);
                       if (outputs.isEmpty() && videoSink == sharedSink) {
                           setVideoSink(nullptr);
                       }
                   }));
    connect(sharedSink,
            &QVideoSink::videoFrameChanged,
            output,
            &QVideoSink::setVideoFrame);
    output->setVideoFrame(sharedSink->videoFrame());
}

void
gameplay::Bga::removeVideoSink(QVideoSink* output)
{
    if (!outputs.contains(output)) {
        return;
    }
    disconnect(outputs.take(output));
    disconnect(sharedSink,
               &QVideoSink::videoFrameChanged,
               output,
               &QVideoSink::setVideoFrame);
    if (outputs.isEmpty() && videoSink == sharedSink) {
        setVideoSink(nullptr);
    }
}

void
gameplay::Bga::update(std::chrono::nanoseconds offsetFromStart)
{
    if (videoSink == nullptr) {
        return;
    }
    const auto offset = offsetFromStart;

    auto lastApplicableVideo = videoFiles.end();
    while (currentVideoFile != videoFiles.end() &&
           currentVideoFile->first < offset) {
        lastApplicableVideo = currentVideoFile;
        ++currentVideoFile;
    }
    if (lastApplicableVideo != videoFiles.end()) {
        if (playedVideo != nullptr) {
            playedVideo->stop();
            playedVideo->setVideoOutput(nullptr);
        }
        lastApplicableVideo->second->stop();
        lastApplicableVideo->second->setVideoOutput(videoSink);
        if (lastApplicableVideo->second->isSeekable()) {
            lastApplicableVideo->second->setPosition(
              (offset - lastApplicableVideo->first).count() / 1000000);
        }
        lastApplicableVideo->second->play();
        playedVideo = lastApplicableVideo->second;
    }

    auto lastApplicableImage = images.end();
    while (currentImage != images.end() && currentImage->first < offset) {
        lastApplicableImage = currentImage;
        ++currentImage;
    }
    if (lastApplicableImage != images.end()) {
        if (playedVideo != nullptr) {
            playedVideo->stop();
            playedVideo->setVideoOutput(nullptr);
            playedVideo = nullptr;
        }
        displayedFrame = lastApplicableImage->second != nullptr
                           ? *lastApplicableImage->second
                           : *getEmptyVideoFrame();
        videoSink->setVideoFrame(displayedFrame);
    }
}
gameplay::BgaContainer::BgaContainer(
  QList<Bga*> initialLayers,
  std::vector<QMediaPlayer*> initialVideoFiles,
  std::vector<std::unique_ptr<QVideoFrame>> initialImages,
  QObject* parent)
  : QObject(parent)
  , layers(std::move(initialLayers))
  , videoFiles(std::move(initialVideoFiles))
  , images(std::move(initialImages))
{
    for (auto& bga : this->layers) {
        bga->setParent(this);
    }
    for (auto& videoFile : this->videoFiles) {
        videoFile->setParent(this);
    }
    getEmptyVideoFrame();
}
auto
gameplay::BgaContainer::getLayers() const -> const QList<Bga*>&
{
    return layers;
}
void
gameplay::BgaContainer::update(std::chrono::nanoseconds offsetFromStart)
{
    for (auto& bga : layers) {
        bga->update(offsetFromStart);
    }
}
