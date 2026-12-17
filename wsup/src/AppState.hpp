#pragma once
#include <string>
#include <vector>


enum class ScreenId {Welcome, SaveSelect, Storage, Goodbye};
enum class SafetyMode {Normal, Expert, Force};


#include "SettingsManager.hpp"

struct SaveEntry {
    std::string gameName;
    std::string filePath;
    bool isValid = true;
};

struct AppState {
    bool running = true;
    ScreenId currentScreen = ScreenId::Welcome;
    ScreenId nextScreen = ScreenId::Welcome;
    SafetyMode safetyMode = SafetyMode::Normal;
    std::vector<SaveEntry> saveEntries;
    int selectedSaveIndex = 0;
    std::string selectedSavePath;
    std::string toastMessage;
    int toastFrames = 0;
    WsupSettings settings;
    bool hasUnsavedChanges = false;
    bool pendingExitRequest = false;
    bool spriteCacheDirty = false;
    uint64_t launchTitleId = 0;
    bool openScanOptionsModal = false;
};