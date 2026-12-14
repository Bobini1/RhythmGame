//
// Created by Codex on 30.03.2026.
//

#ifndef RHYTHMGAME_BEATORAJAREPLAYIMPORTER_H
#define RHYTHMGAME_BEATORAJAREPLAYIMPORTER_H

#include "ReplayImportOperation.h"

class QObject;

namespace profiles {
class Profile;
} // namespace profiles
namespace library {
class SongAssetStore;
} // namespace library

namespace scores::importers {

/**
 * @brief Imports beatoraja/LR2 replays on a worker thread.
 * @details Progress is queued to the existing main-thread operation. The caller
 * handles completion and exceptions after this function returns.
 */
void
startBeatorajaReplayImport(profiles::Profile* profile,
                           library::SongAssetStore* songAssetStore,
                           const QString& folderPath,
                           ReplayImportOperation* operation);

} // namespace scores::importers

#endif // RHYTHMGAME_BEATORAJAREPLAYIMPORTER_H
