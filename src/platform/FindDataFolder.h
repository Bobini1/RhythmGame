//
// Created by bobini on 27.12.22.
//

#ifndef RHYTHMGAME_FINDDATAFOLDER_H
#define RHYTHMGAME_FINDDATAFOLDER_H
#include <filesystem>
namespace platform {
auto
findDataFolder() -> std::filesystem::path;
} // namespace platform
#endif // RHYTHMGAME_FINDDATAFOLDER_H
