#include "cs15/model_manager.hpp"

#include <filesystem>
#include <iostream>

namespace cs15 {

namespace fs = std::filesystem;

std::unique_ptr<MdlFile> ModelManager::tryLoad(const std::string& fullPath) {
    if (!fs::exists(fullPath)) return nullptr;
    auto mdl = std::make_unique<MdlFile>();
    if (mdl->load(fullPath) && mdl->hasMeshes()) {
        loadedCount_++;
        return mdl;
    }
    return nullptr;
}

int ModelManager::loadFromGameDir(const std::string& gameDir) {
    std::string dir = gameDir;
    if (dir.empty()) {
        // Auto-detect standard local CS 1.5 asset locations
        for (const char* cand : {"assets/cs15_retail/cstrike", "cstrike", "../assets/cs15_retail/cstrike"}) {
            if (fs::exists(fs::path(cand) / "models")) {
                dir = cand;
                break;
            }
        }
    }
    if (dir.empty() || !fs::exists(fs::path(dir) / "models")) {
        return loadedCount_;
    }
    if (dir == loadedDir_ && loadedCount_ > 0) {
        return loadedCount_;
    }

    loadedDir_ = dir;
    loadedCount_ = 0;
    fs::path modelsDir = fs::path(dir) / "models";

    static const char* kCtNames[4] = {"urban", "gsg9", "sas", "gign"};
    static const char* kTNames[4]  = {"terror", "leet", "arctic", "guerilla"};

    for (int i = 0; i < 4; ++i) {
        ctModels_[size_t(i)] = tryLoad((modelsDir / "player" / kCtNames[i] / (std::string(kCtNames[i]) + ".mdl")).string());
        tModels_[size_t(i)]  = tryLoad((modelsDir / "player" / kTNames[i]  / (std::string(kTNames[i])  + ".mdl")).string());
    }
    vipModel_ = tryLoad((modelsDir / "player" / "vip" / "vip.mdl").string());

    hostage_ = tryLoad((modelsDir / "hostage.mdl").string());
    if (!hostage_) hostage_ = tryLoad((modelsDir / "hostage01.mdl").string());

    for (size_t i = 1; i < static_cast<size_t>(WeaponId::COUNT); ++i) {
        WeaponId wid = static_cast<WeaponId>(i);
        const char* code = getWeaponSpec(wid).codeName;
        if (!code || !code[0]) continue;

        std::string vFile = std::string("v_") + code + ".mdl";
        viewModels_[i] = tryLoad((modelsDir / vFile).string());

        // Prefer p_<weapon>.mdl for 3rd-person / world weapons (always present in cs15_retail)
        std::string pFile = std::string("p_") + code + ".mdl";
        std::string wFile = std::string("w_") + code + ".mdl";
        worldModels_[i] = tryLoad((modelsDir / pFile).string());
        if (!worldModels_[i]) {
            worldModels_[i] = tryLoad((modelsDir / wFile).string());
        }
    }

    if (loadedCount_ > 0) {
        std::cout << "[CS 1.5 Models] Loaded " << loadedCount_
                  << " GoldSrc StudioMDL (.mdl) models from " << modelsDir.string() << "\n";
    }
    return loadedCount_;
}

const MdlFile* ModelManager::playerModel(Team team, int modelClass, bool isVIP) const {
    if (isVIP && vipModel_) return vipModel_.get();
    int idx = std::max(0, modelClass) % 4;
    if (team == Team::CounterTerrorist) {
        if (ctModels_[size_t(idx)]) return ctModels_[size_t(idx)].get();
        for (const auto& m : ctModels_) if (m) return m.get();
    } else if (team == Team::Terrorist) {
        if (tModels_[size_t(idx)]) return tModels_[size_t(idx)].get();
        for (const auto& m : tModels_) if (m) return m.get();
    }
    return nullptr;
}

const MdlFile* ModelManager::viewModel(WeaponId id) const {
    size_t idx = static_cast<size_t>(id);
    if (idx >= viewModels_.size()) return nullptr;
    return viewModels_[idx].get();
}

const MdlFile* ModelManager::worldWeaponModel(WeaponId id) const {
    size_t idx = static_cast<size_t>(id);
    if (idx >= worldModels_.size()) return nullptr;
    return worldModels_[idx].get();
}

} // namespace cs15
