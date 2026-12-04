#pragma once
#include <string>
#include <vector>
#include "../Screen.hpp"

struct SaveSlotInfo {
    std::string filePath;     // Full path to the save file (e.g., fs:/vol/storage_usb01/usr/save/...)
    std::string titleId;      // Wii U Title ID folder name (e.g., "101c3400")
    std::string userId;       // Wii U User folder name (e.g., "80000001")
    std::string storageLabel; // "NAND" or "USB"
    std::string gameName;     // Detected by PKSM-Core (e.g., "Pokemon Emerald", "Pokemon SoulSilver")
    std::string trainerName;  // Detected by PKSM-Core (e.g., "ASH")
    bool isValid = false;     // True if PKSM-Core parsed it cleanly; false if corrupted/unknown
};

class SaveSelectScreen : public Screen {
public:
    SaveSelectScreen() = default;

    void handleEvent(const SDL_Event& event, AppState& state) override;
    void update(AppState& state) override;
    void render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) override;

private:
    std::vector<SaveSlotInfo> saves;
    int selectedIndex = 0;
    bool hasScanned = false;

    void scanConsoleSaves();
};