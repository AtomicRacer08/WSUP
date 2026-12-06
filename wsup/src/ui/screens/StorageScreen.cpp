#include "StorageScreen.hpp"
#include "utils/i18n.hpp"
#include <algorithm>
#include <cctype>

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

void StorageScreen::resetState()
{
    activeSave.sav.reset();
    activeSave.buffer.clear();
    loadedSavePath.clear();
    cachedBoxSlots.clear();
    cachedPartySlots.clear();
    currentBox = 0;
    maxBoxes = 1;
    focus = FocusArea::SaveBox;
    boxCursor = 0;
    partyCursor = 0;
    isDirty = false;
    isExitConfirmOpen = false;
    exitToGoodbye = false;
    heldPokemon.reset();
    heldFromParty = false;
    heldOriginBox = 0;
    heldOriginSlot = 0;
    heldWasEdited = false;
    isActionMenuOpen = false;
    actionMenuCursor = 0;
    isApplyConfirmOpen = false;
    isCreateModalOpen = false;
    createModalCursor = 0;
}

void StorageScreen::loadActiveSave(AppState &state)
{
    resetState();
    if (state.selectedSavePath.empty())
    {
        state.nextScreen = ScreenId::SaveSelect;
        return;
    }

    // SaveManager::loadSave unwraps m2engage/Jagoomba/DS/3DS into activeSave.sav in RAM
    if (!SaveManager::loadSave(state.selectedSavePath, activeSave) || !activeSave.sav)
    {
        state.toastMessage = "Failed to load save into RAM!";
        state.toastFrames = 150;
        state.nextScreen = ScreenId::SaveSelect;
        return;
    }

    loadedSavePath = state.selectedSavePath;
    gameTitle = SaveManager::refineGameName(state.selectedSavePath, activeSave.sav->version());
    trainerLabel = activeSave.sav->otName().empty() ? "TRAINER" : activeSave.sav->otName();
    maxBoxes = std::max(1, static_cast<int>(activeSave.sav->maxBoxes()));
    int perBox = static_cast<int>(activeSave.sav->maxSlot()) / maxBoxes;
    maxSlotsPerBox = std::clamp(perBox, 1, BoxGridWidget::SLOTS_PER_BOX);
    dexCaughtCount = static_cast<int>(activeSave.sav->dexCaught());
    dexTotalCount = static_cast<int>(activeSave.sav->maxSpecies());
    currentBox = 0;
    refreshCachedSlots();
}

void StorageScreen::refreshCachedSlots()
{
    cachedBoxSlots.clear();
    cachedPartySlots.clear();
    if (!activeSave.sav)
        return;

    std::string boxName = activeSave.sav->boxName(currentBox);
    if (boxName.empty())
    {
        boxName = "BOX " + std::to_string(currentBox + 1);
    }
    saveBoxWidget.setTitle(boxName + " (" + std::to_string(currentBox + 1) + "/" + std::to_string(maxBoxes) + ")");

    int slotsInBox = std::min(BoxGridWidget::SLOTS_PER_BOX, static_cast<int>(maxSlotsPerBox));
    cachedBoxSlots.resize(BoxGridWidget::SLOTS_PER_BOX);
    for (int i = 0; i < slotsInBox; ++i)
    {
        cachedBoxSlots[i] = activeSave.sav->pkm(currentBox, i);
    }

    cachedPartySlots.resize(PartyColumnWidget::PARTY_SLOTS);
    int partyCount = static_cast<int>(activeSave.sav->partyCount());
    for (int i = 0; i < PartyColumnWidget::PARTY_SLOTS; ++i)
    {
        if (i < partyCount)
        {
            cachedPartySlots[i] = activeSave.sav->pkm(i);
        }
    }
}

bool StorageScreen::commitSaveToDisk(AppState &state)
{
    if (!activeSave.sav || loadedSavePath.empty())
        return false;

    if (heldPokemon)
    {
        state.toastMessage = "Place or return your held Pokemon before saving!";
        state.toastFrames = 130;
        return false;
    }

    if (state.autoBackupOnEdit)
    {
        SaveSlotInfo autoSlot;
        autoSlot.filePath = loadedSavePath;
        autoSlot.gameName = gameTitle;
        autoSlot.folderName = gameTitle;
        for (char &c : autoSlot.folderName)
        {
            if (c == ' ')
                c = '_';
        }
        autoSlot.trainerName = trainerLabel;
        autoSlot.isValid = true;

        std::string backupFile;
        if (!SaveManager::createBackup(autoSlot, backupFile) && state.safetyMode == SafetyMode::Normal)
        {
            state.toastMessage = "Auto-backup failed! Save aborted (check SD).";
            state.toastFrames = 150;
            return false;
        }
    }

    activeSave.sav->finishEditing();
    auto rawData = activeSave.sav->rawData();
    std::vector<uint8_t> outBytes(rawData.get(), rawData.get() + activeSave.sav->getLength());

    if (SaveManager::writeSaveBuffer(loadedSavePath, outBytes))
    {
        isDirty = false;
        refreshCachedSlots();
        state.toastMessage = state.autoBackupOnEdit
                                 ? ("Auto-backed up & saved " + gameTitle + "!")
                                 : ("Saved changes to " + gameTitle + "!");
        state.toastFrames = 140;
        return true;
    }

    state.toastMessage = "Failed to write save file!";
    state.toastFrames = 150;
    return false;
}

void StorageScreen::requestExit(AppState &state, bool toGoodbye)
{
    if (isDirty)
    {
        exitToGoodbye = toGoodbye;
        isExitConfirmOpen = true;
    }
    else
    {
        resetState();
        state.nextScreen = toGoodbye ? ScreenId::Goodbye : ScreenId::SaveSelect;
    }
}

void StorageScreen::pickUpSelected(AppState &state)
{
    if (!activeSave.sav || heldPokemon)
        return;

    if (focus == FocusArea::Party)
    {
        if (partyCursor < 0 || partyCursor >= static_cast<int>(cachedPartySlots.size()) ||
            !cachedPartySlots[partyCursor] || cachedPartySlots[partyCursor]->species() == pksm::Species::None)
        {
            return;
        }
        int nonEmptyParty = 0;
        for (const auto &p : cachedPartySlots)
        {
            if (p && p->species() != pksm::Species::None)
                nonEmptyParty++;
        }
        if (nonEmptyParty <= 1)
        {
            state.toastMessage = "Cannot remove your last Party Pokemon!";
            state.toastFrames = 120;
            return;
        }

        heldPokemon = cachedPartySlots[partyCursor]->clone();
        heldFromParty = true;
        heldOriginBox = currentBox;
        heldOriginSlot = partyCursor;
        heldWasEdited = false;

        auto emptyPkm = activeSave.sav->emptyPkm();
        activeSave.sav->pkm(*emptyPkm, partyCursor);
        activeSave.sav->fixParty();
        wasDirtyBeforePickup = isDirty;
        heldWasSwapped = false;
        isDirty = true;
        refreshCachedSlots();
    }
    else
    {
        if (boxCursor < 0 || boxCursor >= maxSlotsPerBox ||
            boxCursor >= static_cast<int>(cachedBoxSlots.size()) ||
            !cachedBoxSlots[boxCursor] || cachedBoxSlots[boxCursor]->species() == pksm::Species::None)
        {
            return;
        }

        heldPokemon = cachedBoxSlots[boxCursor]->clone();
        heldFromParty = false;
        heldOriginBox = currentBox;
        heldOriginSlot = boxCursor;
        heldWasEdited = false;

        auto emptyPkm = activeSave.sav->emptyPkm();
        activeSave.sav->pkm(*emptyPkm, currentBox, boxCursor, false);
        wasDirtyBeforePickup = isDirty;
        heldWasSwapped = false;
        isDirty = true;
        refreshCachedSlots();
    }
}

void StorageScreen::placeOrSwapSelected(AppState &state, bool confirmedBufferedApply)
{
    if (!activeSave.sav || !heldPokemon)
        return;

    if (heldWasEdited && !confirmedBufferedApply)
    {
        isApplyConfirmOpen = true;
        return;
    }

    if (focus == FocusArea::Party)
    {
        if (partyCursor < 0 || partyCursor >= PartyColumnWidget::PARTY_SLOTS)
            return;

        std::unique_ptr<pksm::PKX> displaced;
        if (partyCursor < static_cast<int>(cachedPartySlots.size()) &&
            cachedPartySlots[partyCursor] && cachedPartySlots[partyCursor]->species() != pksm::Species::None)
        {
            displaced = cachedPartySlots[partyCursor]->clone();
        }

        int targetSlot = std::min(partyCursor, static_cast<int>(activeSave.sav->partyCount()));
        activeSave.sav->pkm(*heldPokemon, targetSlot);
        activeSave.sav->fixParty();

        heldPokemon = std::move(displaced);
        if (heldPokemon)
        {
            heldWasSwapped = true;
        }
        heldWasEdited = false;
        isDirty = true;
        refreshCachedSlots();
    }
    else
    {
        if (boxCursor < 0 || boxCursor >= maxSlotsPerBox)
        {
            state.toastMessage = "Slot unavailable in this game (max " + std::to_string(maxSlotsPerBox) + "/box)!";
            state.toastFrames = 110;
            return;
        }

        std::unique_ptr<pksm::PKX> displaced;
        if (boxCursor < static_cast<int>(cachedBoxSlots.size()) &&
            cachedBoxSlots[boxCursor] && cachedBoxSlots[boxCursor]->species() != pksm::Species::None)
        {
            displaced = cachedBoxSlots[boxCursor]->clone();
        }

        activeSave.sav->pkm(*heldPokemon, currentBox, boxCursor, false);

        activeSave.sav->finishEditing();
        heldPokemon = std::move(displaced);
        if (heldPokemon)
        {
            heldWasSwapped = true;
        }
        heldWasEdited = false;
        isDirty = true;
        refreshCachedSlots();
    }
}

void StorageScreen::returnHeldToOrigin(AppState &state)
{
    if (!activeSave.sav || !heldPokemon)
        return;

    if (heldFromParty)
    {
        int slot = std::min(heldOriginSlot, static_cast<int>(activeSave.sav->partyCount()));
        activeSave.sav->pkm(*heldPokemon, slot);
        activeSave.sav->fixParty();
    }
    else
    {
        activeSave.sav->pkm(*heldPokemon, heldOriginBox, heldOriginSlot, false);
        activeSave.sav->finishEditing();
    }

    if (!heldWasEdited && !heldWasSwapped)
    {
        isDirty = wasDirtyBeforePickup;
    }

    heldPokemon.reset();
    heldWasEdited = false;
    refreshCachedSlots();
    state.toastMessage = "Returned Pokemon to original slot.";
    state.toastFrames = 90;
}

bool StorageScreen::canTradeEvolve(const pksm::PKX &pkm, pksm::Species &outTargetSpecies, bool &outConsumesItem) const
{
    outTargetSpecies = pksm::Species::None;
    outConsumesItem = false;
    if (pkm.egg())
        return false;

    pksm::Species spec = pkm.species();
    uint16_t item = pkm.heldItem();
    uint16_t maxSpec = activeSave.sav ? static_cast<uint16_t>(activeSave.sav->maxSpecies()) : 721;

    auto accept = [&](pksm::Species target, bool consumes) -> bool
    {
        if (static_cast<uint16_t>(target) > maxSpec)
            return false;
        outTargetSpecies = target;
        outConsumesItem = consumes;
        return true;
    };

    // Gen 1 classic trade evolutions (no item required)
    if (spec == pksm::Species::Kadabra)
        return accept(pksm::Species::Alakazam, false);
    if (spec == pksm::Species::Machoke)
        return accept(pksm::Species::Machamp, false);
    if (spec == pksm::Species::Graveler)
        return accept(pksm::Species::Golem, false);
    if (spec == pksm::Species::Haunter)
        return accept(pksm::Species::Gengar, false);

    // Gen 5-6 classic trade evolutions (no item required)
    if (spec == pksm::Species::Boldore)
        return accept(pksm::Species::Gigalith, false);
    if (spec == pksm::Species::Gurdurr)
        return accept(pksm::Species::Conkeldurr, false);
    if (spec == pksm::Species::Phantump)
        return accept(pksm::Species::Trevenant, false);
    if (spec == pksm::Species::Pumpkaboo)
        return accept(pksm::Species::Gourgeist, false);

    // Item-held trade evolutions (Gen 2-6 item IDs)
    if (spec == pksm::Species::Poliwhirl && item == 221)
        return accept(pksm::Species::Politoed, true);
    if (spec == pksm::Species::Slowpoke && item == 221)
        return accept(pksm::Species::Slowking, true);
    if (spec == pksm::Species::Onix && item == 233)
        return accept(pksm::Species::Steelix, true);
    if (spec == pksm::Species::Scyther && item == 233)
        return accept(pksm::Species::Scizor, true);
    if (spec == pksm::Species::Seadra && item == 235)
        return accept(pksm::Species::Kingdra, true);
    if (spec == pksm::Species::Porygon && item == 252)
        return accept(pksm::Species::Porygon2, true);
    if (spec == pksm::Species::Clamperl && item == 226)
        return accept(pksm::Species::Huntail, true);
    if (spec == pksm::Species::Clamperl && item == 227)
        return accept(pksm::Species::Gorebyss, true);
    if (spec == pksm::Species::Rhydon && item == 321)
        return accept(pksm::Species::Rhyperior, true);
    if (spec == pksm::Species::Electabuzz && item == 322)
        return accept(pksm::Species::Electivire, true);
    if (spec == pksm::Species::Magmar && item == 323)
        return accept(pksm::Species::Magmortar, true);
    if (spec == pksm::Species::Porygon2 && item == 324)
        return accept(pksm::Species::PorygonZ, true);
    if (spec == pksm::Species::Dusclops && item == 325)
        return accept(pksm::Species::Dusknoir, true);
    if (spec == pksm::Species::Feebas && item == 537)
        return accept(pksm::Species::Milotic, true);
    if (spec == pksm::Species::Spritzee && item == 647)
        return accept(pksm::Species::Aromatisse, true);
    if (spec == pksm::Species::Swirlix && item == 646)
        return accept(pksm::Species::Slurpuff, true);

    return false;
}

bool StorageScreen::performTradeEvolution(AppState &state)
{
    if (!activeSave.sav || !heldPokemon)
        return false;

    pksm::Species oldSpec = heldPokemon->species();
    pksm::Species targetSpec = pksm::Species::None;
    bool consumesItem = false;
    if (!canTradeEvolve(*heldPokemon, targetSpec, consumesItem))
    {
        return false;
    }

    pksm::Language matchedLang = heldPokemon->language();
    bool hadDefaultName = !heldPokemon->nicknamed();
    std::string curNick = heldPokemon->nickname();

    const pksm::Language langs[] = {
        pksm::Language::ENG, pksm::Language::GER, pksm::Language::FRE,
        pksm::Language::ITA, pksm::Language::SPA, pksm::Language::JPN, pksm::Language::KOR};
    for (pksm::Language l : langs)
    {
        std::string defOld = i18n::species(l, oldSpec);
        if (!defOld.empty() && defOld.size() == curNick.size())
        {
            bool eq = true;
            for (size_t i = 0; i < curNick.size(); ++i)
            {
                if (std::toupper(static_cast<unsigned char>(curNick[i])) !=
                    std::toupper(static_cast<unsigned char>(defOld[i])))
                {
                    eq = false;
                    break;
                }
            }
            if (eq)
            {
                hadDefaultName = true;
                matchedLang = l;
                break;
            }
        }
    }

    heldPokemon->species(targetSpec);
    if (consumesItem)
    {
        heldPokemon->heldItem(0);
    }
    if (hadDefaultName)
    {
        std::string newName = i18n::species(matchedLang, targetSpec);
        if (!newName.empty())
        {
            heldPokemon->nickname(newName);
            heldPokemon->nicknamed(false);
        }
    }
    heldPokemon->refreshChecksum();

    activeSave.sav->dex(*heldPokemon);
    dexCaughtCount = static_cast<int>(activeSave.sav->dexCaught());

    heldWasEdited = true;
    isDirty = true;

    state.toastMessage = "Evolved into " + i18n::species(pksm::Language::ENG, targetSpec) + "!";
    state.toastFrames = 130;
    return true;
}

void StorageScreen::handleActionMenuEvent(const SDL_Event &event, AppState &state)
{
    if (!heldPokemon)
    {
        isActionMenuOpen = false;
        return;
    }

    pksm::Species targetSpec = pksm::Species::None;
    bool consumesItem = false;
    bool canEvo = canTradeEvolve(*heldPokemon, targetSpec, consumesItem);

    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        switch (event.cbutton.button)
        {
        case SDL_CONTROLLER_BUTTON_B:
        case SDL_CONTROLLER_BUTTON_X:
            isActionMenuOpen = false;
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            actionMenuCursor = (actionMenuCursor == 0) ? 1 : 0;
            break;
        case SDL_CONTROLLER_BUTTON_A:
            if (actionMenuCursor == 0)
            {
                if (canEvo)
                {
                    performTradeEvolution(state);
                    isActionMenuOpen = false;
                }
                else
                {
                    state.toastMessage = "Not eligible for Trade Evolution.";
                    state.toastFrames = 100;
                }
            }
            else
            {
                isActionMenuOpen = false;
                returnHeldToOrigin(state);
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
        SDL_Rect opt0 = {410, 310, 460, 54};
        SDL_Rect opt1 = {410, 380, 460, 54};
        SDL_Rect closeBtn = {520, 452, 240, 44};

        if (tx >= opt0.x && tx <= opt0.x + opt0.w && ty >= opt0.y && ty <= opt0.y + opt0.h)
        {
            if (canEvo)
            {
                performTradeEvolution(state);
                isActionMenuOpen = false;
            }
            else
            {
                state.toastMessage = "Not eligible for Trade Evolution.";
                state.toastFrames = 100;
            }
        }
        else if (tx >= opt1.x && tx <= opt1.x + opt1.w && ty >= opt1.y && ty <= opt1.y + opt1.h)
        {
            isActionMenuOpen = false;
            returnHeldToOrigin(state);
        }
        else if (tx >= closeBtn.x && tx <= closeBtn.x + closeBtn.w && ty >= closeBtn.y && ty <= closeBtn.y + closeBtn.h)
        {
            isActionMenuOpen = false;
        }
    }
}

void StorageScreen::renderActionMenu(SDL_Renderer *renderer, const TextRenderer &text) const
{
    if (!heldPokemon)
        return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 6, 10, 18, 205);
    SDL_Rect dim = {0, 0, 1280, 720};
    SDL_RenderFillRect(renderer, &dim);

    SDL_Rect modal = {360, 195, 560, 325};
    SDL_SetRenderDrawColor(renderer, 22, 30, 48, 255);
    SDL_RenderFillRect(renderer, &modal);
    SDL_SetRenderDrawColor(renderer, 165, 105, 240, 255);
    SDL_RenderDrawRect(renderer, &modal);

    std::string heldName = i18n::species(pksm::Language::ENG, heldPokemon->species());
    text.drawCentered(renderer, "HELD POKEMON: " + heldName, 640, 225, {242, 247, 255, 255}, 26);
    text.drawCentered(renderer, "Choose an action for your buffered Pokemon", 640, 265, {165, 185, 220, 255}, 18);

    pksm::Species targetSpec = pksm::Species::None;
    bool consumesItem = false;
    bool canEvo = canTradeEvolve(*heldPokemon, targetSpec, consumesItem);

    std::string evoLabel = canEvo
                               ? ("TRADE EVOLVE -> " + i18n::species(pksm::Language::ENG, targetSpec))
                               : "TRADE EVOLVE (INELIGIBLE)";

    SDL_Rect opt0 = {410, 310, 460, 54};
    SDL_SetRenderDrawColor(renderer, actionMenuCursor == 0 ? 55 : 32, actionMenuCursor == 0 ? 80 : 44, actionMenuCursor == 0 ? 125 : 70, 255);
    SDL_RenderFillRect(renderer, &opt0);
    SDL_SetRenderDrawColor(renderer, canEvo ? 85 : 75, canEvo ? 210 : 85, canEvo ? 140 : 105, 255);
    SDL_RenderDrawRect(renderer, &opt0);
    text.drawCentered(renderer, evoLabel, 640, opt0.y + 15,
                      canEvo ? SDL_Color{135, 245, 175, 255} : SDL_Color{130, 140, 165, 255}, 20);

    SDL_Rect opt1 = {410, 380, 460, 54};
    SDL_SetRenderDrawColor(renderer, actionMenuCursor == 1 ? 55 : 32, actionMenuCursor == 1 ? 80 : 44, actionMenuCursor == 1 ? 125 : 70, 255);
    SDL_RenderFillRect(renderer, &opt1);
    SDL_SetRenderDrawColor(renderer, 95, 150, 225, 255);
    SDL_RenderDrawRect(renderer, &opt1);
    text.drawCentered(renderer, "RETURN TO ORIGINAL SLOT", 640, opt1.y + 15, {225, 238, 255, 255}, 20);

    SDL_Rect closeBtn = {520, 452, 240, 44};
    SDL_SetRenderDrawColor(renderer, 46, 58, 84, 255);
    SDL_RenderFillRect(renderer, &closeBtn);
    text.drawCentered(renderer, "[B] CLOSE", 640, closeBtn.y + 11, {210, 220, 240, 255}, 18);
}

void StorageScreen::handleApplyConfirmEvent(const SDL_Event &event, AppState &state)
{
    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        if (event.cbutton.button == SDL_CONTROLLER_BUTTON_A)
        {
            isApplyConfirmOpen = false;
            placeOrSwapSelected(state, true);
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
            placeOrSwapSelected(state, true);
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

void StorageScreen::createPokemonInSandbox(AppState &state)
{
    if (!activeSave.sav || heldPokemon)
        return;

    uint16_t maxSpec = static_cast<uint16_t>(activeSave.sav->maxSpecies());
    uint16_t clampedId = std::clamp<uint16_t>(createSpeciesId, 1, std::max<uint16_t>(1, maxSpec));
    pksm::Species spec = static_cast<pksm::Species>(clampedId);

    auto pkm = activeSave.sav->emptyPkm();
    if (!pkm)
        return;

    pkm->species(spec);
    pkm->level(std::clamp<uint8_t>(createLevel, 1, 100));
    pkm->otName(activeSave.sav->otName().empty() ? "WSUP" : activeSave.sav->otName());
    pkm->TID(activeSave.sav->TID());
    pkm->SID(activeSave.sav->SID());
    pkm->language(activeSave.sav->language());

    std::string defName = i18n::species(activeSave.sav->language(), spec);
    if (defName.empty())
        defName = i18n::species(pksm::Language::ENG, spec);
    pkm->nickname(defName);
    pkm->nicknamed(false);
    pkm->ball(pksm::Ball::Poke);
    if (createShiny)
    {
        pkm->shiny(true);
    }
    pkm->refreshChecksum();

    // Register generated species in Pokedex & place in Held Sandbox Slot
    activeSave.sav->dex(*pkm);
    dexCaughtCount = static_cast<int>(activeSave.sav->dexCaught());

    heldPokemon = std::move(pkm);
    heldFromParty = false;
    heldOriginBox = currentBox;
    heldOriginSlot = std::clamp(boxCursor, 0, maxSlotsPerBox - 1);
    heldWasEdited = true;
    isDirty = true;

    state.toastMessage = "Created " + i18n::species(pksm::Language::ENG, spec) + " in Sandbox!";
    state.toastFrames = 120;
}

void StorageScreen::handleCreateModalEvent(const SDL_Event &event, AppState &state)
{
    uint16_t maxSpec = activeSave.sav ? static_cast<uint16_t>(activeSave.sav->maxSpecies()) : 151;
    if (maxSpec < 1)
        maxSpec = 151;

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
                createPokemonInSandbox(state);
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
            createPokemonInSandbox(state);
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

const pksm::PKX *StorageScreen::getHighlightedPokemon() const
{
    if (focus == FocusArea::SaveBox)
    {
        if (boxCursor >= 0 && boxCursor < static_cast<int>(cachedBoxSlots.size()))
        {
            return cachedBoxSlots[boxCursor].get();
        }
    }
    else
    {
        if (partyCursor >= 0 && partyCursor < static_cast<int>(cachedPartySlots.size()))
        {
            return cachedPartySlots[partyCursor].get();
        }
    }
    return nullptr;
}

void StorageScreen::update(AppState &state)
{
    Screen::update(state);
    if (!activeSave.sav || loadedSavePath != state.selectedSavePath)
    {
        loadActiveSave(state);
    }
}

void StorageScreen::handleExitModalEvent(const SDL_Event &event, AppState &state)
{
    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        if (event.cbutton.button == SDL_CONTROLLER_BUTTON_A)
        {
            bool toGoodbye = exitToGoodbye;
            resetState();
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
        if (tx >= discardBtn.x && tx <= discardBtn.x + discardBtn.w &&
            ty >= discardBtn.y && ty <= discardBtn.y + discardBtn.h)
        {
            bool toGoodbye = exitToGoodbye;
            resetState();
            state.nextScreen = toGoodbye ? ScreenId::Goodbye : ScreenId::SaveSelect;
        }
        else if (tx >= cancelBtn.x && tx <= cancelBtn.x + cancelBtn.w &&
                 ty >= cancelBtn.y && ty <= cancelBtn.y + cancelBtn.h)
        {
            isExitConfirmOpen = false;
        }
    }
}
void StorageScreen::handleEvent(const SDL_Event &event, AppState &state)
{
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

    if (isCreateModalOpen)
    {
        handleCreateModalEvent(event, state);
        return;
    }

    if (event.type == SDL_CONTROLLERBUTTONDOWN)
    {
        switch (event.cbutton.button)
        {
        case SDL_CONTROLLER_BUTTON_START:
            requestExit(state, true);
            break;
        case SDL_CONTROLLER_BUTTON_B:
            if (heldPokemon)
            {
                returnHeldToOrigin(state);
            }
            else
            {
                requestExit(state, false);
            }
            break;
        case SDL_CONTROLLER_BUTTON_X:
            if (heldPokemon)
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
                state.toastMessage = "Switch to Expert/Force mode to create Pokemon!";
                state.toastFrames = 110;
            }
            break;
        case SDL_CONTROLLER_BUTTON_A:
            if (heldPokemon)
            {
                placeOrSwapSelected(state, false);
            }
            else
            {
                pickUpSelected(state);
            }
            break;

        case SDL_CONTROLLER_BUTTON_Y:
            if (isDirty)
            {
                commitSaveToDisk(state);
            }
            else
            {
                state.toastMessage = "No unsaved changes.";
                state.toastFrames = 90;
            }
            break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
            if (maxBoxes > 1)
            {
                currentBox = (currentBox - 1 + maxBoxes) % maxBoxes;
                refreshCachedSlots();
            }
            break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
            if (maxBoxes > 1)
            {
                currentBox = (currentBox + 1) % maxBoxes;
                refreshCachedSlots();
            }
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            if (focus == FocusArea::SaveBox)
            {
                int nextBox = boxCursor - BoxGridWidget::COLS;
                if (nextBox < 0)
                {
                    int col = boxCursor % BoxGridWidget::COLS;
                    int lastRow = (maxSlotsPerBox - 1 - col) / BoxGridWidget::COLS;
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
                if (nextBox >= maxSlotsPerBox)
                {
                    nextBox = boxCursor % BoxGridWidget::COLS;
                }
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
                int row = std::min(partyCursor, (maxSlotsPerBox - 1) / BoxGridWidget::COLS);
                int rowEnd = std::min((row + 1) * BoxGridWidget::COLS - 1, maxSlotsPerBox - 1);
                boxCursor = rowEnd;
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
                if (col == BoxGridWidget::COLS - 1 || boxCursor + 1 >= maxSlotsPerBox)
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
                int row = std::min(partyCursor, (maxSlotsPerBox - 1) / BoxGridWidget::COLS);
                boxCursor = row * BoxGridWidget::COLS;
            }
            break;
        default:
            break;
        }
    }
    else if (event.type == SDL_FINGERDOWN)
    {
        if (pillBack.isTapped(event))
        {
            if (heldPokemon)
            {
                returnHeldToOrigin(state);
            }
            else
            {
                requestExit(state, false);
            }
            return;
        }

        if (pillSave.isTapped(event))
        {
            if (isDirty)
                commitSaveToDisk(state);
            return;
        }
        if (pillPrevBox.isTapped(event) && maxBoxes > 1)
        {
            currentBox = (currentBox - 1 + maxBoxes) % maxBoxes;
            refreshCachedSlots();
            return;
        }
        if (pillNextBox.isTapped(event) && maxBoxes > 1)
        {
            currentBox = (currentBox + 1) % maxBoxes;
            refreshCachedSlots();
            return;
        }

        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);

        int boxHit = saveBoxWidget.hitTest(tx, ty);
        if (boxHit == -2 && maxBoxes > 1)
        {
            currentBox = (currentBox - 1 + maxBoxes) % maxBoxes;
            refreshCachedSlots();
            return;
        }
        if (boxHit == -3 && maxBoxes > 1)
        {
            currentBox = (currentBox + 1) % maxBoxes;
            refreshCachedSlots();
            return;
        }
        if (boxHit >= 0 && boxHit < maxSlotsPerBox)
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
            if (heldPokemon)
                placeOrSwapSelected(state, false);
            else
                pickUpSelected(state);
            return;
        }
        if (pillActions.isTapped(event))
        {
            if (heldPokemon)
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
        if (pillBack.isTapped(event))
        {
            if (heldPokemon)
                returnHeldToOrigin(state);
            else
                requestExit(state, false);
            return;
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

void StorageScreen::render(SDL_Renderer *renderer, const TextRenderer &text, const AppState &state)
{
    (void)state;
    SDL_SetRenderDrawColor(renderer, 13, 18, 29, 255);
    SDL_RenderClear(renderer);

    SDL_Rect topBar = {24, 20, 1232, 60};
    SDL_SetRenderDrawColor(renderer, 20, 27, 42, 255);
    SDL_RenderFillRect(renderer, &topBar);
    SDL_SetRenderDrawColor(renderer, 48, 62, 88, 255);
    SDL_RenderDrawRect(renderer, &topBar);

    text.drawText(renderer, gameTitle + "  -  OT: " + trainerLabel, 44, 36, {242, 247, 255, 255}, 24);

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

    if (heldPokemon)
    {
        std::string heldName = i18n::species(pksm::Language::ENG, heldPokemon->species());
        std::string heldStr = "HOLDING: " + heldName + " Lv." + std::to_string(heldPokemon->level());
        SDL_Rect heldBadge = {430, 32, 268, 36};
        SDL_SetRenderDrawColor(renderer, 65, 42, 115, 255);
        SDL_RenderFillRect(renderer, &heldBadge);
        SDL_SetRenderDrawColor(renderer, 175, 115, 250, 255);
        SDL_RenderDrawRect(renderer, &heldBadge);
        text.drawCentered(renderer, heldStr, heldBadge.x + heldBadge.w / 2, heldBadge.y + 7, {242, 232, 255, 255}, 18);
    }

    if (isDirty)
    {
        SDL_Rect dirtyBadge = {1090, 32, 146, 36};
        SDL_SetRenderDrawColor(renderer, 225, 155, 40, 255);
        SDL_RenderFillRect(renderer, &dirtyBadge);
        text.drawCentered(renderer, "UNSAVED", dirtyBadge.x + dirtyBadge.w / 2, dirtyBadge.y + 7, {18, 22, 32, 255}, 18);
    }
    std::string dexText = "DEX: " + std::to_string(dexCaughtCount) + "/" + std::to_string(dexTotalCount);
    SDL_Rect dexBadge = {890, 32, 185, 36};
    SDL_SetRenderDrawColor(renderer, 30, 44, 70, 255);
    SDL_RenderFillRect(renderer, &dexBadge);
    SDL_SetRenderDrawColor(renderer, 70, 145, 225, 255);
    SDL_RenderDrawRect(renderer, &dexBadge);
    text.drawCentered(renderer, dexText, dexBadge.x + dexBadge.w / 2, dexBadge.y + 7, {165, 215, 255, 255}, 18);

    saveBoxWidget.render(renderer, text, iconRenderer, cachedBoxSlots, maxSlotsPerBox, focus == FocusArea::SaveBox, boxCursor);
    partyWidget.render(renderer, text, iconRenderer, cachedPartySlots, focus == FocusArea::Party, partyCursor);
    bankBoxWidget.render(renderer, text, iconRenderer, emptyBankSlots, BoxGridWidget::SLOTS_PER_BOX, false, -1);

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
        {
            info += " (\"" + nick + "\")";
        }
        info += "   Lv." + std::to_string(hovered->level());
        info += "   OT: " + hovered->otName();
        if (hovered->shiny())
        {
            info += "   [SHINY]";
        }
        text.drawText(renderer, info, 40, 618, {170, 215, 255, 255}, 18);
    }
    else
    {
        text.drawText(renderer, "Empty Slot", 40, 618, {115, 130, 160, 255}, 18);
    }

    pillMenu.setContent("A", heldPokemon ? "PLACE" : "PICK UP", {0, 175, 230, 255});
    pillMenu.render(renderer, text);
    if (heldPokemon)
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
    {
        renderCreateModal(renderer, text);
    }
    else if (isActionMenuOpen)
    {
        renderActionMenu(renderer, text);
    }
    else if (isApplyConfirmOpen)
    {
        renderApplyConfirm(renderer, text);
    }
    else if (isExitConfirmOpen)
    {
        renderExitModal(renderer, text);
    }

    if (isExitConfirmOpen)
    {
        renderExitModal(renderer, text);
    }
}
