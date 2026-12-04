#pragma once
#include <vector>
#include "../Screen.hpp"
#include "../widgets/SaveWidget.hpp"
#include "../../SaveManager.hpp"

class SaveSelectScreen : public Screen {
public:
    SaveSelectScreen() = default;

    void handleEvent(const SDL_Event& event, AppState& state) override;
    void update(AppState& state) override;
    void render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) override;

private:
    static constexpr int GRID_ROWS = 3;
    static constexpr int GRID_COLS = 4;
    static constexpr int ITEMS_PER_PAGE = GRID_ROWS * GRID_COLS; // 12

    std::vector<SaveWidget> widgets;
    int cursorRow = 0; // 0..2 (wraps vertically)
    int cursorCol = 0; // Global column across 3x4 pages (page = cursorCol / 4, localCol = cursorCol % 4)
    bool hasScanned = false;

    void scanConsoleSaves();
    int getTotalPages() const;
    int getSelectedIndex() const;
    void syncHighlightsAndBounds();
};
