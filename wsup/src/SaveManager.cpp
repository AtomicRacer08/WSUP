#include "SaveManager.hpp"
#include <cstdio>
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>

namespace {
    bool ensureDirectoryExists(const std::string& dirPath) {
        std::string current;
        size_t start = 0;

        if (dirPath.rfind("fs:/vol/", 0) == 0) {
            size_t volEnd = dirPath.find('/', 8);
            if (volEnd == std::string::npos) return true;
            current = dirPath.substr(0, volEnd);
            start = volEnd + 1;
        }

        while (start <= dirPath.size()) {
            size_t slash = dirPath.find('/', start);
            std::string part = (slash == std::string::npos)
                ? dirPath.substr(start)
                : dirPath.substr(start, slash - start);

            if (!part.empty()) {
                current += "/" + part;
                struct stat st {};
                if (stat(current.c_str(), &st) != 0) {
                    if (mkdir(current.c_str(), 0777) != 0) {
                        return false;
                    }
                }
            }
            if (slash == std::string::npos) break;
            start = slash + 1;
        }
        return true;
    }

    std::string sanitizeFilenamePart(const std::string& input) {
        std::string out;
        for (char c : input) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '-' || c == '_') {
                out.push_back(c);
            } else if (c == ' ') {
                out.push_back('_');
            }
        }
        return out.empty() ? "Trainer" : out;
    }

    bool copyFileAtomic(const std::string& srcPath, const std::string& dstPath) {
        FILE* src = std::fopen(srcPath.c_str(), "rb");
        if (!src) return false;

        std::string tmpPath = dstPath + ".tmp";
        FILE* dst = std::fopen(tmpPath.c_str(), "wb");
        if (!dst) {
            std::fclose(src);
            return false;
        }

        uint8_t chunk[16384];
        bool ok = true;
        while (true) {
            size_t n = std::fread(chunk, 1, sizeof(chunk), src);
            if (n > 0) {
                if (std::fwrite(chunk, 1, n, dst) != n) {
                    ok = false;
                    break;
                }
            }
            if (n < sizeof(chunk)) {
                if (std::ferror(src)) ok = false;
                break;
            }
        }

        std::fclose(src);
        std::fflush(dst);
        std::fclose(dst);

        if (!ok) {
            std::remove(tmpPath.c_str());
            return false;
        }

        std::remove(dstPath.c_str());
        if (std::rename(tmpPath.c_str(), dstPath.c_str()) != 0) {
            std::remove(tmpPath.c_str());
            return false;
        }
        return true;
    }
}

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

std::string SaveManager::versionToFolderName(pksm::GameVersion v) {
    std::string name = versionToName(v);
    for (char& c : name) {
        if (c == ' ') c = '_';
    }
    return name;
}

bool SaveManager::hasAnyBackup(const std::string& folderName) {
    if (folderName.empty()) return false;
    std::string dirPath = "fs:/vol/external01/wiiu/apps/wsup/backups/" + folderName;
    DIR* dir = opendir(dirPath.c_str());
    if (!dir) return false;

    bool found = false;
    struct dirent* ent = nullptr;
    while ((ent = readdir(dir)) != nullptr) {
        std::string name = ent->d_name;
        if (name.size() > 4 && name.substr(name.size() - 4) == ".bak") {
            found = true;
            break;
        }
    }
    closedir(dir);
    return found;
}

bool SaveManager::createBackup(const SaveSlotInfo& slot, std::string& outBackupFilename) {
    if (!slot.isValid || slot.filePath.empty()) {
        return false;
    }

    LoadedSave check;
    if (!loadSave(slot.filePath, check)) {
        return false;
    }

    std::string folder = slot.folderName.empty()
        ? versionToFolderName(check.sav->version())
        : slot.folderName;

    std::string targetDir = "fs:/vol/external01/wiiu/apps/wsup/backups/" + folder;
    if (!ensureDirectoryExists(targetDir)) {
        return false;
    }

    std::time_t now = std::time(nullptr);
    std::tm* tmInfo = std::localtime(&now);
    char timeBuf[32] = "00000000_000000";
    if (tmInfo) {
        std::strftime(timeBuf, sizeof(timeBuf), "%Y%m%d_%H%M%S", tmInfo);
    }

    std::string safeTrainer = sanitizeFilenamePart(slot.trainerName);
    outBackupFilename = std::string(timeBuf) + "_" + safeTrainer + ".bak";
    std::string dstPath = targetDir + "/" + outBackupFilename;

    return copyFileAtomic(slot.filePath, dstPath);
}
