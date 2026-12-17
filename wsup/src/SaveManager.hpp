#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "sav/Sav.hpp"
#include "enums/GameVersion.hpp"

struct SaveSlotInfo
{
    std::string filePath;     // e.g., "fs:/vol/storage_usb01/usr/save/00050000/101c3400/user/80000001/main"
    std::string highTitleId;  // Wii U High Title ID folder (e.g., "00050000" or "00050002")
    std::string titleId;      // Wii U Low Title ID folder (e.g., "101c3400")
    std::string userId;       // Wii U User folder (e.g., "80000001")
    std::string storageLabel; // "NAND" or "USB"
    std::string gameName;     // Display name (e.g., "Pokemon Y")
    std::string folderName;   // SD backup subfolder (e.g., "Pokemon_Y")
    std::string trainerName;  // Trainer OT name (e.g., "ASH")
    uint16_t tid = 0;         // Display Trainer ID (e.g., 7098)
    bool isValid = false;     // True if PKSM-Core parsed it cleanly
    bool hasBackup = false;   // True if at least one .bak exists in backups/<folderName>/
};

struct BackupEntry
{
    std::string filename;
    std::string fullPath;
    size_t fileSize = 0;
};

struct LoadedSave
{
    std::string filePath;
    std::vector<uint8_t> buffer;
    std::unique_ptr<pksm::Sav> sav;
    bool isM2Engage = false;
    bool isJagoomba = false;
};

class SaveManager
{
public:
    static bool isCandidateSave(const std::string &path, const std::string &filename, size_t &outSize);
    static bool loadSave(const std::string &path, LoadedSave &outLoaded);
    static std::string versionToName(pksm::GameVersion version);
    static std::string versionToFolderName(pksm::GameVersion version);
    static std::string refineGameName(const std::string &savePath, pksm::GameVersion version);

    static bool hasAnyBackup(const std::string &folderName);
    static bool createBackup(const SaveSlotInfo &slot, std::string &outBackupFilename,
                             bool isAuto = false, int maxAutoBackups = 0);

    // Writes a clean raw save buffer (32 KB, 128 KB, 512 KB, 3DS, etc.) to targetPath,
    // automatically re-wrapping into m2engage / Jagoomba containers if targetPath uses one.
    static bool writeSaveBuffer(const std::string &targetPath, const std::vector<uint8_t> &cleanBuffer);
    // Validates backupFilePath, creates a safety pre_restore snapshot of targetSlot,
    // and writes the validated save buffer into targetSlot.filePath (re-wrapping if needed).
    static bool restoreBackup(const SaveSlotInfo &targetSlot, const std::string &backupFilePath);

    static std::vector<BackupEntry> listBackupsForGame(const std::string &folderName);
};
