#include "Lr2ResolvedTextRegistry.h"

#include "Lr2ResolvedText.h"

#include <algorithm>
#include <utility>

namespace qml::lr2 {
Lr2ResolvedTextRegistry::Lr2ResolvedTextRegistry(QObject* parent)
  : QObject(parent)
{
}

QList<int>
Lr2ResolvedTextRegistry::activeTextIds() const
{
    return currentActiveTextIds;
}

int
Lr2ResolvedTextRegistry::activeTextIdCount() const
{
    return static_cast<int>(currentActiveTextIds.size());
}

int
Lr2ResolvedTextRegistry::activeTextIdRevision() const
{
    return activeTextIdRevisionValue;
}

QString
Lr2ResolvedTextRegistry::textFor(int sourceTextId) const
{
    return texts.value(sourceTextId);
}

void
Lr2ResolvedTextRegistry::retainTextId(int sourceTextId,
                                      Lr2ResolvedText* listener)
{
    if (sourceTextId < 0) {
        return;
    }

    addTextListener(sourceTextId, listener);
    const int previousCount = refCounts.value(sourceTextId, 0);
    refCounts.insert(sourceTextId, previousCount + 1);
    if (previousCount == 0) {
        appendActiveTextId(sourceTextId);
    }
}

void
Lr2ResolvedTextRegistry::releaseTextId(int sourceTextId,
                                       Lr2ResolvedText* listener)
{
    if (sourceTextId < 0) {
        return;
    }

    removeTextListener(sourceTextId, listener);
    const int previousCount = refCounts.value(sourceTextId, 0);
    if (previousCount <= 1) {
        refCounts.remove(sourceTextId);
        texts.remove(sourceTextId);
        removeActiveTextId(sourceTextId);
        return;
    }
    refCounts.insert(sourceTextId, previousCount - 1);
}

void
Lr2ResolvedTextRegistry::setText(int sourceTextId, const QString& text)
{
    if (sourceTextId < 0) {
        return;
    }

    auto it = texts.constFind(sourceTextId);
    if (it != texts.constEnd() && it.value() == text) {
        return;
    }

    texts.insert(sourceTextId, text);
    notifyTextListeners(sourceTextId, text);
}

int
Lr2ResolvedTextRegistry::activeTextIdAt(int index) const
{
    return index >= 0 && index < currentActiveTextIds.size()
             ? currentActiveTextIds.at(index)
             : -1;
}

bool
Lr2ResolvedTextRegistry::isTextIdActive(int sourceTextId) const
{
    return sourceTextId >= 0 && refCounts.value(sourceTextId, 0) > 0;
}

void
Lr2ResolvedTextRegistry::queueAllTextRefresh()
{
    queuedTextRefreshAll = true;
    queuedTextRefreshIds.clear();
}

void
Lr2ResolvedTextRegistry::queueTextRefreshIds(const QList<int>& sourceTextIds)
{
    if (queuedTextRefreshAll) {
        return;
    }

    for (int id : sourceTextIds) {
        if (id >= 0) {
            queuedTextRefreshIds.insert(id);
        }
    }
}

bool
Lr2ResolvedTextRegistry::refreshQueuedTexts(const QJSValue& resolveText)
{
    if (!resolveText.isCallable()) {
        return false;
    }

    const QList<int> ids = takeQueuedTextRefreshIds();
    if (ids.isEmpty()) {
        return false;
    }

    // A callback may replace the resolver while this batch is being processed.
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
    QJSValue callback = resolveText;
    bool refreshed = false;
    for (int id : ids) {
        QJSValue text = callback.call(QJSValueList{ QJSValue(id) });
        if (text.isError()) {
            continue;
        }
        setText(id, text.toString());
        refreshed = true;
    }
    return refreshed;
}

void
Lr2ResolvedTextRegistry::appendActiveTextId(int sourceTextId)
{
    const auto insertIt =
      std::ranges::lower_bound(currentActiveTextIds, sourceTextId);
    currentActiveTextIds.insert(insertIt, sourceTextId);
    ++activeTextIdRevisionValue;
    emit activeTextIdsChanged();
}

void
Lr2ResolvedTextRegistry::removeActiveTextId(int sourceTextId)
{
    if (!currentActiveTextIds.removeOne(sourceTextId)) {
        return;
    }
    textListeners.remove(sourceTextId);
    ++activeTextIdRevisionValue;
    emit activeTextIdsChanged();
}

QList<int>
Lr2ResolvedTextRegistry::takeQueuedTextRefreshIds()
{
    if (queuedTextRefreshAll) {
        queuedTextRefreshAll = false;
        queuedTextRefreshIds.clear();
        return currentActiveTextIds;
    }

    QList<int> ids;
    ids.reserve(queuedTextRefreshIds.size());
    for (int id : std::as_const(queuedTextRefreshIds)) {
        if (isTextIdActive(id)) {
            ids.append(id);
        }
    }
    queuedTextRefreshIds.clear();
    std::ranges::sort(ids);
    return ids;
}

void
Lr2ResolvedTextRegistry::addTextListener(int sourceTextId,
                                         Lr2ResolvedText* listener)
{
    if (listener == nullptr) {
        return;
    }

    QList<QPointer<Lr2ResolvedText>>& listeners = textListeners[sourceTextId];
    for (const QPointer<Lr2ResolvedText>& existing : listeners) {
        if (existing == listener) {
            return;
        }
    }
    listeners.append(listener);
}

void
Lr2ResolvedTextRegistry::removeTextListener(int sourceTextId,
                                            Lr2ResolvedText* listener)
{
    if (listener == nullptr) {
        return;
    }

    auto it = textListeners.find(sourceTextId);
    if (it == textListeners.end()) {
        return;
    }
    auto& listeners = it.value();
    listeners.erase(std::ranges::remove_if(
                      listeners,
                      [listener](const QPointer<Lr2ResolvedText>& existing) {
                          return existing.isNull() || existing == listener;
                      })
                      .begin(),
                    listeners.end());
    if (it->isEmpty()) {
        textListeners.erase(it);
    }
}

void
Lr2ResolvedTextRegistry::notifyTextListeners(int sourceTextId,
                                             const QString& text)
{
    const QList<QPointer<Lr2ResolvedText>> listeners =
      textListeners.value(sourceTextId);
    for (const QPointer<Lr2ResolvedText>& listener : listeners) {
        if (auto* target = listener.data()) {
            target->setRegistryFallbackText(text);
        }
    }
}
} // namespace qml::lr2
