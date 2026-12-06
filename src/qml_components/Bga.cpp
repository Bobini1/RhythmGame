//
// Created by bobini on 10.10.23.
//

#include "Bga.h"
#include <QVideoFrameFormat>
qml_components::Bga::Bga(
  std::vector<std::pair<std::chrono::nanoseconds, QMediaPlayer*>> videoFiles,
  std::vector<std::pair<std::chrono::nanoseconds, QVideoFrame*>> images,
  QObject* parent)
  : QObject(parent)
  , videoFiles(std::move(videoFiles))
  , images(std::move(images))
{
}

auto
getEmptyVideoFrame() -> QVideoFrame*
{
    static auto frame = []() {
        auto format = QVideoFrameFormat{ QSize{ 256, 256 },
                                         QVideoFrameFormat::Format_RGBA8888 };
        auto frame = QVideoFrame{ format };
        frame.map(QVideoFrame::WriteOnly);
        auto* data = frame.bits(0);
        for (int i = 0; i < 256 * 256; i++) {
            data[i * 4 + 0] = 0;
            data[i * 4 + 1] = 0;
            data[i * 4 + 2] = 0;
            data[i * 4 + 3] = 255;
        }
        frame.unmap();
        return frame;
    }();
    return &frame;
}

auto
qml_components::Bga::getVideoSink() const -> QVideoSink*
{
    return videoSink;
}
void
qml_components::Bga::setVideoSink(QVideoSink* newVideoSink)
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
qml_components::Bga::addVideoSink(QVideoSink* output)
{
    if (!output || outputs.contains(output))
        return;
    if (!sharedSink)
        sharedSink = new QVideoSink(this);
    if (outputs.isEmpty())
        setVideoSink(sharedSink);
    outputs.insert(output,
                   connect(output, &QObject::destroyed, this, [this, output] {
                       outputs.remove(output);
                       if (outputs.isEmpty() && videoSink == sharedSink)
                           setVideoSink(nullptr);
                   }));
    connect(sharedSink,
            &QVideoSink::videoFrameChanged,
            output,
            &QVideoSink::setVideoFrame);
    output->setVideoFrame(sharedSink->videoFrame());
}

void
qml_components::Bga::removeVideoSink(QVideoSink* output)
{
    if (!outputs.contains(output))
        return;
    disconnect(outputs.take(output));
    disconnect(sharedSink,
               &QVideoSink::videoFrameChanged,
               output,
               &QVideoSink::setVideoFrame);
    if (outputs.isEmpty() && videoSink == sharedSink)
        setVideoSink(nullptr);
}

void
qml_components::Bga::update(std::chrono::nanoseconds offsetFromStart)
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
qml_components::BgaContainer::BgaContainer(
  QList<Bga*> layers,
  std::vector<QMediaPlayer*> videoFiles,
  std::vector<std::unique_ptr<QVideoFrame>> images,
  QObject* parent)
  : QObject(parent)
  , layers(std::move(layers))
  , videoFiles(std::move(videoFiles))
  , images(std::move(images))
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
qml_components::BgaContainer::getLayers() const -> const QList<Bga*>&
{
    return layers;
}
void
qml_components::BgaContainer::update(std::chrono::nanoseconds offsetFromStart)
{
    for (auto& bga : layers) {
        bga->update(offsetFromStart);
    }
}
