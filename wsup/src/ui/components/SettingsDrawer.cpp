#include "SettingsDrawer.hpp"
#include <algorithm>

void SettingsDrawer::open(const AppState &state)
{
    active = true;
    cursorRow = 0;
    settingsDirty = false;
    exitConfirmPending = false;
    forceConfirmModalOpen = false;
    forceModalCursor = 1;
    (void)state;
}

void SettingsDrawer::close(AppState &state)
{
    if (!active)
        return;
    active = false;
    exitConfirmPending = false;
    forceConfirmModalOpen = false;
    if (settingsDirty)
    {
        SettingsManager::applyToAppState(state.settings, state);
        SettingsManager::save(state.settings);
        settingsDirty = false;
    }
}

void SettingsDrawer::update()
{
    float target = active ? 1.0f : 0.0f;
    slideProgress += (target - slideProgress) * 0.28f;
    if (!active && slideProgress < 0.01f)
        slideProgress = 0.0f;
}

void SettingsDrawer::cycleScanScope(AppState &state, int delta)
{
    int cur = static_cast<int>(state.settings.scanScope);
    state.settings.scanScope = static_cast<ScanScope>((cur + delta + 3) % 3);
    settingsDirty = true;
}

void SettingsDrawer::cycleMaxAutoBackups(AppState &state, int delta)
{
    const int opts[3] = {10, 5, 0};
    int idx = 0;
    for (int i = 0; i < 3; ++i)
    {
        if (opts[i] == state.settings.maxAutoBackups)
        {
            idx = i;
            break;
        }
    }
    state.settings.maxAutoBackups = opts[(idx + delta + 3) % 3];
    settingsDirty = true;
}

// ============================================================================
// YOUR HANDS-ON C++ CODING TASK: Implement stepSafetyMode() & toggleAutoBackup()
// ============================================================================

void SettingsDrawer::stepSafetyMode(AppState &state, int delta)
{
    int cur = static_cast<int>(state.safetyMode);
    int next = std::clamp(cur + delta, 0, 2);
    if (next == cur)
        return;
    if (next == 2 && !state.settings.forceConfirmed)
    {
        forceConfirmModalOpen = true;
        forceModalCursor = 1;
        return;
    }
    state.safetyMode = static_cast<SafetyMode>(next);
    state.settings.safetyMode = static_cast<SafetyMode>(next);
    if (state.safetyMode == SafetyMode::Normal)
    {
        state.settings.autoBackupOnSave = true;
    }
    settingsDirty = true;
}

void SettingsDrawer::toggleAutoBackup(AppState &state)
{
    if (state.safetyMode == SafetyMode::Normal)
    {
        state.settings.autoBackupOnSave = true;
        return;
    }
    state.settings.autoBackupOnSave = !state.settings.autoBackupOnSave;
    settingsDirty = true;
}
bool SettingsDrawer::handleEvent(const SDL_Event &event, AppState &state, bool hasUnsavedChanges)
{
    if (!active)
        return false;

    // 1. One-time FORCE MODE confirmation modal
    if (forceConfirmModalOpen)
    {
        if (event.type == SDL_CONTROLLERBUTTONDOWN)
        {
            switch (event.cbutton.button)
            {
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                forceModalCursor = 1 - forceModalCursor;
                break;
            case SDL_CONTROLLER_BUTTON_B:
                forceConfirmModalOpen = false;
                break;
            case SDL_CONTROLLER_BUTTON_A:
                if (forceModalCursor == 0)
                {
                    state.settings.forceConfirmed = true;
                    state.settings.safetyMode = SafetyMode::Force;
                    state.safetyMode = SafetyMode::Force;
                    settingsDirty = true;
                }
                forceConfirmModalOpen = false;
                break;
            default:
                break;
            }
        }
        else if (event.type == SDL_FINGERDOWN)
        {
            int tx = static_cast<int>(event.tfinger.x * 1280.0f);
            int ty = static_cast<int>(event.tfinger.y * 720.0f);
            if (ty >= 435 && ty <= 487)
            {
                if (tx >= 360 && tx <= 625)
                {
                    state.settings.forceConfirmed = true;
                    state.settings.safetyMode = SafetyMode::Force;
                    state.safetyMode = SafetyMode::Force;
                    settingsDirty = true;
                    forceConfirmModalOpen = false;
                }
                else if (tx >= 655 && tx <= 920)
                {
                    forceConfirmModalOpen = false;
                }
            }
        }
        return true;
    }

    // 2. Main Drawer Input
    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        switch (event.cbutton.button)
        {
        case SDL_CONTROLLER_BUTTON_START:
        case SDL_CONTROLLER_BUTTON_B:
            close(state);
            return true;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            cursorRow = (cursorRow + 5) % 6;
            exitConfirmPending = false;
            return true;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            cursorRow = (cursorRow + 1) % 6;
            exitConfirmPending = false;
            return true;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
            if (cursorRow == 0)
                stepSafetyMode(state, -1);
            else if (cursorRow == 1)
                toggleAutoBackup(state);
            else if (cursorRow == 2)
                cycleScanScope(state, -1);
            else if (cursorRow == 3)
                cycleMaxAutoBackups(state, -1);
            return true;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
            if (cursorRow == 0)
                stepSafetyMode(state, +1);
            else if (cursorRow == 1)
                toggleAutoBackup(state);
            else if (cursorRow == 2)
                cycleScanScope(state, +1);
            else if (cursorRow == 3)
                cycleMaxAutoBackups(state, +1);
            return true;
        case SDL_CONTROLLER_BUTTON_A:
            if (cursorRow == 0)
                stepSafetyMode(state, +1);
            else if (cursorRow == 1)
                toggleAutoBackup(state);
            else if (cursorRow == 2)
                cycleScanScope(state, +1);
            else if (cursorRow == 3)
                cycleMaxAutoBackups(state, +1);
            else if (cursorRow == 4 && onStartSpriteDownload && !isDownloadingSprites)
            {
                onStartSpriteDownload();
            }
            else if (cursorRow == 5)
            {
                close(state);
                if (state.currentScreen == ScreenId::Storage && hasUnsavedChanges)
                {
                    state.pendingExitRequest = true;
                }
                else
                {
                    state.nextScreen = ScreenId::Goodbye;
                }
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

        if (tx < 840)
        {
            close(state);
            return true;
        }

        for (int i = 0; i < 4; ++i)
        {
            int ry = 112 + i * 74;
            if (ty >= ry && ty <= ry + 62)
            {
                cursorRow = i;
                exitConfirmPending = false;
                if (i == 0)
                    stepSafetyMode(state, (tx < 1060) ? -1 : +1);
                else if (i == 1)
                    toggleAutoBackup(state);
                else if (i == 2)
                    cycleScanScope(state, (tx < 1060) ? -1 : +1);
                else if (i == 3)
                    cycleMaxAutoBackups(state, (tx < 1060) ? -1 : +1);
                return true;
            }
        }
        if (ty >= 425 && ty <= 495)
        {
            cursorRow = 4;
            exitConfirmPending = false;
            if (onStartSpriteDownload && !isDownloadingSprites)
                onStartSpriteDownload();
            return true;
        }
        if (ty >= 622 && ty <= 684)
        {
            cursorRow = 5;
            close(state);
            if (state.currentScreen == ScreenId::Storage && hasUnsavedChanges)
            {
                state.pendingExitRequest = true;
            }
            else
            {
                state.nextScreen = ScreenId::Goodbye;
            }
            return true;
        }
    }
    return true;
}
void SettingsDrawer::render(SDL_Renderer *renderer, const TextRenderer &text, const AppState &state) const
{
    if (!isOpen())
        return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    uint8_t dimAlpha = static_cast<uint8_t>(175.0f * slideProgress);
    SDL_SetRenderDrawColor(renderer, 6, 10, 18, dimAlpha);
    SDL_Rect dim = {0, 0, 1280, 720};
    SDL_RenderFillRect(renderer, &dim);

    int drawerX = 1280 - static_cast<int>(440.0f * slideProgress);
    SDL_Rect panel = {drawerX, 0, 440, 720};
    SDL_SetRenderDrawColor(renderer, 18, 25, 40, 255);
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 0, 175, 230, 255);
    SDL_RenderDrawLine(renderer, drawerX, 0, drawerX, 720);

    text.drawText(renderer, "WSUP SETTINGS", drawerX + 26, 36, {242, 247, 255, 255}, 26);
    const char *modeVal = (state.safetyMode == SafetyMode::Force)    ? "< FORCE >"
                          : (state.safetyMode == SafetyMode::Expert) ? "< EXPERT >"
                                                                     : "  NORMAL >";
    const char *bakVal = (state.safetyMode == SafetyMode::Normal) ? "ON (SAFE LOCKED)"
                                                                  : (state.settings.autoBackupOnSave ? "ON" : "OFF");
    const char *scopeVal = (state.settings.scanScope == ScanScope::UsbOnly)    ? "< USB ONLY >"
                           : (state.settings.scanScope == ScanScope::NandOnly) ? "< NAND ONLY >"
                                                                               : "< NAND + USB >";
    std::string maxBakStr = (state.settings.maxAutoBackups == 0)
                                ? "< UNLIMITED >"
                                : ("< " + std::to_string(state.settings.maxAutoBackups) + " AUTO >");

    const char *titles[4] = {"SAFETY MODE", "AUTO-BACKUP ON SAVE", "SCAN STORAGE", "MAX AUTO-BACKUPS"};
    std::string vals[4] = {modeVal, bakVal, scopeVal, maxBakStr};

    for (int i = 0; i < 4; ++i)
    {
        SDL_Rect row = {drawerX + 22, 112 + i * 74, 396, 62};
        bool sel = (cursorRow == i);
        SDL_SetRenderDrawColor(renderer, sel ? 34 : 26, sel ? 48 : 35, sel ? 76 : 56, 255);
        SDL_RenderFillRect(renderer, &row);
        SDL_SetRenderDrawColor(renderer, sel ? 0 : 52, sel ? 175 : 68, sel ? 230 : 100, 255);
        SDL_RenderDrawRect(renderer, &row);

        text.drawText(renderer, titles[i], row.x + 14, row.y + 8, {165, 190, 225, 255}, 15);
        SDL_Color valCol = (i == 0 && state.safetyMode == SafetyMode::Force)    ? SDL_Color{235, 85, 85, 255}
                           : (i == 1 && state.safetyMode == SafetyMode::Normal) ? SDL_Color{140, 165, 195, 255}
                                                                                : SDL_Color{245, 248, 255, 255};
        text.drawText(renderer, vals[i], row.x + 14, row.y + 30, valCol, 20);
    }

    // Row 4: Inline PokéAPI Sprite Downloader
    SDL_Rect dlRow = {drawerX + 22, 425, 396, 70};
    bool dlSel = (cursorRow == 4);
    SDL_SetRenderDrawColor(renderer, dlSel ? 28 : 22, dlSel ? 68 : 48, dlSel ? 96 : 72, 255);
    SDL_RenderFillRect(renderer, &dlRow);
    SDL_SetRenderDrawColor(renderer, dlSel ? 0 : 52, dlSel ? 175 : 115, dlSel ? 230 : 165, 255);
    SDL_RenderDrawRect(renderer, &dlRow);

    text.drawText(renderer, isDownloadingSprites ? "DOWNLOADING POKEAPI SPRITES..." : "DOWNLOAD POKEAPI SPRITES (1-807)",
                  dlRow.x + 14, dlRow.y + 10, {242, 247, 255, 255}, 18);
    std::string subLine = !downloadStatusText.empty()
                              ? downloadStatusText
                              : "Fetches missing PNGs to sd:/wiiu/apps/wsup/sprites/";
    text.drawText(renderer, subLine, dlRow.x + 14, dlRow.y + 38, {145, 205, 235, 255}, 15);

    // Row 5: Exit WSUP
    SDL_Rect exitRow = {drawerX + 22, 622, 396, 62};
    bool exSel = (cursorRow == 5);
    SDL_SetRenderDrawColor(renderer, exitConfirmPending ? 215 : 175, 52, 62, 255);
    SDL_RenderFillRect(renderer, &exitRow);
    if (exSel)
    {
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderDrawRect(renderer, &exitRow);
    }
    const char *exitLbl = exitConfirmPending ? "UNSAVED EDITS! TAP AGAIN / [A] TO EXIT" : "EXIT WSUP";
    text.drawCentered(renderer, exitLbl, exitRow.x + exitRow.w / 2, exitRow.y + 20, {255, 255, 255, 255}, 19);

    // One-time FORCE MODE confirmation modal
    if (forceConfirmModalOpen)
    {
        SDL_SetRenderDrawColor(renderer, 6, 10, 18, 220);
        SDL_RenderFillRect(renderer, &dim);

        SDL_Rect modal = {320, 195, 640, 320};
        SDL_SetRenderDrawColor(renderer, 24, 28, 44, 255);
        SDL_RenderFillRect(renderer, &modal);
        SDL_SetRenderDrawColor(renderer, 235, 75, 85, 255);
        SDL_RenderDrawRect(renderer, &modal);

        text.drawCentered(renderer, "ENABLE FORCE MODE?", 640, 222, {255, 105, 110, 255}, 26);
        text.drawCentered(renderer, "Force mode disables species/generation guardrails", 640, 275, {235, 240, 250, 255}, 19);
        text.drawCentered(renderer, "and confirmation prompts. Invalid edits can corrupt saves!", 640, 305, {235, 240, 250, 255}, 19);
        text.drawCentered(renderer, "(This warning will not be shown again once confirmed.)", 640, 345, {155, 175, 205, 255}, 16);

        SDL_Rect okBtn = {360, 435, 265, 52};
        SDL_Rect cancelBtn = {655, 435, 265, 52};
        SDL_SetRenderDrawColor(renderer, 200, 58, 68, 255);
        SDL_RenderFillRect(renderer, &okBtn);
        SDL_SetRenderDrawColor(renderer, 58, 74, 110, 255);
        SDL_RenderFillRect(renderer, &cancelBtn);

        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderDrawRect(renderer, forceModalCursor == 0 ? &okBtn : &cancelBtn);

        text.drawCentered(renderer, "I KNOW WHAT I AM DOING", okBtn.x + okBtn.w / 2, okBtn.y + 15, {255, 255, 255, 255}, 17);
        text.drawCentered(renderer, "[B] CANCEL", cancelBtn.x + cancelBtn.w / 2, cancelBtn.y + 15, {255, 255, 255, 255}, 18);
    }
}
