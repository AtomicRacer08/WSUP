#include "StorageScreen.hpp"
#include "utils/i18n.hpp"
#include <algorithm>

StorageScreen::StorageScreen()
{
    saveBoxWidget.setBounds({24, 96, 520, 510});
    partyWidget.setBounds({564, 96, 152, 510});
    bankBoxWidget.setBounds({736, 96, 520, 510});
    bankBoxWidget.setTitle("WSUP BANK");
    bankBoxWidget.setLockedPlaceholder(true, "WSUP BANK (COMING IN v0.3)");

    pillMenu.setBounds({24, 652, 165, 44});
    pillActions.setBounds({200, 652, 175, 44});
    pillSave.setBounds({386, 652, 145, 44});
    pillBack.setBounds({542, 652, 145, 44});
    pillPrevBox.setBounds({868, 652, 188, 44});
    pillNextBox.setBounds({1068, 652, 188, 44});
}

StorageScreen::~StorageScreen()
{
    iconRenderer.destroy();
}

void StorageScreen::showToast(AppState &state, const std::string &msg, int frames)
{
    if (!msg.empty())
    {
        state.toastMessage = msg;
        state.toastFrames = frames;
    }
}

SlotRef StorageScreen::getSelectedSlotRef() const
{
    if (focus == FocusArea::Party)
    {
        return SlotRef{SlotZone::Party, session.getCurrentBox(), partyCursor};
    }
    return SlotRef{SlotZone::SaveBox, session.getCurrentBox(), boxCursor};
}

const pksm::PKX *StorageScreen::getHighlightedPokemon() const
{
    if (focus == FocusArea::Party)
    {
        return session.getSlotPokemon(SlotRef{SlotZone::Party, session.getCurrentBox(), partyCursor});
    }
    return session.getSlotPokemon(SlotRef{SlotZone::SaveBox, session.getCurrentBox(), boxCursor});
}

void StorageScreen::syncBoxTitle()
{
    if (!session.isLoaded())
        return;
    int cur = session.getCurrentBox();
    int total = session.getMaxBoxes();
    std::string boxName = session.getLoadedSave().sav->boxName(cur);
    if (boxName.empty())
    {
        boxName = "BOX " + std::to_string(cur + 1);
    }
    saveBoxWidget.setTitle(boxName + " (" + std::to_string(cur + 1) + "/" + std::to_string(total) + ")");
}

void StorageScreen::requestExit(AppState &state, bool toGoodbye)
{
    if (session.isDirty())
    {
        exitToGoodbye = toGoodbye;
        isExitConfirmOpen = true;
    }
    else
    {
        session.reset();
        loadedSavePath.clear();
        state.nextScreen = toGoodbye ? ScreenId::Goodbye : ScreenId::SaveSelect;
    }
}

void StorageScreen::update(AppState &state)
{
    Screen::update(state);
    if (!session.isLoaded() || loadedSavePath != state.selectedSavePath)
    {
        focus = FocusArea::SaveBox;
        boxCursor = 0;
        partyCursor = 0;
        isExitConfirmOpen = false;
        isActionMenuOpen = false;
        isApplyConfirmOpen = false;
        isReleaseConfirmOpen = false;
        isCreateModalOpen = false;

        ActionResult res = session.load(state.selectedSavePath, state);
        if (!res.ok)
        {
            showToast(state, res.message, 150);
            state.nextScreen = ScreenId::SaveSelect;
            return;
        }
        loadedSavePath = state.selectedSavePath;
        syncBoxTitle();
    }
}
void StorageScreen::handleEvent(const SDL_Event &event, AppState &state)
{
    if (oskModal.isOpen())
    {
        OskResult res = oskModal.handleEvent(event);
        if (res == OskResult::Confirmed)
        {
            auto r = session.renameHeld(oskModal.getText());
            showToast(state, r.message, 110);
        }
        return;
    }
    if (isExitConfirmOpen)
    {
        handleExitModalEvent(event, state);
        return;
    }
    if (isActionMenuOpen)
    {
        handleActionMenuEvent(event, state);
        return;
    }
    if (isApplyConfirmOpen)
    {
        handleApplyConfirmEvent(event, state);
        return;
    }
    if (isReleaseConfirmOpen)
    {
        handleReleaseConfirmEvent(event, state);
        return;
    }
    if (isCreateModalOpen)
    {
        handleCreateModalEvent(event, state);
        return;
    }

    int maxBoxes = session.getMaxBoxes();
    int maxSlots = session.getMaxSlotsPerBox();

    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        switch (event.cbutton.button)
        {
        case SDL_CONTROLLER_BUTTON_START:
            requestExit(state, true);
            break;
        case SDL_CONTROLLER_BUTTON_B:
            if (session.isHolding())
            {
                auto res = session.returnHeldToOrigin();
                showToast(state, res.message, 90);
            }
            else
            {
                requestExit(state, false);
            }
            break;
        case SDL_CONTROLLER_BUTTON_X:
            if (session.isHolding())
            {
                actionMenuCursor = 0;
                isActionMenuOpen = true;
            }
            else if (state.safetyMode != SafetyMode::Normal)
            {
                createModalCursor = 0;
                isCreateModalOpen = true;
            }
            else
            {
                showToast(state, "Switch to Expert/Force mode to create Pokemon!", 110);
            }
            break;
        case SDL_CONTROLLER_BUTTON_A:
            if (session.isHolding())
            {
                auto res = session.placeOrSwap(getSelectedSlotRef(), false);
                if (!res.ok && res.message == "CONFIRM_APPLY")
                    isApplyConfirmOpen = true;
                else
                    showToast(state, res.message, 110);
            }
            else
            {
                auto res = session.pickUp(getSelectedSlotRef());
                showToast(state, res.message, 110);
            }
            break;
        case SDL_CONTROLLER_BUTTON_Y:
            if (session.isDirty())
            {
                auto res = session.saveToDisk(state);
                showToast(state, res.message, 140);
            }
            else
            {
                showToast(state, "No unsaved changes.", 90);
            }
            break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
            if (maxBoxes > 1)
            {
                session.setCurrentBox(session.getCurrentBox() - 1);
                syncBoxTitle();
            }
            break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
            if (maxBoxes > 1)
            {
                session.setCurrentBox(session.getCurrentBox() + 1);
                syncBoxTitle();
            }
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            if (focus == FocusArea::SaveBox)
            {
                int nextBox = boxCursor - BoxGridWidget::COLS;
                if (nextBox < 0)
                {
                    int col = boxCursor % BoxGridWidget::COLS;
                    int lastRow = (maxSlots - 1 - col) / BoxGridWidget::COLS;
                    nextBox = lastRow * BoxGridWidget::COLS + col;
                }
                boxCursor = nextBox;
            }
            else
            {
                partyCursor = (partyCursor - 1 + PartyColumnWidget::PARTY_SLOTS) % PartyColumnWidget::PARTY_SLOTS;
            }
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            if (focus == FocusArea::SaveBox)
            {
                int nextBox = boxCursor + BoxGridWidget::COLS;
                if (nextBox >= maxSlots)
                    nextBox = boxCursor % BoxGridWidget::COLS;
                boxCursor = nextBox;
            }
            else
            {
                partyCursor = (partyCursor + 1) % PartyColumnWidget::PARTY_SLOTS;
            }
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
            if (focus == FocusArea::Party)
            {
                focus = FocusArea::SaveBox;
                int row = std::min(partyCursor, (maxSlots - 1) / BoxGridWidget::COLS);
                boxCursor = std::min((row + 1) * BoxGridWidget::COLS - 1, maxSlots - 1);
            }
            else
            {
                int row = boxCursor / BoxGridWidget::COLS;
                int col = boxCursor % BoxGridWidget::COLS;
                if (col == 0)
                {
                    focus = FocusArea::Party;
                    partyCursor = std::min(row, PartyColumnWidget::PARTY_SLOTS - 1);
                }
                else
                {
                    boxCursor = row * BoxGridWidget::COLS + (col - 1);
                }
            }
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
            if (focus == FocusArea::SaveBox)
            {
                int row = boxCursor / BoxGridWidget::COLS;
                int col = boxCursor % BoxGridWidget::COLS;
                if (col == BoxGridWidget::COLS - 1 || boxCursor + 1 >= maxSlots)
                {
                    focus = FocusArea::Party;
                    partyCursor = std::min(row, PartyColumnWidget::PARTY_SLOTS - 1);
                }
                else
                {
                    boxCursor = row * BoxGridWidget::COLS + (col + 1);
                }
            }
            else
            {
                focus = FocusArea::SaveBox;
                int row = std::min(partyCursor, (maxSlots - 1) / BoxGridWidget::COLS);
                boxCursor = row * BoxGridWidget::COLS;
            }

            break;
        case SDL_CONTROLLER_BUTTON_BACK: // '-' button cycles SafetyMode
            if (state.safetyMode == SafetyMode::Normal)
                state.safetyMode = SafetyMode::Expert;
            else if (state.safetyMode == SafetyMode::Expert)
                state.safetyMode = SafetyMode::Force;
            else
                state.safetyMode = SafetyMode::Normal;
            showToast(state, state.safetyMode == SafetyMode::Force ? "Safety Mode: FORCE" : state.safetyMode == SafetyMode::Expert ? "Safety Mode: EXPERT"
                                                                                                                                   : "Safety Mode: NORMAL",
                      90);
            break;
        default:
            break;
        }
    }
    else if (event.type == SDL_FINGERDOWN)
    {
        if (pillBack.isTapped(event))
        {
            if (session.isHolding())
            {
                auto res = session.returnHeldToOrigin();
                showToast(state, res.message, 90);
            }
            else
                requestExit(state, false);
            return;
        }
        if (pillSave.isTapped(event))
        {
            if (session.isDirty())
            {
                auto res = session.saveToDisk(state);
                showToast(state, res.message, 140);
            }
            return;
        }
        if (pillPrevBox.isTapped(event) && maxBoxes > 1)
        {
            session.setCurrentBox(session.getCurrentBox() - 1);
            syncBoxTitle();
            return;
        }
        if (pillNextBox.isTapped(event) && maxBoxes > 1)
        {
            session.setCurrentBox(session.getCurrentBox() + 1);
            syncBoxTitle();
            return;
        }

        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);

        int boxHit = saveBoxWidget.hitTest(tx, ty);
        if (boxHit == -2 && maxBoxes > 1)
        {
            session.setCurrentBox(session.getCurrentBox() - 1);
            syncBoxTitle();
            return;
        }
        if (boxHit == -3 && maxBoxes > 1)
        {
            session.setCurrentBox(session.getCurrentBox() + 1);
            syncBoxTitle();
            return;
        }
        if (boxHit >= 0 && boxHit < maxSlots)
        {
            focus = FocusArea::SaveBox;
            boxCursor = boxHit;
            return;
        }

        int partyHit = partyWidget.hitTest(tx, ty);
        if (partyHit >= 0)
        {
            focus = FocusArea::Party;
            partyCursor = partyHit;
            return;
        }

        if (pillMenu.isTapped(event))
        {
            if (session.isHolding())
            {
                auto res = session.placeOrSwap(getSelectedSlotRef(), false);
                if (!res.ok && res.message == "CONFIRM_APPLY")
                    isApplyConfirmOpen = true;
                else
                    showToast(state, res.message, 110);
            }
            else
            {
                auto res = session.pickUp(getSelectedSlotRef());
                showToast(state, res.message, 110);
            }
            return;
        }
        if (pillActions.isTapped(event))
        {
            if (session.isHolding())
            {
                actionMenuCursor = 0;
                isActionMenuOpen = true;
            }
            else if (state.safetyMode != SafetyMode::Normal)
            {
                createModalCursor = 0;
                isCreateModalOpen = true;
            }
            return;
        }
        if (tx >= 710 && tx <= 710 + 168 && ty >= 32 && ty <= 32 + 36)
        {
            if (state.safetyMode == SafetyMode::Normal)
                state.safetyMode = SafetyMode::Expert;
            else if (state.safetyMode == SafetyMode::Expert)
                state.safetyMode = SafetyMode::Force;
            else
                state.safetyMode = SafetyMode::Normal;
            showToast(state, state.safetyMode == SafetyMode::Force ? "Safety Mode: FORCE" : state.safetyMode == SafetyMode::Expert ? "Safety Mode: EXPERT"
                                                                                                                                   : "Safety Mode: NORMAL",
                      90);
            return;
        }
    }
}
void StorageScreen::render(SDL_Renderer *renderer, const TextRenderer &text, const AppState &state)
{
    SDL_SetRenderDrawColor(renderer, 13, 18, 29, 255);
    SDL_RenderClear(renderer);

    SDL_Rect topBar = {24, 20, 1232, 60};
    SDL_SetRenderDrawColor(renderer, 20, 27, 42, 255);
    SDL_RenderFillRect(renderer, &topBar);
    SDL_SetRenderDrawColor(renderer, 48, 62, 88, 255);
    SDL_RenderDrawRect(renderer, &topBar);

    text.drawText(renderer, session.getGameTitle() + "  -  OT: " + session.getTrainerLabel(), 44, 36, {242, 247, 255, 255}, 24);

    std::string modeLabel = (state.safetyMode == SafetyMode::Force)    ? "MODE: FORCE"
                            : (state.safetyMode == SafetyMode::Expert) ? "MODE: EXPERT"
                                                                       : "MODE: NORMAL";
    SDL_Color modeCol = (state.safetyMode == SafetyMode::Force)    ? SDL_Color{235, 85, 95, 255}
                        : (state.safetyMode == SafetyMode::Expert) ? SDL_Color{235, 175, 55, 255}
                                                                   : SDL_Color{95, 175, 235, 255};
    SDL_Rect modeBadge = {710, 32, 168, 36};
    SDL_SetRenderDrawColor(renderer, 26, 36, 56, 255);
    SDL_RenderFillRect(renderer, &modeBadge);
    SDL_SetRenderDrawColor(renderer, modeCol.r, modeCol.g, modeCol.b, 255);
    SDL_RenderDrawRect(renderer, &modeBadge);
    text.drawCentered(renderer, modeLabel, modeBadge.x + modeBadge.w / 2, modeBadge.y + 7, modeCol, 16);

    if (const pksm::PKX *held = session.getHeldPokemon())
    {
        std::string heldName = i18n::species(pksm::Language::ENG, held->species());
        std::string heldStr = "HOLDING: " + heldName + " Lv." + std::to_string(held->level());
        SDL_Rect heldBadge = {430, 32, 268, 36};
        SDL_SetRenderDrawColor(renderer, 65, 42, 115, 255);
        SDL_RenderFillRect(renderer, &heldBadge);
        SDL_SetRenderDrawColor(renderer, 175, 115, 250, 255);
        SDL_RenderDrawRect(renderer, &heldBadge);
        text.drawCentered(renderer, heldStr, heldBadge.x + heldBadge.w / 2, heldBadge.y + 7, {242, 232, 255, 255}, 18);
    }

    if (session.isDirty())
    {
        SDL_Rect dirtyBadge = {1090, 32, 146, 36};
        SDL_SetRenderDrawColor(renderer, 225, 155, 40, 255);
        SDL_RenderFillRect(renderer, &dirtyBadge);
        text.drawCentered(renderer, "UNSAVED", dirtyBadge.x + dirtyBadge.w / 2, dirtyBadge.y + 7, {18, 22, 32, 255}, 18);
    }

    std::string dexText = "DEX: " + std::to_string(session.getDexCaught()) + "/" + std::to_string(session.getDexTotal());
    SDL_Rect dexBadge = {890, 32, 185, 36};
    SDL_SetRenderDrawColor(renderer, 30, 44, 70, 255);
    SDL_RenderFillRect(renderer, &dexBadge);
    SDL_SetRenderDrawColor(renderer, 70, 145, 225, 255);
    SDL_RenderDrawRect(renderer, &dexBadge);
    text.drawCentered(renderer, dexText, dexBadge.x + dexBadge.w / 2, dexBadge.y + 7, {165, 215, 255, 255}, 18);

    saveBoxWidget.render(renderer, text, iconRenderer, session.getBoxSlots(), session.getMaxSlotsPerBox(), focus == FocusArea::SaveBox, boxCursor);
    partyWidget.render(renderer, text, iconRenderer, session.getPartySlots(), focus == FocusArea::Party, partyCursor);
    bankBoxWidget.render(renderer, text, iconRenderer, session.getBankSlots(), BoxGridWidget::SLOTS_PER_BOX, false, -1);

    SDL_Rect infoBar = {24, 612, 1232, 32};
    SDL_SetRenderDrawColor(renderer, 18, 24, 38, 255);
    SDL_RenderFillRect(renderer, &infoBar);

    const pksm::PKX *hovered = getHighlightedPokemon();
    if (hovered && hovered->species() != pksm::Species::None)
    {
        std::string specName = i18n::species(pksm::Language::ENG, hovered->species());
        std::string nick = hovered->nickname();
        std::string info = specName;
        if (!nick.empty() && nick != specName)
            info += " (\"" + nick + "\")";
        info += "   Lv." + std::to_string(hovered->level());
        info += "   OT: " + hovered->otName();
        if (hovered->shiny())
            info += "   [SHINY]";
        text.drawText(renderer, info, 40, 618, {170, 215, 255, 255}, 18);
    }
    else
    {
        text.drawText(renderer, "Empty Slot", 40, 618, {115, 130, 160, 255}, 18);
    }

    bool validTarget = (focus == FocusArea::Party) || (boxCursor >= 0 && boxCursor < session.getMaxSlotsPerBox());
    pillMenu.setContent("A", session.isHolding() ? "PLACE" : "PICK UP",
                        validTarget ? SDL_Color{0, 175, 230, 255} : SDL_Color{85, 95, 115, 255});
    pillMenu.render(renderer, text);

    if (session.isHolding())
    {
        pillActions.setContent("X", "ACTIONS", {165, 105, 240, 255});
        pillActions.render(renderer, text);
    }
    else if (state.safetyMode != SafetyMode::Normal)
    {
        pillActions.setContent("X", "CREATE", {235, 165, 55, 255});
        pillActions.render(renderer, text);
    }
    pillSave.render(renderer, text);
    pillBack.render(renderer, text);
    pillPrevBox.render(renderer, text);
    pillNextBox.render(renderer, text);

    if (isCreateModalOpen)
        renderCreateModal(renderer, text);
    else if (isActionMenuOpen)
        renderActionMenu(renderer, text, state);
    else if (isApplyConfirmOpen)
        renderApplyConfirm(renderer, text);
    else if (isReleaseConfirmOpen)
        renderReleaseConfirm(renderer, text);
    else if (isExitConfirmOpen)
        renderExitModal(renderer, text);

    if (oskModal.isOpen())
    {
        oskModal.render(renderer, text);
    }
}

void StorageScreen::handleActionMenuEvent(const SDL_Event &event, AppState &state)
{
    const pksm::PKX *held = session.getHeldPokemon();
    if (!held)
    {
        isActionMenuOpen = false;
        return;
    }
    constexpr int NUM_OPTS = 6;

    auto executeOption = [&](int opt)
    {
        if (opt == 0)
        {
            auto res = session.tradeEvolveHeld();
            showToast(state, res.message, 120);
            if (res.ok)
                isActionMenuOpen = false;
        }
        else if (opt == 1)
        {
            isActionMenuOpen = false;
            int maxChars = (session.getDexTotal() <= 649) ? 10 : 12; // Gen 1-5: 10 chars, Gen 6-7: 12 chars
            oskModal.open("RENAME POKEMON", held->nickname(), maxChars);
        }
        else if (opt == 2)
        {
            auto res = session.healHeld();
            showToast(state, res.message, 110);
            if (res.ok)
                isActionMenuOpen = false;
        }
        else if (opt == 3)
        {
            auto res = session.toggleHeldShiny(state.safetyMode);
            showToast(state, res.message, 110);
            if (res.ok)
                isActionMenuOpen = false;
        }
        else if (opt == 4)
        {
            if (state.safetyMode == SafetyMode::Normal)
            {
                showToast(state, "Switch to Expert/Force mode to Clone!", 110);
                return;
            }
            auto res = session.cloneHeldToOrigin();
            showToast(state, res.message, 110);
            if (res.ok)
                isActionMenuOpen = false;
        }
        else if (opt == 5)
        {
            isActionMenuOpen = false;
            auto res = session.returnHeldToOrigin();
            showToast(state, res.message, 90);
        }
        else if (opt == 6)
        {
            isActionMenuOpen = false;
            isReleaseConfirmOpen = true;
        }
    };

    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        switch (event.cbutton.button)
        {
        case SDL_CONTROLLER_BUTTON_B:
        case SDL_CONTROLLER_BUTTON_X:
            isActionMenuOpen = false;
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            actionMenuCursor = (actionMenuCursor + NUM_OPTS - 1) % NUM_OPTS;
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            actionMenuCursor = (actionMenuCursor + 1) % NUM_OPTS;
            break;
        case SDL_CONTROLLER_BUTTON_A:
            executeOption(actionMenuCursor);
            break;
        default:
            break;
        }
    }
    else if (event.type == SDL_FINGERDOWN)
    {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);
        for (int i = 0; i < NUM_OPTS; ++i)
        {
            SDL_Rect r = {390, 186 + i * 52, 500, 44};
            if (tx >= r.x && tx <= r.x + r.w && ty >= r.y && ty <= r.y + r.h)
            {
                actionMenuCursor = i;
                executeOption(i);
                return;
            }
        }
        SDL_Rect closeBtn = {520, 560, 240, 42};
        if (tx >= closeBtn.x && tx <= closeBtn.x + closeBtn.w && ty >= closeBtn.y && ty <= closeBtn.y + closeBtn.h)
        {
            isActionMenuOpen = false;
        }
    }
}

void StorageScreen::renderActionMenu(SDL_Renderer *renderer, const TextRenderer &text, const AppState &state) const
{
    const pksm::PKX *held = session.getHeldPokemon();
    if (!held)
        return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 6, 10, 18, 205);
    SDL_Rect dim = {0, 0, 1280, 720};
    SDL_RenderFillRect(renderer, &dim);

    SDL_Rect modal = {340, 110, 600, 498};
    SDL_SetRenderDrawColor(renderer, 22, 30, 48, 255);
    SDL_RenderFillRect(renderer, &modal);
    SDL_SetRenderDrawColor(renderer, 165, 105, 240, 255);
    SDL_RenderDrawRect(renderer, &modal);

    std::string heldName = i18n::species(pksm::Language::ENG, held->species());
    text.drawCentered(renderer, "HELD SANDBOX: " + heldName, 640, 134, {242, 247, 255, 255}, 26);
    text.drawCentered(renderer, "Choose an action for your buffered Pokemon", 640, 170, {165, 185, 220, 255}, 17);

    pksm::Species targetSpec = pksm::Species::None;
    bool consumesItem = false;
    bool canEvo = session.canTradeEvolve(*held, targetSpec, consumesItem);
    bool isExpert = (state.safetyMode != SafetyMode::Normal);
    bool canClone = isExpert && session.canCloneHeld();

    const std::string labels[7] = {
        canEvo ? ("TRADE EVOLVE -> " + i18n::species(pksm::Language::ENG, targetSpec)) : "TRADE EVOLVE (INELIGIBLE)",
        "RENAME POKEMON (" + held->nickname() + ")",
        "HEAL HP & RESTORE PP",
        isExpert ? (held->shiny() ? "SHINY: ON (REMOVE SHINY)" : "SHINY: OFF (MAKE SHINY)") : "TOGGLE SHINY (EXPERT/FORCE)",
        canClone ? "CLONE TO ORIGINAL SLOT" : "CLONE TO ORIGIN (UNAVAILABLE)",
        "RETURN TO ORIGINAL SLOT",
        "RELEASE POKEMON FROM SANDBOX"};
    const bool enabled[7] = {canEvo, true, true, isExpert, canClone, true, true};

    for (int i = 0; i < 7; ++i)
    {
        SDL_Rect r = {390, 186 + i * 52, 500, 44};
        bool sel = (actionMenuCursor == i);
        SDL_SetRenderDrawColor(renderer, sel ? 55 : 32, sel ? 80 : 44, sel ? 125 : 70, 255);
        SDL_RenderFillRect(renderer, &r);
        SDL_Color border = (i == 6)     ? SDL_Color{225, 75, 85, 255}
                           : enabled[i] ? SDL_Color{85, 210, 140, 255}
                                        : SDL_Color{75, 85, 105, 255};
        SDL_SetRenderDrawColor(renderer, border.r, border.g, border.b, 255);
        SDL_RenderDrawRect(renderer, &r);
        SDL_Color txtCol = (i == 6)     ? SDL_Color{255, 155, 165, 255}
                           : enabled[i] ? SDL_Color{225, 245, 235, 255}
                                        : SDL_Color{125, 135, 160, 255};
        text.drawCentered(renderer, labels[i], 640, r.y + 11, txtCol, 19);
    }
    SDL_Rect closeBtn = {520, 560, 240, 42};
    SDL_SetRenderDrawColor(renderer, 46, 58, 84, 255);
    SDL_RenderFillRect(renderer, &closeBtn);
    text.drawCentered(renderer, "[B] CLOSE", 640, closeBtn.y + 10, {210, 220, 240, 255}, 18);
}
void StorageScreen::handleReleaseConfirmEvent(const SDL_Event &event, AppState &state)
{
    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        if (event.cbutton.button == SDL_CONTROLLER_BUTTON_A)
        {
            isReleaseConfirmOpen = false;
            auto res = session.releaseHeld();
            showToast(state, res.message, 110);
        }
        else if (event.cbutton.button == SDL_CONTROLLER_BUTTON_B)
        {
            isReleaseConfirmOpen = false;
        }
    }
    else if (event.type == SDL_FINGERDOWN)
    {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);
        SDL_Rect confirmBtn = {390, 415, 220, 52};
        SDL_Rect cancelBtn = {670, 415, 220, 52};
        if (tx >= confirmBtn.x && tx <= confirmBtn.x + confirmBtn.w && ty >= confirmBtn.y && ty <= confirmBtn.y + confirmBtn.h)
        {
            isReleaseConfirmOpen = false;
            auto res = session.releaseHeld();
            showToast(state, res.message, 110);
        }
        else if (tx >= cancelBtn.x && tx <= cancelBtn.x + cancelBtn.w && ty >= cancelBtn.y && ty <= cancelBtn.y + cancelBtn.h)
        {
            isReleaseConfirmOpen = false;
        }
    }
}

void StorageScreen::renderReleaseConfirm(SDL_Renderer *renderer, const TextRenderer &text) const
{
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 6, 10, 18, 205);
    SDL_Rect dim = {0, 0, 1280, 720};
    SDL_RenderFillRect(renderer, &dim);

    SDL_Rect modal = {340, 220, 600, 275};
    SDL_SetRenderDrawColor(renderer, 22, 30, 48, 255);
    SDL_RenderFillRect(renderer, &modal);
    SDL_SetRenderDrawColor(renderer, 225, 75, 85, 255);
    SDL_RenderDrawRect(renderer, &modal);

    text.drawCentered(renderer, "RELEASE POKEMON?", 640, 252, {255, 130, 140, 255}, 26);
    text.drawCentered(renderer, "This will delete the held Pokemon from RAM.", 640, 308, {230, 238, 252, 255}, 20);
    text.drawCentered(renderer, "(Only permanent once you save with [Y].)", 640, 342, {185, 200, 225, 255}, 18);

    SDL_Rect confirmBtn = {390, 415, 220, 52};
    SDL_SetRenderDrawColor(renderer, 210, 65, 75, 255);
    SDL_RenderFillRect(renderer, &confirmBtn);
    text.drawCentered(renderer, "[A] RELEASE", confirmBtn.x + confirmBtn.w / 2, confirmBtn.y + 13, {255, 255, 255, 255}, 20);

    SDL_Rect cancelBtn = {670, 415, 220, 52};
    SDL_SetRenderDrawColor(renderer, 52, 68, 98, 255);
    SDL_RenderFillRect(renderer, &cancelBtn);
    text.drawCentered(renderer, "[B] CANCEL", cancelBtn.x + cancelBtn.w / 2, cancelBtn.y + 13, {255, 255, 255, 255}, 20);
}

void StorageScreen::handleApplyConfirmEvent(const SDL_Event &event, AppState &state)
{
    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        if (event.cbutton.button == SDL_CONTROLLER_BUTTON_A)
        {
            isApplyConfirmOpen = false;
            auto res = session.placeOrSwap(getSelectedSlotRef(), true);
            showToast(state, res.message, 110);
        }
        else if (event.cbutton.button == SDL_CONTROLLER_BUTTON_B)
        {
            isApplyConfirmOpen = false;
        }
    }
    else if (event.type == SDL_FINGERDOWN)
    {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);
        SDL_Rect applyBtn = {390, 415, 220, 52};
        SDL_Rect cancelBtn = {670, 415, 220, 52};
        if (tx >= applyBtn.x && tx <= applyBtn.x + applyBtn.w && ty >= applyBtn.y && ty <= applyBtn.y + applyBtn.h)
        {
            isApplyConfirmOpen = false;
            auto res = session.placeOrSwap(getSelectedSlotRef(), true);
            showToast(state, res.message, 110);
        }
        else if (tx >= cancelBtn.x && tx <= cancelBtn.x + cancelBtn.w && ty >= cancelBtn.y && ty <= cancelBtn.y + cancelBtn.h)
        {
            isApplyConfirmOpen = false;
        }
    }
}

void StorageScreen::renderApplyConfirm(SDL_Renderer *renderer, const TextRenderer &text) const
{
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 6, 10, 18, 205);
    SDL_Rect dim = {0, 0, 1280, 720};
    SDL_RenderFillRect(renderer, &dim);

    SDL_Rect modal = {340, 220, 600, 275};
    SDL_SetRenderDrawColor(renderer, 22, 30, 48, 255);
    SDL_RenderFillRect(renderer, &modal);
    SDL_SetRenderDrawColor(renderer, 85, 210, 140, 255);
    SDL_RenderDrawRect(renderer, &modal);

    text.drawCentered(renderer, "APPLY BUFFERED CHANGES?", 640, 252, {135, 245, 175, 255}, 26);
    text.drawCentered(renderer, "Your held Pokemon was modified in RAM.", 640, 308, {230, 238, 252, 255}, 20);
    text.drawCentered(renderer, "Place it into this slot now?", 640, 342, {185, 200, 225, 255}, 20);

    SDL_Rect applyBtn = {390, 415, 220, 52};
    SDL_SetRenderDrawColor(renderer, 45, 175, 105, 255);
    SDL_RenderFillRect(renderer, &applyBtn);
    text.drawCentered(renderer, "[A] APPLY", applyBtn.x + applyBtn.w / 2, applyBtn.y + 13, {255, 255, 255, 255}, 20);

    SDL_Rect cancelBtn = {670, 415, 220, 52};
    SDL_SetRenderDrawColor(renderer, 52, 68, 98, 255);
    SDL_RenderFillRect(renderer, &cancelBtn);
    text.drawCentered(renderer, "[B] CANCEL", cancelBtn.x + cancelBtn.w / 2, cancelBtn.y + 13, {255, 255, 255, 255}, 20);
}

void StorageScreen::handleCreateModalEvent(const SDL_Event &event, AppState &state)
{
    uint16_t maxSpec = static_cast<uint16_t>(std::max(1, session.getDexTotal()));

    auto stepSpecies = [&](int delta)
    {
        int next = static_cast<int>(createSpeciesId) + delta;
        if (next < 1)
            next = maxSpec;
        if (next > maxSpec)
            next = 1;
        createSpeciesId = static_cast<uint16_t>(next);
    };
    auto stepLevel = [&](int delta)
    {
        int next = static_cast<int>(createLevel) + delta;
        if (next < 1)
            next = 100;
        if (next > 100)
            next = 1;
        createLevel = static_cast<uint8_t>(next);
    };

    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        switch (event.cbutton.button)
        {
        case SDL_CONTROLLER_BUTTON_B:
            isCreateModalOpen = false;
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            createModalCursor = (createModalCursor + 3) % 4;
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            createModalCursor = (createModalCursor + 1) % 4;
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
            if (createModalCursor == 0)
                stepSpecies(-1);
            else if (createModalCursor == 1)
                stepLevel(-1);
            else if (createModalCursor == 2)
                createShiny = !createShiny;
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
            if (createModalCursor == 0)
                stepSpecies(1);
            else if (createModalCursor == 1)
                stepLevel(1);
            else if (createModalCursor == 2)
                createShiny = !createShiny;
            break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
            if (createModalCursor == 0)
                stepSpecies(-10);
            else if (createModalCursor == 1)
                stepLevel(-10);
            break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
            if (createModalCursor == 0)
                stepSpecies(10);
            else if (createModalCursor == 1)
                stepLevel(10);
            break;
        case SDL_CONTROLLER_BUTTON_A:
            if (createModalCursor == 2)
            {
                createShiny = !createShiny;
            }
            else if (createModalCursor == 3)
            {
                auto res = session.createInSandbox(createSpeciesId, createLevel, createShiny, state.safetyMode);
                showToast(state, res.message, 120);
                isCreateModalOpen = false;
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
        SDL_Rect confirmBtn = {390, 475, 230, 50};
        SDL_Rect cancelBtn = {660, 475, 230, 50};
        if (tx >= confirmBtn.x && tx <= confirmBtn.x + confirmBtn.w && ty >= confirmBtn.y && ty <= confirmBtn.y + confirmBtn.h)
        {
            auto res = session.createInSandbox(createSpeciesId, createLevel, createShiny, state.safetyMode);
            showToast(state, res.message, 120);
            isCreateModalOpen = false;
        }
        else if (tx >= cancelBtn.x && tx <= cancelBtn.x + cancelBtn.w && ty >= cancelBtn.y && ty <= cancelBtn.y + cancelBtn.h)
        {
            isCreateModalOpen = false;
        }
    }
}

void StorageScreen::renderCreateModal(SDL_Renderer *renderer, const TextRenderer &text) const
{
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 6, 10, 18, 205);
    SDL_Rect dim = {0, 0, 1280, 720};
    SDL_RenderFillRect(renderer, &dim);

    SDL_Rect modal = {330, 165, 620, 385};
    SDL_SetRenderDrawColor(renderer, 22, 30, 48, 255);
    SDL_RenderFillRect(renderer, &modal);
    SDL_SetRenderDrawColor(renderer, 235, 165, 55, 255);
    SDL_RenderDrawRect(renderer, &modal);

    text.drawCentered(renderer, "CREATE POKEMON IN SANDBOX", 640, 192, {250, 205, 85, 255}, 26);
    text.drawCentered(renderer, "D-Pad Left/Right (+/-1)   L/R (+/-10)", 640, 228, {160, 180, 215, 255}, 16);

    pksm::Species spec = static_cast<pksm::Species>(createSpeciesId);
    std::string specLabel = "#" + std::to_string(createSpeciesId) + "  " + i18n::species(pksm::Language::ENG, spec);

    const std::string rows[3] = {
        "SPECIES:  <  " + specLabel + "  >",
        "LEVEL:    <  Lv." + std::to_string(createLevel) + "  >",
        std::string("SHINY:    <  ") + (createShiny ? "YES (SHINY)" : "NO (NORMAL)") + "  >"};

    for (int i = 0; i < 3; ++i)
    {
        SDL_Rect r = {385, 268 + i * 62, 510, 48};
        bool sel = (createModalCursor == i);
        SDL_SetRenderDrawColor(renderer, sel ? 52 : 30, sel ? 75 : 42, sel ? 118 : 66, 255);
        SDL_RenderFillRect(renderer, &r);
        SDL_SetRenderDrawColor(renderer, sel ? 95 : 55, sel ? 195 : 75, sel ? 255 : 108, 255);
        SDL_RenderDrawRect(renderer, &r);
        text.drawCentered(renderer, rows[i], 640, r.y + 13, {240, 246, 255, 255}, 20);
    }
    SDL_Rect confirmBtn = {390, 475, 230, 50};
    bool confirmSel = (createModalCursor == 3);
    SDL_SetRenderDrawColor(renderer, confirmSel ? 55 : 38, confirmSel ? 195 : 145, confirmSel ? 115 : 90, 255);
    SDL_RenderFillRect(renderer, &confirmBtn);
    text.drawCentered(renderer, "[A] CREATE", confirmBtn.x + confirmBtn.w / 2, confirmBtn.y + 13, {255, 255, 255, 255}, 20);
    SDL_Rect cancelBtn = {660, 475, 230, 50};
    SDL_SetRenderDrawColor(renderer, 52, 68, 98, 255);
    SDL_RenderFillRect(renderer, &cancelBtn);
    text.drawCentered(renderer, "[B] CANCEL", cancelBtn.x + cancelBtn.w / 2, cancelBtn.y + 13, {255, 255, 255, 255}, 20);
}
void StorageScreen::handleExitModalEvent(const SDL_Event &event, AppState &state)
{
    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        if (event.cbutton.button == SDL_CONTROLLER_BUTTON_A)
        {
            bool toGoodbye = exitToGoodbye;
            session.reset();
            loadedSavePath.clear();
            state.nextScreen = toGoodbye ? ScreenId::Goodbye : ScreenId::SaveSelect;
        }
        else if (event.cbutton.button == SDL_CONTROLLER_BUTTON_B)
        {
            isExitConfirmOpen = false;
        }
    }
    else if (event.type == SDL_FINGERDOWN)
    {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);
        SDL_Rect discardBtn = {390, 415, 220, 52};
        SDL_Rect cancelBtn = {670, 415, 220, 52};
        if (tx >= discardBtn.x && tx <= discardBtn.x + discardBtn.w && ty >= discardBtn.y && ty <= discardBtn.y + discardBtn.h)
        {
            bool toGoodbye = exitToGoodbye;
            session.reset();
            loadedSavePath.clear();
            state.nextScreen = toGoodbye ? ScreenId::Goodbye : ScreenId::SaveSelect;
        }
        else if (tx >= cancelBtn.x && tx <= cancelBtn.x + cancelBtn.w && ty >= cancelBtn.y && ty <= cancelBtn.y + cancelBtn.h)
        {
            isExitConfirmOpen = false;
        }
    }
}
void StorageScreen::renderExitModal(SDL_Renderer *renderer, const TextRenderer &text) const
{
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 6, 10, 18, 205);
    SDL_Rect dim = {0, 0, 1280, 720};
    SDL_RenderFillRect(renderer, &dim);
    SDL_Rect modal = {340, 220, 600, 275};
    SDL_SetRenderDrawColor(renderer, 22, 30, 48, 255);
    SDL_RenderFillRect(renderer, &modal);
    SDL_SetRenderDrawColor(renderer, 235, 175, 55, 255);
    SDL_RenderDrawRect(renderer, &modal);
    text.drawCentered(renderer, "UNSAVED CHANGES", 640, 252, {250, 200, 75, 255}, 28);
    text.drawCentered(renderer, "You have unsaved edits in RAM.", 640, 308, {230, 238, 252, 255}, 22);
    text.drawCentered(renderer, "Discard changes and leave?", 640, 342, {185, 200, 225, 255}, 20);
    SDL_Rect discardBtn = {390, 415, 220, 52};
    SDL_SetRenderDrawColor(renderer, 210, 65, 75, 255);
    SDL_RenderFillRect(renderer, &discardBtn);
    text.drawCentered(renderer, "[A] DISCARD", discardBtn.x + discardBtn.w / 2, discardBtn.y + 13, {255, 255, 255, 255}, 20);
    SDL_Rect cancelBtn = {670, 415, 220, 52};
    SDL_SetRenderDrawColor(renderer, 52, 68, 98, 255);
    SDL_RenderFillRect(renderer, &cancelBtn);
    text.drawCentered(renderer, "[B] CANCEL", cancelBtn.x + cancelBtn.w / 2, cancelBtn.y + 13, {255, 255, 255, 255}, 20);
}