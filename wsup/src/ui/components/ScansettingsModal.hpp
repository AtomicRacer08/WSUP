#pragma once
#include <SDL2/SDL.h>
#include <functional>
#include <string>
#include <vector>
#include "../TextRenderer.hpp"
#include "../../AppState.hpp"

class ScanSettingsModal {
public:
    ScanSettingsModal() = default;

    void open();
    bool isOpen() const { return active; }

    // Returns true if input was consumed by the modal
    bool handleEvent(const SDL_Event& event, AppState& state,
                     const std::function<void()>& onApplyAndRescan);
    void render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) const;

private:
    bool active = false;
    int cursor = 0;
    int lastSourceCol = 0;

    bool dirBrowserOpen = false;
    int dirTargetIdx = -1;
    std::string dirCurrentPath;
    std::vector<std::string> dirEntries;
    int dirCursor = 0;
    int dirScroll = 0;

    void close(AppState& state, const std::function<void()>& onApplyAndRescan);

    void openDirBrowser(int customPathIdx, const std::string& initialPath);
    void refreshDirEntries();
    void handleDirBrowserEvent(const SDL_Event& event, AppState& state);
    void renderDirBrowser(SDL_Renderer* renderer, const TextRenderer& text) const;
};
