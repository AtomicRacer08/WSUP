#pragma once
#include <SDL2/SDL.h>
#include <functional>
#include <string>
#include "../TextRenderer.hpp"
#include "../../AppState.hpp"

class SettingsDrawer {
public:
    SettingsDrawer() = default;

    void open(const AppState& state);
    void close(AppState& state);
    bool isOpen() const { return active || slideProgress > 0.01f; }
    bool isBlockingInput() const { return active; }

    void update();
    bool handleEvent(const SDL_Event& event, AppState& state, bool hasUnsavedChanges = false);
    void render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) const;

    // Optional callback wired by main.cpp for Step 3 (PokéAPI Sprite Downloader)
    std::function<void()> onStartSpriteDownload;
    void setDownloadStatus(bool downloading, const std::string& statusLine) {
        isDownloadingSprites = downloading;
        downloadStatusText = statusLine;
    }

private:
    bool active = false;
    float slideProgress = 0.0f; // 0.0 = hidden (x=1280), 1.0 = open (x=840)
    int cursorRow = 0;          // 0=SafetyMode, 1=AutoBackup, 2=ScanScope, 3=MaxAutoBackups, 4=DownloadSprites, 5=Exit
    bool settingsDirty = false;
    bool exitConfirmPending = false;
    bool forceConfirmModalOpen = false;
    int forceModalCursor = 1;   // 0 = I KNOW WHAT I AM DOING, 1 = CANCEL

    bool isDownloadingSprites = false;
    std::string downloadStatusText;

    void stepSafetyMode(AppState& state, int delta);
    void toggleAutoBackup(AppState& state);
    void cycleScanScope(AppState& state, int delta);
    void cycleMaxAutoBackups(AppState& state, int delta);
};
