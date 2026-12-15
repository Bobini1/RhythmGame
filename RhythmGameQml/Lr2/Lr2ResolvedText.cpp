#include "Lr2ResolvedText.h"

namespace qml::lr2 {
Lr2ResolvedText::Lr2ResolvedText(QObject* parent)
  : QObject(parent)
{
}

Lr2ResolvedText::~Lr2ResolvedText()
{
    unregisterTextId();
}

Lr2ResolvedTextRegistry*
Lr2ResolvedText::registry() const
{
    return registryValue;
}

void
Lr2ResolvedText::setRegistry(Lr2ResolvedTextRegistry* value)
{
    if (registryValue == value) {
        return;
    }

    unregisterTextId();
    if (registryValue) {
        QObject::disconnect(registryDestroyedConnection);
    }
    registryValue = value;
    reconnectRegistry();
    registerTextId();
    syncFallbackText();
    emit registryChanged();
}

int
Lr2ResolvedText::sourceTextId() const
{
    return sourceTextIdValue;
}

void
Lr2ResolvedText::setSourceTextId(int value)
{
    if (sourceTextIdValue == value) {
        return;
    }

    unregisterTextId();
    sourceTextIdValue = value;
    registerTextId();
    syncFallbackText();
    emit sourceTextIdChanged();
}

bool
Lr2ResolvedText::isSearchText() const
{
    return searchText;
}

void
Lr2ResolvedText::setSearchText(bool value)
{
    if (searchText == value) {
        return;
    }

    searchText = value;
    updateText();
    emit searchTextChanged();
}

QString
Lr2ResolvedText::editingText() const
{
    return editingTextValue;
}

void
Lr2ResolvedText::setEditingText(const QString& value)
{
    if (editingTextValue == value) {
        return;
    }

    editingTextValue = value;
    updateText();
    emit editingTextChanged();
}

QString
Lr2ResolvedText::text() const
{
    return textValue;
}

void
Lr2ResolvedText::registerTextId()
{
    if (!registryValue || sourceTextIdValue < 0 ||
        registeredTextId == sourceTextIdValue) {
        return;
    }

    registryValue->retainTextId(sourceTextIdValue, this);
    registeredTextId = sourceTextIdValue;
}

void
Lr2ResolvedText::unregisterTextId()
{
    if (!registryValue || registeredTextId < 0) {
        registeredTextId = -1;
        return;
    }

    registryValue->releaseTextId(registeredTextId, this);
    registeredTextId = -1;
}

void
Lr2ResolvedText::reconnectRegistry()
{
    if (!registryValue) {
        fallbackText.clear();
        updateText();
        return;
    }

    registryDestroyedConnection =
      QObject::connect(registryValue, &QObject::destroyed, this, [this]() {
          registryValue = nullptr;
          registeredTextId = -1;
          fallbackText.clear();
          updateText();
          emit registryChanged();
      });
}

void
Lr2ResolvedText::syncFallbackText()
{
    auto* activeRegistry = registryValue.data();
    const QString nextText = activeRegistry != nullptr && sourceTextIdValue >= 0
                               ? activeRegistry->textFor(sourceTextIdValue)
                               : QString();
    setRegistryFallbackText(nextText);
}

void
Lr2ResolvedText::setRegistryFallbackText(const QString& text)
{
    if (fallbackText == text) {
        return;
    }
    fallbackText = text;
    updateText();
}

void
Lr2ResolvedText::updateText()
{
    const QString nextText = searchText && !editingTextValue.isEmpty()
                               ? editingTextValue
                               : fallbackText;
    if (textValue == nextText) {
        return;
    }

    textValue = nextText;
    emit textChanged();
}
} // namespace qml::lr2
