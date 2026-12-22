//
// Created by PC on 08/06/2025.
//

#include "QmlUtils.h"
#include "support/FolderName.h"

namespace qml {
auto
QmlUtilsAttached::qmlAttachedProperties(QObject* object) -> QmlUtilsAttached*
{
    return new QmlUtilsAttached(object);
}
QmlUtilsAttached::QmlUtilsAttached(QObject* parent)
  : QObject(parent)
{
}
auto
QmlUtilsAttached::themeName() const -> QString
{
    const auto* context = QQmlEngine::contextForObject(parent());
    auto themeName = QString{};
    while (context != nullptr) {
        const auto url = context->baseUrl();
        if (auto name = getThemeNameForRootFile(url); !name.isEmpty()) {
            themeName = name;
        }
        context = context->parentContext();
    }
    return themeName;
}
auto
QmlUtilsAttached::fileName() const -> QString
{
    const auto* context = QQmlEngine::contextForObject(parent());
    if (context != nullptr) {
        const auto url = context->baseUrl();
        return url.toLocalFile();
    }
    return {};
}
auto
QmlUtilsAttached::atlasPrefix(const QString& path) const -> QString
{
    QUrl url("image://ini/");
    url.setPath("/" + path);
    return url.toString(QUrl::FullyEncoded);
}
auto
QmlUtilsAttached::folderName(const QString& path) const -> QString
{
    return support::folderName(path);
}
void
QmlUtilsAttached::adopt(QObject* object) const
{
    if (object != nullptr) {
        object->setParent(parent());
    }
}
} // namespace qml
