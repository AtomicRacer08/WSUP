#include "ScanSettingsModal.hpp"
#include <algorithm>
#include <dirent.h>
#include <sys/stat.h>

namespace
{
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

    std::string toFriendlySdPath(const std::string &path)
    {
        if (path.empty())
            return "Default (Auto-Detect)";
        if (path.rfind("fs:/vol/external01", 0) == 0)
        {
            std::string sub = path.substr(std::string("fs:/vol/external01").size());
            return sub.empty() ? "sd:/" : ("sd:" + sub);
        }
        return path;
    }

    std::string ellipsize(const std::string &s, size_t maxChars)
    {
        if (s.size() <= maxChars)
            return s;
        return s.substr(0, maxChars - 3) + "...";
    }
}

void ScanSettingsModal::open()
{
    active = true;
    cursor = 0;
    dirBrowserOpen = false;
}

void ScanSettingsModal::close(AppState &state, const std::function<void()> &onApplyAndRescan)
{
    active = false;
    dirBrowserOpen = false;
    if (!state.settings.scanNand && !state.settings.scanUsb && !state.settings.scanSd)
    {
        state.settings.scanNand = true;
        state.settings.scanUsb = true;
        state.settings.scanSd = true;
    }
    SettingsManager::applyToAppState(state.settings, state);
    SettingsManager::save(state.settings);
    if (onApplyAndRescan)
    {
        onApplyAndRescan();
    }
}

bool ScanSettingsModal::handleEvent(const SDL_Event &event, AppState &state,
                                    const std::function<void()> &onApplyAndRescan)
{
    if (!active)
        return false;

    if (dirBrowserOpen)
    {
        handleDirBrowserEvent(event, state);
        return true;
    }

    int customCount = static_cast<int>(state.settings.customSdPaths.size());
    int totalRows = 4 + customCount + 1;

    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        switch (event.cbutton.button)
        {
        case SDL_CONTROLLER_BUTTON_B:
            close(state, onApplyAndRescan);
            return true;
                case SDL_CONTROLLER_BUTTON_DPAD_UP:
            if (cursor <= 2)
                cursor = totalRows - 1;
            else if (cursor == 3)
                cursor = lastSourceCol;
            else
                cursor -= 1;
            return true;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            if (cursor <= 2)
                cursor = 3;
            else if (cursor == totalRows - 1)
                cursor = lastSourceCol;
            else
                cursor += 1;
            return true;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
            if (cursor <= 2)
            {
                cursor = (cursor + 2) % 3;
                lastSourceCol = cursor;
            }
            else if (cursor == 3)
                state.settings.sdScanDepth = std::clamp(state.settings.sdScanDepth - 1, 2, 10);
            return true;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
            if (cursor <= 2)
            {
                cursor = (cursor + 1) % 3;
                lastSourceCol = cursor;
            }
            else if (cursor == 3)
                state.settings.sdScanDepth = std::clamp(state.settings.sdScanDepth + 1, 2, 10);
            return true;
        case SDL_CONTROLLER_BUTTON_A:
            if (cursor == 0)
                state.settings.scanNand = !state.settings.scanNand;
            else if (cursor == 1)
                state.settings.scanUsb = !state.settings.scanUsb;
            else if (cursor == 2)
                state.settings.scanSd = !state.settings.scanSd;
            else if (cursor == 3)
                state.settings.sdScanDepth = (state.settings.sdScanDepth >= 10) ? 2 : (state.settings.sdScanDepth + 1);
            else if (cursor >= 4 && cursor < 4 + customCount)
            {
                int cpIdx = cursor - 4;
                openDirBrowser(cpIdx, state.settings.customSdPaths[cpIdx].path);
            }
            else if (cursor == totalRows - 1)
            {
                close(state, onApplyAndRescan);
            }
            return true;
        default:
            return true;
        }
    }
        else if (event.type == SDL_FINGERDOWN)
    {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);

        if (tx < 260 || tx > 1020 || ty < 95 || ty > 625)
        {
            close(state, onApplyAndRescan);
            return true;
        }

        if (ty >= 175 && ty <= 225)
        {
            if (tx >= 300 && tx < 525)
            {
                cursor = 0;
                lastSourceCol = 0;
                state.settings.scanNand = !state.settings.scanNand;
            }
            else if (tx >= 525 && tx < 750)
            {
                cursor = 1;
                lastSourceCol = 1;
                state.settings.scanUsb = !state.settings.scanUsb;
            }
            else if (tx >= 750 && tx <= 980)
            {
                cursor = 2;
                lastSourceCol = 2;
                state.settings.scanSd = !state.settings.scanSd;
            }
            return true;
        }

        if (ty >= 240 && ty <= 292 && tx >= 300 && tx <= 980)
        {
            cursor = 3;
            int delta = (tx < 760) ? -1 : +1;
            state.settings.sdScanDepth = std::clamp(state.settings.sdScanDepth + delta, 2, 10);
            return true;
        }

        for (int i = 0; i < customCount; ++i)
        {
            int ry = 310 + i * 62;
            if (ty >= ry && ty <= ry + 52 && tx >= 300 && tx <= 980)
            {
                cursor = 4 + i;
                openDirBrowser(i, state.settings.customSdPaths[i].path);
                return true;
            }
        }

        if (ty >= 548 && ty <= 600 && tx >= 460 && tx <= 820)
        {
            cursor = totalRows - 1;
            close(state, onApplyAndRescan);
            return true;
        }
    }
    return true;
}
void ScanSettingsModal::render(SDL_Renderer *renderer, const TextRenderer &text, const AppState &state) const
{
    if (!active)
        return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 6, 10, 18, 200);
    SDL_Rect dim = {0, 0, 1280, 720};
    SDL_RenderFillRect(renderer, &dim);

    SDL_Rect box = {260, 95, 760, 530};
    SDL_SetRenderDrawColor(renderer, 22, 29, 46, 255);
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawColor(renderer, 0, 195, 255, 255);
    SDL_RenderDrawRect(renderer, &box);

    text.drawCentered(renderer, "SCAN STORAGE & SD PATHS", 640, 118, {0, 210, 255, 255}, 28);

    const char *srcLabels[3] = {"NAND", "USB", "SD"};
    bool srcChecked[3] = {state.settings.scanNand, state.settings.scanUsb, state.settings.scanSd};
    for (int i = 0; i < 3; ++i)
    {
        SDL_Rect cb = {300 + i * 232, 175, 216, 50};
        bool sel = (cursor == i);
        SDL_SetRenderDrawColor(renderer, sel ? 36 : 28, sel ? 52 : 38, sel ? 84 : 60, 255);
        SDL_RenderFillRect(renderer, &cb);
        SDL_SetRenderDrawColor(renderer, sel ? 0 : 65, sel ? 195 : 85, sel ? 255 : 120, 255);
        SDL_RenderDrawRect(renderer, &cb);

        std::string lbl = std::string(srcChecked[i] ? "[X] " : "[ ] ") + srcLabels[i];
        text.drawCentered(renderer, lbl, cb.x + cb.w / 2, cb.y + 14,
                          srcChecked[i] ? SDL_Color{110, 235, 165, 255} : SDL_Color{165, 178, 205, 255}, 20);
    }

    SDL_Rect depthRow = {300, 240, 680, 52};
    bool dSel = (cursor == 3);
    SDL_SetRenderDrawColor(renderer, dSel ? 36 : 28, dSel ? 52 : 38, dSel ? 84 : 60, 255);
    SDL_RenderFillRect(renderer, &depthRow);
    SDL_SetRenderDrawColor(renderer, dSel ? 0 : 65, dSel ? 195 : 85, dSel ? 255 : 120, 255);
    SDL_RenderDrawRect(renderer, &depthRow);

    text.drawText(renderer, "SD FOLDER SCAN DEPTH", depthRow.x + 16, depthRow.y + 15, {235, 242, 255, 255}, 19);
    std::string depthVal = "<  " + std::to_string(state.settings.sdScanDepth) + " LEVELS  >";
    text.drawText(renderer, depthVal, depthRow.x + 470, depthRow.y + 15, {0, 215, 255, 255}, 19);

    int customCount = static_cast<int>(state.settings.customSdPaths.size());
    for (int i = 0; i < customCount; ++i)
    {
        const auto &cp = state.settings.customSdPaths[i];
        SDL_Rect row = {300, 310 + i * 62, 680, 52};
        bool sel = (cursor == 4 + i);
        SDL_SetRenderDrawColor(renderer, sel ? 36 : 28, sel ? 52 : 38, sel ? 84 : 60, 255);
        SDL_RenderFillRect(renderer, &row);
        SDL_SetRenderDrawColor(renderer, sel ? 0 : 65, sel ? 195 : 85, sel ? 255 : 120, 255);
        SDL_RenderDrawRect(renderer, &row);

        std::string title = cp.label + " CUSTOM FOLDER:";
        std::string dispPath = ellipsize(toFriendlySdPath(cp.path), 32);
        text.drawText(renderer, title, row.x + 16, row.y + 15, {235, 242, 255, 255}, 18);
        text.drawText(renderer, dispPath, row.x + 275, row.y + 15,
                      cp.path.empty() ? SDL_Color{155, 175, 205, 255} : SDL_Color{110, 235, 165, 255}, 17);
        text.drawText(renderer, "[BROWSE]", row.x + 585, row.y + 16, {0, 210, 255, 255}, 16);
    }

    int lastRow = 4 + customCount;
    SDL_Rect doneBtn = {460, 548, 360, 52};
    bool doneSel = (cursor == lastRow);
    SDL_SetRenderDrawColor(renderer, 36, 155, 100, 255);
    SDL_RenderFillRect(renderer, &doneBtn);
    if (doneSel)
    {
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderDrawRect(renderer, &doneBtn);
    }
    text.drawCentered(renderer, "[A / B] SAVE & RESCAN", doneBtn.x + doneBtn.w / 2, doneBtn.y + 15, {255, 255, 255, 255}, 20);

    if (dirBrowserOpen)
    {
        renderDirBrowser(renderer, text);
    }
}

void ScanSettingsModal::openDirBrowser(int customPathIdx, const std::string &initialPath)
{
    dirTargetIdx = customPathIdx;
    dirCurrentPath = normalizeSdPath(initialPath);
    if (dirCurrentPath.empty())
        dirCurrentPath = "fs:/vol/external01";
    dirCursor = 0;
    dirScroll = 0;
    refreshDirEntries();
    dirBrowserOpen = true;
}

void ScanSettingsModal::refreshDirEntries()
{
    dirEntries.clear();
    if (dirCurrentPath != "fs:/vol/external01")
    {
        dirEntries.push_back("..");
    }

    DIR *dir = opendir(dirCurrentPath.c_str());
    if (!dir)
        return;

    std::vector<std::string> subdirs;
    struct dirent *ent = nullptr;
    while ((ent = readdir(dir)) != nullptr)
    {
        if (ent->d_name[0] == '.')
            continue;
        std::string full = dirCurrentPath + "/" + ent->d_name;
        struct stat st{};
        if (stat(full.c_str(), &st) == 0 && S_ISDIR(st.st_mode))
        {
            subdirs.push_back(ent->d_name);
        }
    }
    closedir(dir);

    std::sort(subdirs.begin(), subdirs.end());
    for (auto &d : subdirs)
    {
        dirEntries.push_back(std::move(d));
    }
    dirCursor = 0;
    dirScroll = 0;
}
void ScanSettingsModal::handleDirBrowserEvent(const SDL_Event &event, AppState &state)
{
    constexpr int VISIBLE_ROWS = 6;
    int count = static_cast<int>(dirEntries.size());

    auto enterSelectedDir = [&]()
    {
        if (count <= 0 || dirCursor < 0 || dirCursor >= count)
            return;
        const std::string &choice = dirEntries[dirCursor];
        if (choice == "..")
        {
            size_t slash = dirCurrentPath.find_last_of('/');
            if (slash != std::string::npos && dirCurrentPath != "fs:/vol/external01")
            {
                dirCurrentPath = dirCurrentPath.substr(0, slash);
                if (dirCurrentPath.size() < std::string("fs:/vol/external01").size())
                    dirCurrentPath = "fs:/vol/external01";
            }
        }
        else
        {
            dirCurrentPath += "/" + choice;
        }
        refreshDirEntries();
    };

    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        switch (event.cbutton.button)
        {
        case SDL_CONTROLLER_BUTTON_B:
            dirBrowserOpen = false;
            return;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            if (count > 0)
            {
                dirCursor = (dirCursor - 1 + count) % count;
                if (dirCursor < dirScroll)
                    dirScroll = dirCursor;
                else if (dirCursor >= dirScroll + VISIBLE_ROWS)
                    dirScroll = dirCursor - VISIBLE_ROWS + 1;
            }
            return;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            if (count > 0)
            {
                dirCursor = (dirCursor + 1) % count;
                if (dirCursor >= dirScroll + VISIBLE_ROWS)
                    dirScroll = dirCursor - VISIBLE_ROWS + 1;
                else if (dirCursor < dirScroll)
                    dirScroll = dirCursor;
            }
            return;
        case SDL_CONTROLLER_BUTTON_A:
            enterSelectedDir();
            return;
        case SDL_CONTROLLER_BUTTON_Y:
            if (dirTargetIdx >= 0 &&
                dirTargetIdx < static_cast<int>(state.settings.customSdPaths.size()))
            {
                state.settings.customSdPaths[dirTargetIdx].path = dirCurrentPath;
            }
            dirBrowserOpen = false;
            return;
        case SDL_CONTROLLER_BUTTON_X:
            if (dirTargetIdx >= 0 &&
                dirTargetIdx < static_cast<int>(state.settings.customSdPaths.size()))
            {
                state.settings.customSdPaths[dirTargetIdx].path.clear();
            }
            dirBrowserOpen = false;
            return;
        default:
            return;
        }
    }
    else if (event.type == SDL_FINGERDOWN)
    {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);

        if (ty >= 535 && ty <= 587)
        {
            if (tx >= 290 && tx <= 565)
            {
                if (dirTargetIdx >= 0 &&
                    dirTargetIdx < static_cast<int>(state.settings.customSdPaths.size()))
                {
                    state.settings.customSdPaths[dirTargetIdx].path = dirCurrentPath;
                }
                dirBrowserOpen = false;
                return;
            }
            if (tx >= 585 && tx <= 785)
            {
                if (dirTargetIdx >= 0 &&
                    dirTargetIdx < static_cast<int>(state.settings.customSdPaths.size()))
                {
                    state.settings.customSdPaths[dirTargetIdx].path.clear();
                }
                dirBrowserOpen = false;
                return;
            }
            if (tx >= 805 && tx <= 990)
            {
                dirBrowserOpen = false;
                return;
            }
        }

        if (tx >= 290 && tx <= 990 && ty >= 205 && ty <= 517)
        {
            int clicked = dirScroll + ((ty - 205) / 52);
            if (clicked >= 0 && clicked < count)
            {
                dirCursor = clicked;
                enterSelectedDir();
            }
            return;
        }
    }
}

void ScanSettingsModal::renderDirBrowser(SDL_Renderer *renderer, const TextRenderer &text) const
{
    constexpr int VISIBLE_ROWS = 6;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 4, 8, 14, 215);
    SDL_Rect dim = {0, 0, 1280, 720};
    SDL_RenderFillRect(renderer, &dim);

    SDL_Rect box = {260, 105, 760, 505};
    SDL_SetRenderDrawColor(renderer, 20, 27, 44, 255);
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawColor(renderer, 0, 210, 255, 255);
    SDL_RenderDrawRect(renderer, &box);

    text.drawCentered(renderer, "SELECT CUSTOM SD FOLDER", 640, 125, {0, 210, 255, 255}, 26);
    text.drawCentered(renderer, ellipsize(toFriendlySdPath(dirCurrentPath), 56), 640, 164, {255, 210, 90, 255}, 18);

    int count = static_cast<int>(dirEntries.size());
    if (count == 0)
    {
        text.drawCentered(renderer, "(No subfolders inside this directory)", 640, 330, {165, 180, 210, 255}, 20);
    }
    else
    {
        for (int i = 0; i < VISIBLE_ROWS && (dirScroll + i) < count; ++i)
        {
            int idx = dirScroll + i;
            SDL_Rect row = {290, 205 + i * 52, 700, 46};
            bool sel = (idx == dirCursor);
            SDL_SetRenderDrawColor(renderer, sel ? 36 : 27, sel ? 54 : 36, sel ? 88 : 58, 255);
            SDL_RenderFillRect(renderer, &row);
            SDL_SetRenderDrawColor(renderer, sel ? 0 : 58, sel ? 195 : 74, sel ? 255 : 108, 255);
            SDL_RenderDrawRect(renderer, &row);

            std::string label = (dirEntries[idx] == "..")
                                    ? "..  (Parent Folder)"
                                    : ("[DIR]  " + dirEntries[idx]);
            text.drawText(renderer, ellipsize(label, 52), row.x + 16, row.y + 12, {240, 245, 255, 255}, 19);
        }
    }

    SDL_Rect selBtn = {290, 535, 275, 52};
    SDL_Rect clrBtn = {585, 535, 200, 52};
    SDL_Rect canBtn = {805, 535, 185, 52};

    SDL_SetRenderDrawColor(renderer, 36, 155, 100, 255);
    SDL_RenderFillRect(renderer, &selBtn);
    SDL_SetRenderDrawColor(renderer, 195, 130, 42, 255);
    SDL_RenderFillRect(renderer, &clrBtn);
    SDL_SetRenderDrawColor(renderer, 185, 55, 65, 255);
    SDL_RenderFillRect(renderer, &canBtn);

    text.drawCentered(renderer, "[Y] SELECT FOLDER", selBtn.x + selBtn.w / 2, selBtn.y + 15, {255, 255, 255, 255}, 18);
    text.drawCentered(renderer, "[X] CLEAR", clrBtn.x + clrBtn.w / 2, clrBtn.y + 15, {255, 255, 255, 255}, 18);
    text.drawCentered(renderer, "[B] CANCEL", canBtn.x + canBtn.w / 2, canBtn.y + 15, {255, 255, 255, 255}, 18);
}
