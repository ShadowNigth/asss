#pragma once

#include "cs15/mdl_loader.hpp"
#include "cs15/weapons.hpp"

#include <array>
#include <memory>
#include <string>

namespace cs15 {

// Manages real Counter-Strike 1.5 GoldSrc StudioMDL (.mdl) models loaded from cstrike/models/
class ModelManager {
public:
    // Attempts to load all CS 1.5 player, hostage, viewmodel (v_*), and world weapon (p_*/w_*) models.
    // Returns number of .mdl files loaded.
    int loadFromGameDir(const std::string& gameDir);

    const MdlFile* playerModel(Team team, int modelClass, bool isVIP = false) const;
    const MdlFile* hostageModel() const { return hostage_.get(); }
    const MdlFile* viewModel(WeaponId id) const;
    const MdlFile* worldWeaponModel(WeaponId id) const;

    int loadedCount() const { return loadedCount_; }
    const std::string& loadedDir() const { return loadedDir_; }

private:
    std::unique_ptr<MdlFile> tryLoad(const std::string& fullPath);

    std::array<std::unique_ptr<MdlFile>, 4> ctModels_;
    std::array<std::unique_ptr<MdlFile>, 4> tModels_;
    std::unique_ptr<MdlFile> vipModel_;
    std::unique_ptr<MdlFile> hostage_;
    std::array<std::unique_ptr<MdlFile>, static_cast<size_t>(WeaponId::COUNT)> viewModels_;
    std::array<std::unique_ptr<MdlFile>, static_cast<size_t>(WeaponId::COUNT)> worldModels_;
    int loadedCount_ = 0;
    std::string loadedDir_;
};

} // namespace cs15
