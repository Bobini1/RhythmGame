//
// Created by bobini on 14.09.23.
//

#ifndef RHYTHMGAME_SONGDBSCANNER_H
#define RHYTHMGAME_SONGDBSCANNER_H

#include "db/SqliteCppDb.h"
#include "charts/ChartDataFactory.h"
namespace library {

class SongAssetStore;

class SongDbScanner
{
    db::SqliteCppDb* db;
    SongAssetStore* assetStore;

  public:
    SongDbScanner(db::SqliteCppDb* dbArg, SongAssetStore* initialAssetStore);
    void scanDirectory(
      const std::filesystem::path& directory,
      const std::function<void(QString)>& updateCurrentScannedFolder,
      std::atomic_bool* stop) const;
};

} // namespace library

#endif // RHYTHMGAME_SONGDBSCANNER_H
