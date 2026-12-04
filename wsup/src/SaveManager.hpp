#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "sav/Sav.hpp"
#include "enums/GameVersion.hpp"

struct LoadedSave {
    std::string filePath;
    std::vector<uint8_t> buffer;
    std::unique_ptr<pksm::Sav> sav;
};

class SaveManager {
public:
    static bool isCandidateSave(const std::string& path, const std::string& filename, size_t& outSize);
    static bool loadSave(const std::string& path, LoadedSave& outLoaded);
    static std::string versionToName(pksm::GameVersion version);
};
