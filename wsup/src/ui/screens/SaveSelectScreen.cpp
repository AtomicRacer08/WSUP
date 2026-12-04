#include "SaveSelectScreen.hpp"
#include "../../SaveManager.hpp"
#include <dirent.h>
#include <sys/stat.h>

namespace {
    bool tryParseSave(const std::string& path, const std::string& filename, SaveSlotInfo& outSlot) {
        size_t size = 0;
        if (!SaveManager::isCandidateSave(path, filename, size)) {
            return false;
        }

        LoadedSave loaded;
        if (!SaveManager::loadSave(path, loaded)) {
            return false;
        }

        outSlot.filePath    = path;
        outSlot.gameName    = SaveManager::versionToName(loaded.sav->version());
        outSlot.trainerName = loaded.sav->otName();
        if (outSlot.trainerName.empty()) {
            outSlot.trainerName = "Trainer";
        }
        outSlot.titleId     = "TID: " + std::to_string(loaded.sav->displayTID()) + " | " + outSlot.titleId;
        outSlot.isValid     = true;
        return true;
    }

    void scanDirRecursive(const std::string& dirPath,
                          const std::string& storageLabel,
                          const std::string& titleId,
                          const std::string& userId,
                          int depth,
                          std::vector<SaveSlotInfo>& outSaves) {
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
                scanDirRecursive(fullPath, storageLabel, titleId, userId, depth + 1, outSaves);
            } else if (S_ISREG(st.st_mode)) {
                SaveSlotInfo slot;
                slot.titleId      = titleId;
                slot.userId       = userId;
                slot.storageLabel = storageLabel;

                if (tryParseSave(fullPath, ent->d_name, slot)) {
                    outSaves.push_back(slot);
                }
            }
        }
        closedir(dir);
    }
}

void SaveSelectScreen::update(AppState& state) {
    Screen::update(state);
    if (!hasScanned) {
        scanConsoleSaves();
    }
}

void SaveSelectScreen::scanConsoleSaves() {
    saves.clear();
    selectedIndex = 0;

    struct RootPool {
        const char* basePath;
        const char* label;
    };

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

                std::string userFolder = userRoot + "/" + userEnt->d_name;
                scanDirRecursive(userFolder, pool.label, titleEnt->d_name, userEnt->d_name, 0, saves);
            }
            closedir(userDir);
        }
        closedir(titleDir);
    }

    hasScanned = true;
}

void SaveSelectScreen::handleEvent(const SDL_Event& event, AppState& state) {
    int total = static_cast<int>(saves.size());

    if (event.type == SDL_CONTROLLERBUTTONDOWN) {
        switch (event.cbutton.button) {
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                if (total > 0 && selectedIndex > 0) selectedIndex--;
                break;
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                if (total > 0 && selectedIndex + 1 < total) selectedIndex++;
                break;
            case SDL_CONTROLLER_BUTTON_DPAD_UP:
                if (total > 0 && selectedIndex - 2 >= 0) selectedIndex -= 2;
                break;
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                if (total > 0 && selectedIndex + 2 < total) selectedIndex += 2;
                break;
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                if (state.safetyMode == SafetyMode::Force) state.safetyMode = SafetyMode::Expert;
                else if (state.safetyMode == SafetyMode::Expert) state.safetyMode = SafetyMode::Normal;
                break;
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                if (state.safetyMode == SafetyMode::Normal) state.safetyMode = SafetyMode::Expert;
                else if (state.safetyMode == SafetyMode::Expert) state.safetyMode = SafetyMode::Force;
                break;
            case SDL_CONTROLLER_BUTTON_X:
                scanConsoleSaves();
                state.toastMessage = "Rescanned NAND & USB saves!";
                state.toastFrames = 90;
                break;
            case SDL_CONTROLLER_BUTTON_A:
                if (total > 0 && selectedIndex < total && saves[selectedIndex].isValid) {
                    state.selectedSavePath = saves[selectedIndex].filePath;
                    state.nextScreen = ScreenId::Storage;
                }
                break;
            default:
                break;
        }
    }
    else if (event.type == SDL_FINGERDOWN && total > 0) {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);

        for (int i = 0; i < total && i < 6; ++i) {
            int col = i % 2;
            int row = i / 2;
            SDL_Rect card = { 120 + col * 530, 150 + row * 155, 510, 135 };
            if (tx >= card.x && tx <= card.x + card.w && ty >= card.y && ty <= card.y + card.h) {
                selectedIndex = i;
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

    text.drawText(renderer, "SELECT A POKEMON SAVE", 120, 45, cyan, 48);

    std::string modeLabel = "MODE: NORMAL";
    SDL_Color modeColor = { 60, 220, 120, 255 };
    if (state.safetyMode == SafetyMode::Expert) {
        modeLabel = "MODE: EXPERT";
        modeColor = { 255, 195, 60, 255 };
    } else if (state.safetyMode == SafetyMode::Force) {
        modeLabel = "MODE: FORCE";
        modeColor = { 255, 85, 85, 255 };
    }
    text.drawText(renderer, modeLabel, 910, 52, modeColor, 32);

    if (saves.empty()) {
        SDL_Rect emptyBox = { 240, 230, 800, 220 };
        SDL_SetRenderDrawColor(renderer, 28, 36, 56, 255);
        SDL_RenderFillRect(renderer, &emptyBox);
        SDL_SetRenderDrawColor(renderer, 0, 195, 255, 255);
        SDL_RenderDrawRect(renderer, &emptyBox);

        text.drawCentered(renderer, "NO POKEMON SAVES FOUND ON NAND OR USB", 640, 285, gold, 32);
        text.drawCentered(renderer, "Launch a Pokemon VC game once or press [X] to rescan.", 640, 345, silver, 32);
    } else {
        for (int i = 0; i < static_cast<int>(saves.size()) && i < 6; ++i) {
            int col = i % 2;
            int row = i / 2;
            SDL_Rect card = { 120 + col * 530, 150 + row * 155, 510, 135 };

            bool isSelected = (i == selectedIndex);
            SDL_SetRenderDrawColor(renderer, isSelected ? 36 : 26, isSelected ? 52 : 34, isSelected ? 82 : 52, 255);
            SDL_RenderFillRect(renderer, &card);

            if (isSelected) {
                SDL_SetRenderDrawColor(renderer, 0, 220, 255, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 70, 90, 125, 255);
            }
            SDL_RenderDrawRect(renderer, &card);

            SDL_Rect badge = { card.x + 20, card.y + 18, 95, 32 };
            SDL_SetRenderDrawColor(renderer, saves[i].storageLabel == "USB" ? 36 : 120, 110, 185, 255);
            SDL_RenderFillRect(renderer, &badge);
            text.drawCentered(renderer, saves[i].storageLabel, badge.x + 47, badge.y + 2, white, 32);

            text.drawText(renderer, saves[i].gameName, card.x + 130, card.y + 18, gold, 32);
            text.drawText(renderer, "Trainer: " + saves[i].trainerName, card.x + 20, card.y + 66, white, 32);
            text.drawText(renderer, saves[i].titleId, card.x + 20, card.y + 102, silver, 16);
        }
    }

    text.drawCentered(renderer, "[A] Open Save   [X] Rescan   [L/R] Safety Mode   [+] Exit", 640, 650, silver, 32);

    if (state.toastFrames > 0 && !state.toastMessage.empty()) {
        text.drawCentered(renderer, state.toastMessage, 640, 608, cyan, 32);
    }
}
