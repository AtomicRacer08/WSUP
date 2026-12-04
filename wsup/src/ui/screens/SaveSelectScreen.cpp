#include "SaveSelectScreen.hpp"
#include <dirent.h>
#include <sys/stat.h>

namespace {
    constexpr int CARD_W = 240;
    constexpr int CARD_H = 150;
    constexpr int GAP_X  = 18;
    constexpr int GAP_Y  = 18;
    constexpr int GRID_START_X = 133;
    constexpr int GRID_START_Y = 122;

    constexpr SDL_Rect LEFT_ARROW_RECT  = { 44, 290, 56, 130 };
    constexpr SDL_Rect RIGHT_ARROW_RECT = { 1180, 290, 56, 130 };

    bool pointInRect(int x, int y, const SDL_Rect& r) {
        return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
    }

    bool tryParseSave(const std::string& path, const std::string& filename, SaveSlotInfo& outSlot) {
        size_t size = 0;
        if (!SaveManager::isCandidateSave(path, filename, size)) return false;

        LoadedSave loaded;
        if (!SaveManager::loadSave(path, loaded)) return false;

        pksm::GameVersion ver = loaded.sav->version();
        outSlot.filePath    = path;
        outSlot.gameName    = SaveManager::versionToName(ver);
        outSlot.folderName  = SaveManager::versionToFolderName(ver);
        outSlot.trainerName = loaded.sav->otName().empty() ? "Trainer" : loaded.sav->otName();
        outSlot.tid         = loaded.sav->displayTID();
        outSlot.isValid     = true;
        outSlot.hasBackup   = SaveManager::hasAnyBackup(outSlot.folderName);
        return true;
    }

    void scanDirRecursive(const std::string& dirPath, const std::string& storageLabel,
                          const std::string& titleId, const std::string& userId,
                          int depth, std::vector<SaveWidget>& outWidgets) {
        if (depth > 5) return;
        DIR* dir = opendir(dirPath.c_str());
        if (!dir) return;

        struct dirent* ent = nullptr;
        while ((ent = readdir(dir)) != nullptr) {
            if (ent->d_name[0] == '.') continue;
            std::string fullPath = dirPath + "/" + ent->d_name;

            struct stat st {};
            if (stat(fullPath.c_str(), &st) != 0) continue;

            if (S_ISDIR(st.st_mode)) {
                scanDirRecursive(fullPath, storageLabel, titleId, userId, depth + 1, outWidgets);
            } else if (S_ISREG(st.st_mode)) {
                SaveSlotInfo slot;
                slot.titleId      = titleId;
                slot.userId       = userId;
                slot.storageLabel = storageLabel;

                if (tryParseSave(fullPath, ent->d_name, slot)) {
                    SaveWidget widget;
                    widget.setData(slot);
                    outWidgets.push_back(widget);
                }
            }
        }
        closedir(dir);
    }
}

int SaveSelectScreen::getTotalPages() const {
    int total = static_cast<int>(widgets.size());
    return (total <= 0) ? 1 : (total + ITEMS_PER_PAGE - 1) / ITEMS_PER_PAGE;
}

int SaveSelectScreen::getSelectedIndex() const {
    int total = static_cast<int>(widgets.size());
    if (total <= 0) return -1;

    int page     = cursorCol / GRID_COLS;
    int localCol = cursorCol % GRID_COLS;
    int idx      = (page * ITEMS_PER_PAGE) + (cursorRow * GRID_COLS) + localCol;
    return (idx >= total) ? (total - 1) : idx;
}

void SaveSelectScreen::syncHighlightsAndBounds() {
    int total = static_cast<int>(widgets.size());
    if (total <= 0) return;

    int selectedIdx = getSelectedIndex();
    int currentPage = cursorCol / GRID_COLS;
    int pageStart   = currentPage * ITEMS_PER_PAGE;

    for (int i = 0; i < total; ++i) {
        widgets[i].isHighlighted = (i == selectedIdx);

        if (i >= pageStart && i < pageStart + ITEMS_PER_PAGE) {
            int localIdx = i - pageStart;
            int row = localIdx / GRID_COLS;
            int col = localIdx % GRID_COLS;
            widgets[i].setBounds({
                GRID_START_X + col * (CARD_W + GAP_X),
                GRID_START_Y + row * (CARD_H + GAP_Y),
                CARD_W, CARD_H
            });
        }
    }
}

void SaveSelectScreen::update(AppState& state) {
    Screen::update(state);
    if (!hasScanned) scanConsoleSaves();
}

void SaveSelectScreen::scanConsoleSaves() {
    widgets.clear();
    cursorRow = 0;
    cursorCol = 0;

    struct RootPool { const char* basePath; const char* label; };
    const RootPool pools[] = {
        { "fs:/vol/storage_mlc01/usr/save/00050000", "NAND" },
        { "fs:/vol/storage_usb01/usr/save/00050000", "USB"  }
    };

    for (const auto& pool : pools) {
        struct stat poolStat {};
        if (stat(pool.basePath, &poolStat) != 0) continue;

        DIR* titleDir = opendir(pool.basePath);
        if (!titleDir) continue;

        struct dirent* titleEnt = nullptr;
        while ((titleEnt = readdir(titleDir)) != nullptr) {
            if (titleEnt->d_name[0] == '.') continue;
            std::string userRoot = std::string(pool.basePath) + "/" + titleEnt->d_name + "/user";
            DIR* userDir = opendir(userRoot.c_str());
            if (!userDir) continue;

            struct dirent* userEnt = nullptr;
            while ((userEnt = readdir(userDir)) != nullptr) {
                if (userEnt->d_name[0] == '.') continue;
                scanDirRecursive(userRoot + "/" + userEnt->d_name, pool.label, titleEnt->d_name, userEnt->d_name, 0, widgets);
            }
            closedir(userDir);
        }
        closedir(titleDir);
    }

    syncHighlightsAndBounds();
    hasScanned = true;
}

void SaveSelectScreen::handleEvent(const SDL_Event& event, AppState& state) {
    int total = static_cast<int>(widgets.size());
    int totalPages = getTotalPages();
    int maxGlobalCol = totalPages * GRID_COLS;

    if (event.type == SDL_CONTROLLERBUTTONDOWN) {
        switch (event.cbutton.button) {
            case SDL_CONTROLLER_BUTTON_DPAD_UP:
                if (total > 0) { cursorRow = (cursorRow - 1 + GRID_ROWS) % GRID_ROWS; syncHighlightsAndBounds(); }
                break;
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                if (total > 0) { cursorRow = (cursorRow + 1) % GRID_ROWS; syncHighlightsAndBounds(); }
                break;
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                if (total > 0) { cursorCol = (cursorCol - 1 + maxGlobalCol) % maxGlobalCol; syncHighlightsAndBounds(); }
                break;
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                if (total > 0) { cursorCol = (cursorCol + 1) % maxGlobalCol; syncHighlightsAndBounds(); }
                break;
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                if (state.safetyMode == SafetyMode::Force) state.safetyMode = SafetyMode::Expert;
                else if (state.safetyMode == SafetyMode::Expert) state.safetyMode = SafetyMode::Normal;
                break;
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                if (state.safetyMode == SafetyMode::Normal) state.safetyMode = SafetyMode::Expert;
                else if (state.safetyMode == SafetyMode::Expert) state.safetyMode = SafetyMode::Force;
                break;
            case SDL_CONTROLLER_BUTTON_BACK:
                scanConsoleSaves();
                state.toastMessage = "Rescanned NAND & USB saves!";
                state.toastFrames = 90;
                break;
            case SDL_CONTROLLER_BUTTON_Y: {
                int idx = getSelectedIndex();
                if (idx >= 0 && idx < total) {
                    SaveSlotInfo& slot = widgets[idx].getInfoMutable();
                    std::string backupFile;
                    if (SaveManager::createBackup(slot, backupFile)) {
                        slot.hasBackup = true;
                        state.toastMessage = "Backup saved: " + slot.folderName + "/" + backupFile;
                    } else {
                        state.toastMessage = "Backup failed! Check SD card.";
                    }
                    state.toastFrames = 150;
                }
                break;
            }
            case SDL_CONTROLLER_BUTTON_A: {
                int idx = getSelectedIndex();
                if (idx >= 0 && idx < total && widgets[idx].getInfo().isValid) {
                    state.selectedSavePath = widgets[idx].getInfo().filePath;
                    state.nextScreen = ScreenId::Storage;
                }
                break;
            }
            default: break;
        }
    }
    else if (event.type == SDL_FINGERDOWN && total > 0) {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);
        int currentPage = cursorCol / GRID_COLS;

        if (currentPage > 0 && pointInRect(tx, ty, LEFT_ARROW_RECT)) {
            cursorCol = (currentPage - 1) * GRID_COLS;
            syncHighlightsAndBounds();
            return;
        }
        if (currentPage < totalPages - 1 && pointInRect(tx, ty, RIGHT_ARROW_RECT)) {
            cursorCol = (currentPage + 1) * GRID_COLS;
            syncHighlightsAndBounds();
            return;
        }

        int pageStart = currentPage * ITEMS_PER_PAGE;
        for (int i = pageStart; i < total && i < pageStart + ITEMS_PER_PAGE; ++i) {
            CardAction action = widgets[i].handleEvent(event);
            if (action == CardAction::Select) {
                int localIdx = i - pageStart;
                cursorRow = localIdx / GRID_COLS;
                cursorCol = (currentPage * GRID_COLS) + (localIdx % GRID_COLS);
                syncHighlightsAndBounds();
                break;
            } else if (action == CardAction::Open && widgets[i].getInfo().isValid) {
                state.selectedSavePath = widgets[i].getInfo().filePath;
                state.nextScreen = ScreenId::Storage;
                break;
            }
        }
    }
}

void SaveSelectScreen::render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) {
    const SDL_Color white  = { 240, 244, 252, 255 };
    const SDL_Color cyan   = { 0, 210, 255, 255 };
    const SDL_Color silver = { 185, 198, 220, 255 };
    const SDL_Color gold   = { 255, 210, 90, 255 };

    SDL_SetRenderDrawColor(renderer, 18, 24, 38, 255);
    SDL_RenderClear(renderer);

    text.drawText(renderer, "SELECT A POKEMON SAVE", 133, 42, cyan, 42);

    std::string modeLabel = "MODE: NORMAL";
    SDL_Color modeColor = { 60, 220, 120, 255 };
    if (state.safetyMode == SafetyMode::Expert) {
        modeLabel = "MODE: EXPERT";
        modeColor = { 255, 195, 60, 255 };
    } else if (state.safetyMode == SafetyMode::Force) {
        modeLabel = "MODE: FORCE";
        modeColor = { 255, 85, 85, 255 };
    }
    text.drawText(renderer, modeLabel, 925, 50, modeColor, 28);

    if (widgets.empty()) {
        SDL_Rect emptyBox = { 240, 230, 800, 220 };
        SDL_SetRenderDrawColor(renderer, 28, 36, 56, 255);
        SDL_RenderFillRect(renderer, &emptyBox);
        SDL_SetRenderDrawColor(renderer, 0, 195, 255, 255);
        SDL_RenderDrawRect(renderer, &emptyBox);

        text.drawCentered(renderer, "NO POKEMON SAVES FOUND ON NAND OR USB", 640, 285, gold, 30);
        text.drawCentered(renderer, "Launch a Pokemon game once or press [-] to rescan.", 640, 345, silver, 26);
    } else {
        int total       = static_cast<int>(widgets.size());
        int totalPages  = getTotalPages();
        int currentPage = cursorCol / GRID_COLS;
        int pageStart   = currentPage * ITEMS_PER_PAGE;

        for (int i = pageStart; i < total && i < pageStart + ITEMS_PER_PAGE; ++i) {
            widgets[i].render(renderer, text);
        }

        if (currentPage > 0) {
            SDL_SetRenderDrawColor(renderer, 30, 42, 66, 255);
            SDL_RenderFillRect(renderer, &LEFT_ARROW_RECT);
            SDL_SetRenderDrawColor(renderer, 0, 154, 199, 255);
            SDL_RenderDrawRect(renderer, &LEFT_ARROW_RECT);
            text.drawCentered(renderer, "<", LEFT_ARROW_RECT.x + LEFT_ARROW_RECT.w / 2, LEFT_ARROW_RECT.y + 44, white, 36);
        }
        if (currentPage < totalPages - 1) {
            SDL_SetRenderDrawColor(renderer, 30, 42, 66, 255);
            SDL_RenderFillRect(renderer, &RIGHT_ARROW_RECT);
            SDL_SetRenderDrawColor(renderer, 0, 154, 199, 255);
            SDL_RenderDrawRect(renderer, &RIGHT_ARROW_RECT);
            text.drawCentered(renderer, ">", RIGHT_ARROW_RECT.x + RIGHT_ARROW_RECT.w / 2, RIGHT_ARROW_RECT.y + 44, white, 36);
        }

        if (totalPages > 1) {
            std::string pageText = "PAGE " + std::to_string(currentPage + 1) + " / " + std::to_string(totalPages);
            text.drawCentered(renderer, pageText, 640, 622, silver, 20);
        }
    }

    text.drawCentered(renderer, "[A] Open   [Y] Backup   [X] Import/Restore   [-] Rescan   [L/R] Mode", 640, 665, silver, 22);
}
