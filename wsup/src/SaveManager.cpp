#include "SaveManager.hpp"
#include <cstdio>
#include <sys/stat.h>

bool SaveManager::isCandidateSave(const std::string& path, const std::string& filename, size_t& outSize) {
    if (filename.find("shader") != std::string::npos || filename.find("SHADER") != std::string::npos) {
        return false;
    }

    struct stat st {};
    if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
        return false;
    }

    off_t s = st.st_size;
    bool knownSize = (s == 415232 || s == 483328 || s == 441856 || s == 445440 ||
                      s == 524288 || s == 131072 || s == 65536 || s == 32768 || s == 32816);
    if (!knownSize) {
        return false;
    }

    outSize = static_cast<size_t>(s);
    return true;
}

bool SaveManager::loadSave(const std::string& path, LoadedSave& outLoaded) {
    struct stat st {};
    if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
        return false;
    }

    size_t size = static_cast<size_t>(st.st_size);
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        return false;
    }

    std::vector<uint8_t> rawBuf(size);
    size_t totalRead = 0;
    while (totalRead < size) {
        size_t toRead = (size - totalRead > 16384) ? 16384 : (size - totalRead);
        size_t chunk = std::fread(rawBuf.data() + totalRead, 1, toRead, f);
        if (chunk == 0) {
            break;
        }
        totalRead += chunk;
    }
    std::fclose(f);

    if (totalRead != size) {
        return false;
    }

    // Keep rawBuf alive alongside sav so PKSM-Core never triggers PowerPC atomic refcount traps
    outLoaded.filePath = path;
    outLoaded.buffer   = std::move(rawBuf);

    std::shared_ptr<uint8_t[]> nonOwning(std::shared_ptr<void>{}, outLoaded.buffer.data());
    outLoaded.sav = pksm::Sav::getSave(nonOwning, size);

    if (!outLoaded.sav) {
        outLoaded.buffer.clear();
        return false;
    }

    return true;
}

std::string SaveManager::versionToName(pksm::GameVersion v) {
    switch (v) {
        case pksm::GameVersion::RD: return "Pokemon Red";
        case pksm::GameVersion::GN: return "Pokemon Green";
        case pksm::GameVersion::BU: return "Pokemon Blue";
        case pksm::GameVersion::YW: return "Pokemon Yellow";
        case pksm::GameVersion::GD: return "Pokemon Gold";
        case pksm::GameVersion::SV: return "Pokemon Silver";
        case pksm::GameVersion::C:  return "Pokemon Crystal";
        case pksm::GameVersion::R:  return "Pokemon Ruby";
        case pksm::GameVersion::S:  return "Pokemon Sapphire";
        case pksm::GameVersion::E:  return "Pokemon Emerald";
        case pksm::GameVersion::FR: return "Pokemon FireRed";
        case pksm::GameVersion::LG: return "Pokemon LeafGreen";
        case pksm::GameVersion::D:  return "Pokemon Diamond";
        case pksm::GameVersion::P:  return "Pokemon Pearl";
        case pksm::GameVersion::Pt: return "Pokemon Platinum";
        case pksm::GameVersion::HG: return "Pokemon HeartGold";
        case pksm::GameVersion::SS: return "Pokemon SoulSilver";
        case pksm::GameVersion::B:  return "Pokemon Black";
        case pksm::GameVersion::W:  return "Pokemon White";
        case pksm::GameVersion::B2: return "Pokemon Black 2";
        case pksm::GameVersion::W2: return "Pokemon White 2";
        case pksm::GameVersion::X:  return "Pokemon X";
        case pksm::GameVersion::Y:  return "Pokemon Y";
        case pksm::GameVersion::OR: return "Pokemon Omega Ruby";
        case pksm::GameVersion::AS: return "Pokemon Alpha Sapphire";
        case pksm::GameVersion::SN: return "Pokemon Sun";
        case pksm::GameVersion::MN: return "Pokemon Moon";
        case pksm::GameVersion::US: return "Pokemon Ultra Sun";
        case pksm::GameVersion::UM: return "Pokemon Ultra Moon";
        default:                    return "Unknown Save";
    }
}
