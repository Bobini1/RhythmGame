//
// Created by PC on 12/04/2026.
//

#ifndef RHYTHMGAME_TIMINGWINDOWSFROMHASH_H
#define RHYTHMGAME_TIMINGWINDOWSFROMHASH_H
#include <QHash>
#include <QPair>
#include "gameplay/Judgement.h"
#include "gameplay/rules/TimingWindows.h"
namespace gameplay::rules {

auto
timingWindowsFromHash(
  const QHash<gameplay::Judgement, QPair<qint64, qint64>>& hash)
  -> gameplay::rules::TimingWindows;

} // namespace gameplay::rules

#endif // RHYTHMGAME_TIMINGWINDOWSFROMHASH_H
