#include "SaveSelectScreen.hpp"
#include <dirent.h>
#include <sys/stat.h>
#include <fstream>
#include <unordered_set>

namespace
{
    constexpr int CARD_W = 240;
    constexpr int CARD_H = 150;
    constexpr int GAP_X = 18;
    constexpr int GAP_Y = 18;
    constexpr int GRID_START_X = 133;
    constexpr int GRID_START_Y = 122;

    constexpr SDL_Rect LEFT_ARROW_RECT = {44, 290, 56, 130};
    constexpr SDL_Rect RIGHT_ARROW_RECT = {1180, 290, 56, 130};

    bool pointInRect(int x, int y, const SDL_Rect &r)
    {
        return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
    }

    bool tryParseSave(const std::string &path, const std::string &filename, SaveSlotInfo &outSlot)
    {
        size_t size = 0;
        if (!SaveManager::isCandidateSave(path, filename, size))
            return false;

        LoadedSave loaded;
        if (!SaveManager::loadSave(path, loaded))
            return false;

        pksm::GameVersion ver = loaded.sav->version();
        outSlot.filePath = path;
        outSlot.gameName = SaveManager::refineGameName(path, ver);
        outSlot.folderName = outSlot.gameName;
        for (char &c : outSlot.folderName)
        {
            if (c == ' ')
                c = '_';
        }
        outSlot.trainerName = loaded.sav->otName().empty() ? "Trainer" : loaded.sav->otName();
        outSlot.tid = loaded.sav->displayTID();
        outSlot.isValid = true;
        outSlot.hasBackup = SaveManager::hasAnyBackup(outSlot.folderName);
        return true;
    }

    void scanDirRecursive(const std::string &dirPath, const std::string &storageLabel,
                          const std::string &highTitleId, const std::string &titleId,
                          const std::string &userId, int depth, int maxDepth,
                          std::vector<SaveWidget> &outWidgets)
    {
        if (depth > maxDepth)
            return;
        DIR *dir = opendir(dirPath.c_str());
        if (!dir)
            return;

        struct dirent *ent = nullptr;
        while ((ent = readdir(dir)) != nullptr)
        {
            if (ent->d_name[0] == '.')
                continue;
            std::string fullPath = dirPath + "/" + ent->d_name;

            struct stat st{};
            if (stat(fullPath.c_str(), &st) != 0)
                continue;

            if (S_ISDIR(st.st_mode))
            {
                scanDirRecursive(fullPath, storageLabel, highTitleId, titleId, userId, depth + 1, maxDepth, outWidgets);
            }
            else if (S_ISREG(st.st_mode))
            {
                SaveSlotInfo slot;
                slot.highTitleId = highTitleId;
                slot.titleId = titleId;
                slot.userId = userId;
                slot.storageLabel = storageLabel;

                if (tryParseSave(fullPath, ent->d_name, slot))
                {
                    SaveWidget widget;
                    widget.setData(slot);
                    outWidgets.push_back(widget);
                }
            }
        }
        closedir(dir);
    }

    std::string ellipsize(const std::string &s, size_t maxChars)
    {
        if (s.size() <= maxChars)
            return s;
        return s.substr(0, maxChars - 3) + "...";
    }

    std::string normalizeSdPath(std::string raw)
    {
        while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\t' || raw.front() == '"' || raw.front() == '\''))
            raw.erase(raw.begin());
        while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\t' || raw.back() == '"' || raw.back() == '\'' || raw.back() == '\r' || raw.back() == '\n'))
            raw.pop_back();
        if (raw.empty() || raw == "default")
            return "";
        if (raw.rfind("sd:/", 0) == 0)
            raw = "fs:/vol/external01/" + raw.substr(4);
        else if (raw.rfind(":/", 0) == 0)
            raw = "fs:/vol/external01/" + raw.substr(2);
        else if (raw.rfind("/vol/external01", 0) == 0)
            raw = "fs:" + raw;
        while (raw.size() > 1 && raw.back() == '/')
            raw.pop_back();
        return raw;
    }

    std::string readRetroArchSaveDir()
    {
        std::ifstream f("fs:/vol/external01/retroarch/retroarch.cfg");
        if (!f.is_open())
            return "";
        std::string line;
        while (std::getline(f, line))
        {
            if (line.rfind("savefile_directory", 0) == 0)
            {
                size_t eq = line.find('=');
                if (eq != std::string::npos)
                    return normalizeSdPath(line.substr(eq + 1));
            }
        }
        return "";
    }

    bool readMaelleSavesFolderEnabled()
    {
        const char *iniPaths[] = {
            "fs:/vol/external01/wiiu/apps/Maelle/maelle.ini",
            "fs:/vol/external01/wiiu/apps/maelle/maelle.ini"};
        for (const char *p : iniPaths)
        {
            std::ifstream f(p);
            if (!f.is_open())
                continue;
            std::string line;
            while (std::getline(f, line))
            {
                if (line.rfind("savesFolder", 0) == 0)
                {
                    size_t eq = line.find('=');
                    if (eq != std::string::npos)
                        return normalizeSdPath(line.substr(eq + 1)) == "1";
                }
            }
        }
        return false;
    }

    void triggerLaunchGame(const SaveSlotInfo &slot, AppState &state)
    {
        if (slot.titleId.empty())
        {
            std::string emu = slot.storageLabel.empty() ? "emulator" : slot.storageLabel;
            state.toastMessage = "Launch " + emu + " from the Wii U Menu!";
            state.toastFrames = 120;
            return;
        }
        uint64_t highId = slot.highTitleId.empty()
                              ? 0x00050000ULL
                              : std::strtoull(slot.highTitleId.c_str(), nullptr, 16);
        uint32_t lowId = static_cast<uint32_t>(std::strtoul(slot.titleId.c_str(), nullptr, 16));
        if (lowId == 0)
        {
            state.toastMessage = "Cannot launch: invalid Title ID.";
            state.toastFrames = 110;
            return;
        }
        state.launchTitleId = (highId << 32) | static_cast<uint64_t>(lowId);
    }
}

int SaveSelectScreen::getTotalPages() const
{
    int total = static_cast<int>(widgets.size());
    return (total <= 0) ? 1 : (total + ITEMS_PER_PAGE - 1) / ITEMS_PER_PAGE;
}

int SaveSelectScreen::getSelectedIndex() const
{
    int total = static_cast<int>(widgets.size());
    if (total <= 0)
        return -1;

    int page = cursorCol / GRID_COLS;
    int localCol = cursorCol % GRID_COLS;
    int idx = (page * ITEMS_PER_PAGE) + (cursorRow * GRID_COLS) + localCol;
    return (idx >= total) ? (total - 1) : idx;
}

void SaveSelectScreen::syncHighlightsAndBounds()
{
    int total = static_cast<int>(widgets.size());
    if (total <= 0)
        return;

    int selectedIdx = getSelectedIndex();
    int currentPage = cursorCol / GRID_COLS;
    int pageStart = currentPage * ITEMS_PER_PAGE;

    for (int i = 0; i < total; ++i)
    {
        widgets[i].isHighlighted = (i == selectedIdx);

        if (i >= pageStart && i < pageStart + ITEMS_PER_PAGE)
        {
            int localIdx = i - pageStart;
            int row = localIdx / GRID_COLS;
            int col = localIdx % GRID_COLS;
            widgets[i].setBounds({GRID_START_X + col * (CARD_W + GAP_X),
                                  GRID_START_Y + row * (CARD_H + GAP_Y),
                                  CARD_W, CARD_H});
        }
    }
}

void SaveSelectScreen::update(AppState &state)
{
    Screen::update(state);
    if (state.openScanOptionsModal)
    {
        state.openScanOptionsModal = false;
        scanModal.open();
    }

    if (!hasScanned)
        scanConsoleSaves(state);
}

void SaveSelectScreen::scanConsoleSaves(AppState &state)
{
    widgets.clear();
    cursorRow = 0;
    cursorCol = 0;

    std::string scopeLabel;
    if (state.settings.scanNand)
        scopeLabel += "NAND+";
    if (state.settings.scanUsb)
        scopeLabel += "USB+";
    if (state.settings.scanSd)
        scopeLabel += "SD+";
    if (!scopeLabel.empty() && scopeLabel.back() == '+')
        scopeLabel.pop_back();
    if (scopeLabel.empty())
        scopeLabel = "NO";

    struct RootPool
    {
        const char *saveRoot;
        const char *label;
    };
    std::vector<RootPool> pools;

    DIR *testMlc = opendir("storage_mlc01:/usr/save");
    if (testMlc)
    {
        closedir(testMlc);
        pools.push_back({"storage_mlc01:/usr/save", "NAND"});
        pools.push_back({"storage_usb01:/usr/save", "USB"});
        pools.push_back({"storage_usb02:/usr/save", "USB"});
    }
    else
    {
        pools.push_back({"fs:/vol/storage_mlc01/usr/save", "NAND"});
        pools.push_back({"fs:/vol/storage_usb01/usr/save", "USB"});
    }
    for (const auto &pool : pools)
    {
        if (!state.settings.scanNand && std::string(pool.label) == "NAND")
            continue;
        if (!state.settings.scanUsb && std::string(pool.label) == "USB")
            continue;

        DIR *highDir = opendir(pool.saveRoot);
        if (!highDir)
            continue;

        struct dirent *highEnt = nullptr;
        while ((highEnt = readdir(highDir)) != nullptr)
        {
            if (highEnt->d_name[0] == '.')
                continue;
            std::string highPath = std::string(pool.saveRoot) + "/" + highEnt->d_name;

            DIR *titleDir = opendir(highPath.c_str());
            if (!titleDir)
                continue;

            struct dirent *titleEnt = nullptr;
            while ((titleEnt = readdir(titleDir)) != nullptr)
            {
                if (titleEnt->d_name[0] == '.')
                    continue;
                std::string userRoot = highPath + "/" + titleEnt->d_name + "/user";
                DIR *userDir = opendir(userRoot.c_str());
                if (!userDir)
                    continue;

                struct dirent *userEnt = nullptr;
                while ((userEnt = readdir(userDir)) != nullptr)
                {
                    if (userEnt->d_name[0] == '.')
                        continue;
                    scanDirRecursive(userRoot + "/" + userEnt->d_name, pool.label, highEnt->d_name, titleEnt->d_name, userEnt->d_name, 0, 5, widgets);
                }
                closedir(userDir);
            }
            closedir(titleDir);
        }
        closedir(highDir);
    }

    // Scan SD Emulators (RetroArch & Maelle)
    if (state.settings.scanSd)
    {
        std::unordered_set<std::string> seenSdPaths;
        int maxSdDepth = std::clamp(state.settings.sdScanDepth, 2, 10);
        auto scanSdRoot = [&](const std::string &root, const std::string &emuLabel)
        {
            if (root.empty())
                return;
            size_t beforeCount = widgets.size();
            scanDirRecursive(root, emuLabel, "", "", "", 0, maxSdDepth, widgets);
            // Deduplicate any overlapping SD paths
            std::vector<SaveWidget> deduped;
            deduped.reserve(widgets.size());
            for (size_t i = 0; i < widgets.size(); ++i)
            {
                if (i < beforeCount)
                {
                    seenSdPaths.insert(widgets[i].getInfo().filePath);
                    deduped.push_back(std::move(widgets[i]));
                }
                else if (seenSdPaths.insert(widgets[i].getInfo().filePath).second)
                {
                    deduped.push_back(std::move(widgets[i]));
                }
            }
            widgets = std::move(deduped);
        };

        // 0. User-configured custom SD paths (RETROARCH / MAELLE / future emulators)
        for (const auto &cp : state.settings.customSdPaths)
        {
            std::string norm = normalizeSdPath(cp.path);
            if (!norm.empty())
                scanSdRoot(norm, cp.label);
        }

        // 1. RetroArch (.srm / .sav): retroarch.cfg savefile_directory + standard defaults
        std::string customRaDir = readRetroArchSaveDir();
        scanSdRoot(customRaDir, "RETROARCH");
        scanSdRoot("fs:/vol/external01/retroarch/saves", "RETROARCH");
        scanSdRoot("fs:/vol/external01/retroarch/cores/savefiles", "RETROARCH");

        // 2. Maelle (.sav): maelle.ini savesFolder flag + ROM/saves folders
        bool maelleSavesSubfolder = readMaelleSavesFolderEnabled();
        if (maelleSavesSubfolder)
        {
            scanSdRoot("fs:/vol/external01/wiiu/apps/Maelle/saves", "MAELLE");
            scanSdRoot("fs:/vol/external01/wiiu/apps/maelle/saves", "MAELLE");
        }
        scanSdRoot("fs:/vol/external01/roms", "MAELLE");
        scanSdRoot("fs:/vol/external01/nds", "MAELLE");
        scanSdRoot("fs:/vol/external01/wiiu/apps/Maelle", "MAELLE");
        scanSdRoot("fs:/vol/external01/wiiu/apps/maelle", "MAELLE");
    }

    syncHighlightsAndBounds();
    hasScanned = true;
    state.toastMessage = std::string("Scanned ") + scopeLabel + " saves!";
    state.toastFrames = 90;
}

void SaveSelectScreen::handleEvent(const SDL_Event &event, AppState &state)
{
    if (scanModal.handleEvent(event, state, [&]()
                              { scanConsoleSaves(state); }))
    {
        return;
    }

    int total = static_cast<int>(widgets.size());
    int totalPages = getTotalPages();
    int maxGlobalCol = totalPages * GRID_COLS;
    if (isRestoreModalOpen)
    {
        handleRestoreModalEvent(event, state);
        return;
    }
    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        switch (event.cbutton.button)
        {
        case SDL_CONTROLLER_BUTTON_BACK: // [-] SELECT -> Rescan saves (works even if total == 0)
            scanConsoleSaves(state);
            return;

        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            if (total > 0)
            {
                int page = cursorCol / GRID_COLS;
                int localCol = cursorCol % GRID_COLS;
                for (int step = 1; step <= GRID_ROWS; ++step)
                {
                    int candRow = (cursorRow - step + GRID_ROWS) % GRID_ROWS;
                    int candIdx = (page * ITEMS_PER_PAGE) + (candRow * GRID_COLS) + localCol;
                    if (candIdx < total)
                    {
                        cursorRow = candRow;
                        break;
                    }
                }
                syncHighlightsAndBounds();
            }
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            if (total > 0)
            {
                int page = cursorCol / GRID_COLS;
                int localCol = cursorCol % GRID_COLS;
                for (int step = 1; step <= GRID_ROWS; ++step)
                {
                    int candRow = (cursorRow + step) % GRID_ROWS;
                    int candIdx = (page * ITEMS_PER_PAGE) + (candRow * GRID_COLS) + localCol;
                    if (candIdx < total)
                    {
                        cursorRow = candRow;
                        break;
                    }
                }
                syncHighlightsAndBounds();
            }
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
            if (total > 0)
            {
                for (int step = 1; step <= maxGlobalCol; ++step)
                {
                    int candCol = (cursorCol - step + maxGlobalCol) % maxGlobalCol;
                    int page = candCol / GRID_COLS;
                    int localCol = candCol % GRID_COLS;
                    int candIdx = (page * ITEMS_PER_PAGE) + (cursorRow * GRID_COLS) + localCol;
                    if (candIdx < total)
                    {
                        cursorCol = candCol;
                        break;
                    }
                }
                syncHighlightsAndBounds();
            }
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
            if (total > 0)
            {
                for (int step = 1; step <= maxGlobalCol; ++step)
                {
                    int candCol = (cursorCol + step) % maxGlobalCol;
                    int page = candCol / GRID_COLS;
                    int localCol = candCol % GRID_COLS;
                    int candIdx = (page * ITEMS_PER_PAGE) + (cursorRow * GRID_COLS) + localCol;
                    if (candIdx < total)
                    {
                        cursorCol = candCol;
                        break;
                    }
                }
                syncHighlightsAndBounds();
            }
            break;
        case SDL_CONTROLLER_BUTTON_Y:
        {
            int idx = getSelectedIndex();
            if (idx >= 0 && idx < total)
            {
                SaveSlotInfo &slot = widgets[idx].getInfoMutable();
                std::string backupFile;
                if (SaveManager::createBackup(slot, backupFile))
                {
                    slot.hasBackup = true;
                    state.toastMessage = "Backup saved: " + slot.folderName + "/" + backupFile;
                }
                else
                {
                    state.toastMessage = "Backup failed! Check SD card.";
                }
                state.toastFrames = 150;
            }
            break;
        }
        case SDL_CONTROLLER_BUTTON_X:
            if (getSelectedIndex() >= 0)
            {
                openRestoreModal();
            }
            break;

        case SDL_CONTROLLER_BUTTON_A:
        {
            int idx = getSelectedIndex();
            if (idx >= 0 && idx < total && widgets[idx].getInfo().isValid)
            {
                state.selectedSavePath = widgets[idx].getInfo().filePath;
                state.nextScreen = ScreenId::Storage;
            }
            break;
        }
        default:
            break;
        }
    }
    else if (event.type == SDL_FINGERDOWN)
    {
        if (pillRescan.isTapped(event))
        {
            scanConsoleSaves(state);
            return;
        }
        if (total <= 0)
        {
            return;
        }

        int idx = getSelectedIndex();
        if (pillOpen.isTapped(event))
        {
            if (idx >= 0 && idx < total && widgets[idx].getInfo().isValid)
            {
                state.selectedSavePath = widgets[idx].getInfo().filePath;
                state.nextScreen = ScreenId::Storage;
            }
            return;
        }
        if (pillBackup.isTapped(event))
        {
            if (idx >= 0 && idx < total)
            {
                SaveSlotInfo &slot = widgets[idx].getInfoMutable();
                std::string backupFile;
                if (SaveManager::createBackup(slot, backupFile))
                {
                    slot.hasBackup = true;
                    state.toastMessage = "Backup saved: " + slot.folderName + "/" + backupFile;
                }
                else
                {
                    state.toastMessage = "Backup failed! Check SD card.";
                }
                state.toastFrames = 150;
            }
            return;
        }
        if (pillRestore.isTapped(event))
        {
            if (idx >= 0 && idx < total)
            {
                openRestoreModal();
            }
            return;
        }
        if (pillLaunch.isTapped(event))
        {
            if (idx >= 0 && idx < total)
            {
                triggerLaunchGame(widgets[idx].getInfo(), state);
            }
            return;
        }

        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);
        int currentPage = cursorCol / GRID_COLS;

        if (currentPage > 0 && pointInRect(tx, ty, LEFT_ARROW_RECT))
        {
            cursorCol = (currentPage - 1) * GRID_COLS;
            syncHighlightsAndBounds();
            return;
        }
        if (currentPage < totalPages - 1 && pointInRect(tx, ty, RIGHT_ARROW_RECT))
        {
            cursorCol = (currentPage + 1) * GRID_COLS;
            syncHighlightsAndBounds();
            return;
        }

        int pageStart = currentPage * ITEMS_PER_PAGE;
        for (int i = pageStart; i < total && i < pageStart + ITEMS_PER_PAGE; ++i)
        {
            CardAction action = widgets[i].handleEvent(event);
            if (action == CardAction::Select)
            {
                int localIdx = i - pageStart;
                cursorRow = localIdx / GRID_COLS;
                cursorCol = (currentPage * GRID_COLS) + (localIdx % GRID_COLS);
                syncHighlightsAndBounds();
                break;
            }
            else if (action == CardAction::Open && widgets[i].getInfo().isValid)
            {
                state.selectedSavePath = widgets[i].getInfo().filePath;
                state.nextScreen = ScreenId::Storage;
                break;
            }
        }
    }
    else if (event.type == SDL_CONTROLLERAXISMOTION)
    {
        if (event.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT && event.caxis.value > 16000)
        {
            int idx = getSelectedIndex();
            if (idx >= 0 && idx < total)
            {
                triggerLaunchGame(widgets[idx].getInfo(), state);
            }
            return;
        }
    }
}

void SaveSelectScreen::render(SDL_Renderer *renderer, const TextRenderer &text, const AppState &state)
{
    const SDL_Color white = {240, 244, 252, 255};
    const SDL_Color cyan = {0, 210, 255, 255};
    const SDL_Color silver = {185, 198, 220, 255};
    const SDL_Color gold = {255, 210, 90, 255};

    SDL_SetRenderDrawColor(renderer, 18, 24, 38, 255);
    SDL_RenderClear(renderer);

    text.drawText(renderer, "SELECT A POKEMON SAVE", 133, 42, cyan, 42);

    if (widgets.empty())
    {
        SDL_Rect emptyBox = {240, 230, 800, 220};
        SDL_SetRenderDrawColor(renderer, 28, 36, 56, 255);
        SDL_RenderFillRect(renderer, &emptyBox);
        SDL_SetRenderDrawColor(renderer, 0, 195, 255, 255);
        SDL_RenderDrawRect(renderer, &emptyBox);

        text.drawCentered(renderer, "NO POKEMON SAVES FOUND", 640, 285, gold, 30);
        text.drawCentered(renderer, "Launch a Pokemon game once or press [-] to rescan.", 640, 345, silver, 26);
    }
    else
    {
        int total = static_cast<int>(widgets.size());
        int totalPages = getTotalPages();
        int currentPage = cursorCol / GRID_COLS;
        int pageStart = currentPage * ITEMS_PER_PAGE;

        for (int i = pageStart; i < total && i < pageStart + ITEMS_PER_PAGE; ++i)
        {
            widgets[i].render(renderer, text);
        }

        if (currentPage > 0)
        {
            SDL_SetRenderDrawColor(renderer, 30, 42, 66, 255);
            SDL_RenderFillRect(renderer, &LEFT_ARROW_RECT);
            SDL_SetRenderDrawColor(renderer, 0, 154, 199, 255);
            SDL_RenderDrawRect(renderer, &LEFT_ARROW_RECT);
            text.drawCentered(renderer, "<", LEFT_ARROW_RECT.x + LEFT_ARROW_RECT.w / 2, LEFT_ARROW_RECT.y + 44, white, 36);
        }
        if (currentPage < totalPages - 1)
        {
            SDL_SetRenderDrawColor(renderer, 30, 42, 66, 255);
            SDL_RenderFillRect(renderer, &RIGHT_ARROW_RECT);
            SDL_SetRenderDrawColor(renderer, 0, 154, 199, 255);
            SDL_RenderDrawRect(renderer, &RIGHT_ARROW_RECT);
            text.drawCentered(renderer, ">", RIGHT_ARROW_RECT.x + RIGHT_ARROW_RECT.w / 2, RIGHT_ARROW_RECT.y + 44, white, 36);
        }

        if (totalPages > 1)
        {
            std::string pageText = "PAGE " + std::to_string(currentPage + 1) + " / " + std::to_string(totalPages);
            text.drawCentered(renderer, pageText, 640, 622, silver, 20);
        }
    }

    pillOpen.setBounds({133, 654, 175, 48});
    pillBackup.setBounds({322, 654, 195, 48});
    pillRestore.setBounds({531, 654, 210, 48});
    pillLaunch.setBounds({755, 654, 195, 48});
    pillRescan.setBounds({964, 654, 183, 48});

    pillOpen.render(renderer, text);
    pillBackup.render(renderer, text);
    pillRestore.render(renderer, text);
    int selIdx = getSelectedIndex();
    bool canLaunchSelected = (selIdx >= 0 && selIdx < static_cast<int>(widgets.size()) &&
                              !widgets[selIdx].getInfo().titleId.empty());
    pillLaunch.setContent("ZR", "LAUNCH",
                          canLaunchSelected ? SDL_Color{155, 85, 225, 255} : SDL_Color{85, 92, 110, 255});
    pillLaunch.render(renderer, text);

    pillRescan.render(renderer, text);

    if (isRestoreModalOpen)
    {
        renderRestoreModal(renderer, text);
    }
    if (isRestoreModalOpen)
    {
        renderRestoreModal(renderer, text);
    }
    scanModal.render(renderer, text, state);
}

namespace
{
    constexpr SDL_Rect MODAL_BOX = {240, 110, 800, 500};
    constexpr SDL_Rect MODAL_LIST_RECT = {270, 195, 720, 312};
    constexpr int MODAL_VISIBLE_ROWS = 6;
    constexpr int MODAL_ROW_H = 52;
}

void SaveSelectScreen::openRestoreModal()
{
    int idx = getSelectedIndex();
    if (idx < 0 || idx >= static_cast<int>(widgets.size()))
        return;

    const SaveSlotInfo &slot = widgets[idx].getInfo();
    restoreEntries = SaveManager::listBackupsForGame(slot.folderName);
    restoreSelectedIdx = 0;
    restoreScrollOffset = 0;
    isDraggingRestoreList = false;
    restoreTouchMoved = false;
    isRestoreModalOpen = true;

    modalConfirmBtn.setBounds({415, 535, 210, 48});
    modalCancelBtn.setBounds({655, 535, 200, 48});
}

void SaveSelectScreen::closeRestoreModal()
{
    isRestoreModalOpen = false;
    isDraggingRestoreList = false;
    restoreTouchMoved = false;
    restoreEntries.clear();
}

void SaveSelectScreen::executeRestoreSelection(AppState &state)
{
    int idx = getSelectedIndex();
    if (idx < 0 || idx >= static_cast<int>(widgets.size()))
        return;
    if (restoreEntries.empty() || restoreSelectedIdx < 0 ||
        restoreSelectedIdx >= static_cast<int>(restoreEntries.size()))
        return;

    const SaveSlotInfo targetSlot = widgets[idx].getInfo();
    const BackupEntry chosen = restoreEntries[restoreSelectedIdx];

    if (SaveManager::restoreBackup(targetSlot, chosen.fullPath))
    {
        closeRestoreModal();
        scanConsoleSaves(state);
        state.toastMessage = "Restored: " + chosen.filename;
    }
    else
    {
        state.toastMessage = "Restore failed! Invalid or wrong game.";
    }
    state.toastFrames = 150;
}

void SaveSelectScreen::handleRestoreModalEvent(const SDL_Event &event, AppState &state)
{
    int count = static_cast<int>(restoreEntries.size());
    int maxScroll = (count > MODAL_VISIBLE_ROWS) ? (count - MODAL_VISIBLE_ROWS) : 0;

    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        switch (event.cbutton.button)
        {
        case SDL_CONTROLLER_BUTTON_B:
            closeRestoreModal();
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            if (count > 0)
            {
                restoreSelectedIdx = (restoreSelectedIdx - 1 + count) % count;
                if (restoreSelectedIdx < restoreScrollOffset)
                    restoreScrollOffset = restoreSelectedIdx;
                else if (restoreSelectedIdx >= restoreScrollOffset + MODAL_VISIBLE_ROWS)
                    restoreScrollOffset = restoreSelectedIdx - MODAL_VISIBLE_ROWS + 1;
            }
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            if (count > 0)
            {
                restoreSelectedIdx = (restoreSelectedIdx + 1) % count;
                if (restoreSelectedIdx >= restoreScrollOffset + MODAL_VISIBLE_ROWS)
                    restoreScrollOffset = restoreSelectedIdx - MODAL_VISIBLE_ROWS + 1;
                else if (restoreSelectedIdx < restoreScrollOffset)
                    restoreScrollOffset = restoreSelectedIdx;
            }
            break;
        case SDL_CONTROLLER_BUTTON_A:
            if (count > 0)
            {
                executeRestoreSelection(state);
            }
            break;
        default:
            break;
        }
    }
    else if (event.type == SDL_FINGERDOWN)
    {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);

        if (modalCancelBtn.isTapped(event))
        {
            closeRestoreModal();
            return;
        }
        if (count > 0 && modalConfirmBtn.isTapped(event))
        {
            executeRestoreSelection(state);
            return;
        }

        if (tx < MODAL_BOX.x || tx > MODAL_BOX.x + MODAL_BOX.w ||
            ty < MODAL_BOX.y || ty > MODAL_BOX.y + MODAL_BOX.h)
        {
            closeRestoreModal();
            return;
        }

        if (count > 0 &&
            tx >= MODAL_LIST_RECT.x && tx <= MODAL_LIST_RECT.x + MODAL_LIST_RECT.w &&
            ty >= MODAL_LIST_RECT.y && ty <= MODAL_LIST_RECT.y + MODAL_LIST_RECT.h)
        {
            isDraggingRestoreList = true;
            restoreTouchMoved = false;
            restoreDragStartY = event.tfinger.y * 720.0f;
            restoreDragStartOffset = restoreScrollOffset;
        }
    }
    else if (event.type == SDL_FINGERMOTION && isDraggingRestoreList)
    {
        float curY = event.tfinger.y * 720.0f;
        float diff = restoreDragStartY - curY;
        if (diff > 10.0f || diff < -10.0f)
        {
            restoreTouchMoved = true;
        }
        if (maxScroll > 0)
        {
            int deltaRows = static_cast<int>(diff / static_cast<float>(MODAL_ROW_H));
            int nextOffset = restoreDragStartOffset + deltaRows;
            if (nextOffset < 0)
                nextOffset = 0;
            if (nextOffset > maxScroll)
                nextOffset = maxScroll;
            restoreScrollOffset = nextOffset;
        }
    }
    else if (event.type == SDL_FINGERUP && isDraggingRestoreList)
    {
        isDraggingRestoreList = false;
        if (!restoreTouchMoved && count > 0)
        {
            int ty = static_cast<int>(event.tfinger.y * 720.0f);
            int clickedRow = restoreScrollOffset + ((ty - MODAL_LIST_RECT.y) / MODAL_ROW_H);
            if (clickedRow >= 0 && clickedRow < count)
            {
                if (clickedRow == restoreSelectedIdx)
                {
                    executeRestoreSelection(state);
                }
                else
                {
                    restoreSelectedIdx = clickedRow;
                }
            }
        }
    }
}

void SaveSelectScreen::renderRestoreModal(SDL_Renderer *renderer, const TextRenderer &text)
{
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 175);
    SDL_Rect fullScreen{0, 0, 1280, 720};
    SDL_RenderFillRect(renderer, &fullScreen);

    SDL_SetRenderDrawColor(renderer, 22, 29, 46, 255);
    SDL_RenderFillRect(renderer, &MODAL_BOX);
    SDL_SetRenderDrawColor(renderer, 0, 210, 255, 255);
    SDL_RenderDrawRect(renderer, &MODAL_BOX);

    int idx = getSelectedIndex();
    std::string title = "RESTORE / IMPORT BACKUP";
    if (idx >= 0 && idx < static_cast<int>(widgets.size()))
    {
        title = "RESTORE: " + widgets[idx].getInfo().gameName;
    }
    text.drawText(renderer, title, MODAL_BOX.x + 30, MODAL_BOX.y + 22, {0, 210, 255, 255}, 30);

    std::string folderHint = (idx >= 0 && idx < static_cast<int>(widgets.size()))
                                 ? ("Folder: wiiu/apps/wsup/backups/" + widgets[idx].getInfo().folderName + "/")
                                 : "";
    text.drawText(renderer, folderHint, MODAL_BOX.x + 30, MODAL_BOX.y + 56, {185, 198, 220, 255}, 20);

    int count = static_cast<int>(restoreEntries.size());
    if (count == 0)
    {
        SDL_SetRenderDrawColor(renderer, 28, 36, 56, 255);
        SDL_RenderFillRect(renderer, &MODAL_LIST_RECT);
        text.drawCentered(renderer, "NO BACKUPS OR SAVE FILES FOUND", 640, 315, {255, 210, 90, 255}, 26);
        text.drawCentered(renderer, "Press [Y] to back up first, or place a save in this folder.", 640, 355, {185, 198, 220, 255}, 21);
    }
    else
    {
        for (int row = 0; row < MODAL_VISIBLE_ROWS; ++row)
        {
            int entryIdx = restoreScrollOffset + row;
            if (entryIdx >= count)
                break;

            SDL_Rect rowRect{
                MODAL_LIST_RECT.x,
                MODAL_LIST_RECT.y + row * MODAL_ROW_H,
                MODAL_LIST_RECT.w,
                MODAL_ROW_H - 4};

            bool selected = (entryIdx == restoreSelectedIdx);
            SDL_SetRenderDrawColor(renderer, selected ? 38 : 28, selected ? 52 : 36, selected ? 82 : 56, 255);
            SDL_RenderFillRect(renderer, &rowRect);
            if (selected)
            {
                SDL_SetRenderDrawColor(renderer, 255, 210, 90, 255);
                SDL_RenderDrawRect(renderer, &rowRect);
            }

            const BackupEntry &entry = restoreEntries[entryIdx];
            text.drawText(renderer, ellipsize(entry.filename, 36), rowRect.x + 16, rowRect.y + 10,
                          selected ? SDL_Color{255, 210, 90, 255} : SDL_Color{240, 244, 252, 255}, 22);

            std::string sizeStr = std::to_string(entry.fileSize / 1024) + " KB";
            text.drawText(renderer, sizeStr, rowRect.x + rowRect.w - 95, rowRect.y + 11,
                          {185, 198, 220, 255}, 20);
        }

        if (count > MODAL_VISIBLE_ROWS)
        {
            SDL_Rect track{MODAL_LIST_RECT.x + MODAL_LIST_RECT.w + 8, MODAL_LIST_RECT.y, 8, MODAL_LIST_RECT.h - 4};
            SDL_SetRenderDrawColor(renderer, 35, 45, 68, 255);
            SDL_RenderFillRect(renderer, &track);

            int thumbH = (track.h * MODAL_VISIBLE_ROWS) / count;
            if (thumbH < 24)
                thumbH = 24;
            int maxScroll = count - MODAL_VISIBLE_ROWS;
            int thumbY = track.y + ((track.h - thumbH) * restoreScrollOffset) / maxScroll;
            SDL_Rect thumb{track.x, thumbY, track.w, thumbH};
            SDL_SetRenderDrawColor(renderer, 0, 210, 255, 255);
            SDL_RenderFillRect(renderer, &thumb);
        }

        modalConfirmBtn.render(renderer, text);
    }

    modalCancelBtn.render(renderer, text);
}
