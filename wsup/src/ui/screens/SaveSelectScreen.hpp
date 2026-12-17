#pragma once
#include <vector>
#include "../Screen.hpp"
#include "../widgets/SaveWidget.hpp"
#include "../../SaveManager.hpp"
#include "../widgets/PillButton.hpp"
#include "../components/ScanSettingsModal.hpp"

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

    void scanConsoleSaves(AppState &state);
    int getTotalPages() const;
    int getSelectedIndex() const;
    void syncHighlightsAndBounds();

    PillButton pillOpen   { "A",  "OPEN",    { 36, 165, 105, 255 } };
    PillButton pillBackup { "Y",  "BACKUP",  { 0, 165, 225, 255 } };
    PillButton pillRestore{ "X",  "RESTORE", { 195, 130, 42, 255 } };
    PillButton pillLaunch { "ZR", "LAUNCH",  { 155, 85, 225, 255 } };
    PillButton pillRescan { "-",  "RESCAN",  { 115, 128, 155, 255 } };

    bool isRestoreModalOpen = false;
    std::vector<BackupEntry> restoreEntries;
    int restoreSelectedIdx = 0;
    int restoreScrollOffset = 0;
    bool isDraggingRestoreList = false;
    bool restoreTouchMoved = false;
    float restoreDragStartY = 0.0f;
    int restoreDragStartOffset = 0;
    PillButton modalConfirmBtn{ "A", "RESTORE", { 36, 165, 105, 255 } };
    PillButton modalCancelBtn { "B", "CANCEL",  { 215, 65, 75, 255 } };

    void openRestoreModal();
    void closeRestoreModal();
    void executeRestoreSelection(AppState& state);
    void handleRestoreModalEvent(const SDL_Event& event, AppState& state);
    void renderRestoreModal(SDL_Renderer* renderer, const TextRenderer& text);

    ScanSettingsModal scanModal;
};
