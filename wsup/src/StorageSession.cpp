#include "StorageSession.hpp"
#include <algorithm>
#include <cctype>
#include "utils/i18n.hpp"
#include "personal/personal.hpp"

ActionResult StorageSession::load(const std::string &savePath, AppState &state)
{
    reset();
    if (savePath.empty())
    {
        return {false, ""};
    }

    if (!SaveManager::loadSave(savePath, activeSave) || !activeSave.sav)
    {
        return {false, "Failed to load save into RAM!"};
    }

    heldIsSandbox = false;
    loadedSavePath = savePath;
    gameTitle = SaveManager::refineGameName(savePath, activeSave.sav->version());
    trainerLabel = activeSave.sav->otName().empty() ? "TRAINER" : activeSave.sav->otName();
    maxBoxes = std::max(1, static_cast<int>(activeSave.sav->maxBoxes()));
    int perBox = static_cast<int>(activeSave.sav->maxSlot()) / maxBoxes;
    maxSlotsPerBox = std::clamp(perBox, 1, 30);
    dexCaughtCount = static_cast<int>(activeSave.sav->dexCaught());
    dexTotalCount = static_cast<int>(activeSave.sav->maxSpecies());
    currentBox = 0;
    (void)state;
    refreshCache();
    return {true, ""};
}

void StorageSession::reset()
{
    activeSave = LoadedSave{};
    loadedSavePath.clear();
    gameTitle = "POKEMON SAVE";
    trainerLabel = "TRAINER";
    currentBox = 0;
    maxBoxes = 1;
    maxSlotsPerBox = 30;
    dexCaughtCount = 0;
    dexTotalCount = 151;
    dirty = false;
    heldPokemon.reset();
    heldOrigin = SlotRef{};
    heldWasEdited = false;
    heldWasSwapped = false;
    wasDirtyBeforePickup = false;
    cachedBoxSlots.clear();
    cachedPartySlots.clear();
    emptyBankSlots.clear();
}

void StorageSession::setCurrentBox(int box)
{
    if (maxBoxes <= 0)
        return;
    currentBox = ((box % maxBoxes) + maxBoxes) % maxBoxes;
    refreshCache();
}

void StorageSession::refreshDexCount()
{
    if (activeSave.sav)
    {
        dexCaughtCount = static_cast<int>(activeSave.sav->dexCaught());
    }
}

void StorageSession::refreshCache()
{
    cachedBoxSlots.clear();
    cachedPartySlots.clear();
    if (!activeSave.sav)
        return;

    int slotsInBox = std::min(30, maxSlotsPerBox);
    cachedBoxSlots.resize(30);
    for (int i = 0; i < slotsInBox; ++i)
    {
        cachedBoxSlots[i] = activeSave.sav->pkm(currentBox, i);
    }

    cachedPartySlots.resize(6);
    int partyCount = static_cast<int>(activeSave.sav->partyCount());
    for (int i = 0; i < 6; ++i)
    {
        if (i < partyCount)
        {
            cachedPartySlots[i] = activeSave.sav->pkm(i);
        }
    }
}

const pksm::PKX *StorageSession::getSlotPokemon(const SlotRef &ref) const
{
    if (ref.zone == SlotZone::Party)
    {
        if (ref.slot >= 0 && ref.slot < static_cast<int>(cachedPartySlots.size()))
        {
            return cachedPartySlots[ref.slot].get();
        }
    }
    else if (ref.zone == SlotZone::SaveBox)
    {
        if (ref.slot >= 0 && ref.slot < static_cast<int>(cachedBoxSlots.size()))
        {
            return cachedBoxSlots[ref.slot].get();
        }
    }
    return nullptr;
}

ActionResult StorageSession::saveToDisk(AppState &state)
{
    if (!activeSave.sav || loadedSavePath.empty())
    {
        return {false, "No active save loaded."};
    }
    if (heldPokemon)
    {
        return {false, "Place or return your held Pokemon before saving!"};
    }

    if (state.settings.autoBackupOnSave)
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
        if (!SaveManager::createBackup(autoSlot, backupFile, true, state.settings.maxAutoBackups) && state.safetyMode == SafetyMode::Normal)
        {
            return {false, "Auto-backup failed! Save aborted (check SD)."};
        }
    }

    activeSave.sav->finishEditing();
    auto rawData = activeSave.sav->rawData();
    std::vector<uint8_t> outBytes(rawData.get(), rawData.get() + activeSave.sav->getLength());

    if (SaveManager::writeSaveBuffer(loadedSavePath, outBytes))
    {
        dirty = false;
        refreshCache();
        return {true, state.settings.autoBackupOnSave
                          ? ("Auto-backed up & saved " + gameTitle + "!")
                          : ("Saved changes to " + gameTitle + "!")};
    }
    return {false, "Failed to write save file!"};
}
ActionResult StorageSession::pickUp(const SlotRef &from)
{
    if (!activeSave.sav || heldPokemon)
        return {false, ""};
    if (from.zone == SlotZone::BankBox)
    {
        return {false, "WSUP Bank unlocks in v0.3!"};
    }

    if (from.zone == SlotZone::Party)
    {
        if (from.slot < 0 || from.slot >= static_cast<int>(cachedPartySlots.size()) ||
            !cachedPartySlots[from.slot] || cachedPartySlots[from.slot]->species() == pksm::Species::None)
        {
            return {false, ""};
        }
        int nonEmptyParty = 0;
        for (const auto &p : cachedPartySlots)
        {
            if (p && p->species() != pksm::Species::None)
                nonEmptyParty++;
        }
        if (nonEmptyParty <= 1)
        {
            return {false, "Cannot remove your last Party Pokemon!"};
        }

        heldPokemon = cachedPartySlots[from.slot]->clone();
        heldOrigin = SlotRef{SlotZone::Party, currentBox, from.slot};
        heldWasEdited = false;

        auto emptyPkm = activeSave.sav->emptyPkm();
        activeSave.sav->pkm(*emptyPkm, from.slot);
        activeSave.sav->fixParty();
        wasDirtyBeforePickup = dirty;
        heldWasSwapped = false;
        dirty = true;
        heldIsSandbox = false;
        refreshCache();
        return {true, ""};
    }

    if (from.slot < 0 || from.slot >= maxSlotsPerBox ||
        from.slot >= static_cast<int>(cachedBoxSlots.size()) ||
        !cachedBoxSlots[from.slot] || cachedBoxSlots[from.slot]->species() == pksm::Species::None)
    {
        return {false, ""};
    }

    heldPokemon = cachedBoxSlots[from.slot]->clone();
    heldOrigin = SlotRef{SlotZone::SaveBox, currentBox, from.slot};
    heldWasEdited = false;

    auto emptyPkm = activeSave.sav->emptyPkm();
    activeSave.sav->pkm(*emptyPkm, currentBox, from.slot, false);
    wasDirtyBeforePickup = dirty;
    heldWasSwapped = false;
    dirty = true;
    refreshCache();
    return {true, ""};
}

ActionResult StorageSession::placeOrSwap(const SlotRef &to, bool confirmedBufferedApply)
{
    if (!activeSave.sav || !heldPokemon)
        return {false, ""};
    if (to.zone == SlotZone::BankBox)
    {
        return {false, "WSUP Bank unlocks in v0.3!"};
    }
    if (heldWasEdited && !confirmedBufferedApply)
    {
        return {false, "CONFIRM_APPLY"};
    }

    if (to.zone == SlotZone::Party)
    {
        if (to.slot < 0 || to.slot >= 6)
            return {false, ""};

        std::unique_ptr<pksm::PKX> displaced;
        if (to.slot < static_cast<int>(cachedPartySlots.size()) &&
            cachedPartySlots[to.slot] && cachedPartySlots[to.slot]->species() != pksm::Species::None)
        {
            displaced = cachedPartySlots[to.slot]->clone();
        }

        int targetSlot = std::min(to.slot, static_cast<int>(activeSave.sav->partyCount()));
        activeSave.sav->pkm(*heldPokemon, targetSlot);
        activeSave.sav->fixParty();

        if (heldIsSandbox)
        {
            activeSave.sav->dex(*heldPokemon);
            refreshDexCount();
            heldIsSandbox = false;
        }

        heldPokemon = std::move(displaced);
        if (heldPokemon)
            heldWasSwapped = true;
        heldWasEdited = false;
        dirty = true;

        refreshCache();
        return {true, ""};
    }

    // SaveBox path
    if (to.slot < 0 || to.slot >= maxSlotsPerBox)
    {
        return {false, "Slot unavailable in this game (max " + std::to_string(maxSlotsPerBox) + "/box)!"};
    }

    std::unique_ptr<pksm::PKX> displaced;
    if (to.slot < static_cast<int>(cachedBoxSlots.size()) &&
        cachedBoxSlots[to.slot] && cachedBoxSlots[to.slot]->species() != pksm::Species::None)
    {
        displaced = cachedBoxSlots[to.slot]->clone();
    }

    activeSave.sav->pkm(*heldPokemon, currentBox, to.slot, false);
    activeSave.sav->finishEditing();

    if (heldIsSandbox)
    {
        activeSave.sav->dex(*heldPokemon);
        refreshDexCount();
        heldIsSandbox = false;
    }

    heldPokemon = std::move(displaced);
    if (heldPokemon)
        heldWasSwapped = true;
    heldWasEdited = false;
    dirty = true;
    refreshCache();
    return {true, ""};
}

ActionResult StorageSession::returnHeldToOrigin()
{
    if (heldIsSandbox)
    {
        return {false, "Place created Pokemon into a slot first!"};
    }

    if (!activeSave.sav || !heldPokemon)
        return {false, ""};

    if (heldOrigin.zone == SlotZone::Party)
    {
        int count = static_cast<int>(activeSave.sav->partyCount());
        int insertAt = std::clamp(heldOrigin.slot, 0, std::min(count, 5));
        // Shift existing party members at insertAt..count-1 down by 1 slot
        for (int i = std::min(count, 5); i > insertAt; --i)
        {
            auto shifted = activeSave.sav->pkm(i - 1);
            if (shifted)
            {
                activeSave.sav->pkm(*shifted, i);
            }
        }
        activeSave.sav->pkm(*heldPokemon, insertAt);
        activeSave.sav->fixParty();
    }
    else
    {
        activeSave.sav->pkm(*heldPokemon, heldOrigin.box, heldOrigin.slot, false);
        activeSave.sav->finishEditing();
    }

    if (!heldWasEdited && !heldWasSwapped)
    {
        dirty = wasDirtyBeforePickup;
    }

    heldPokemon.reset();
    heldWasEdited = false;
    heldWasSwapped = false;
    refreshCache();
    return {true, "Returned Pokemon to original slot."};
}

bool StorageSession::canCloneHeld() const
{
    if (heldIsSandbox)
    {
        return false;
    }

    if (!activeSave.sav || !heldPokemon || heldWasSwapped)
        return false;
    if (heldOrigin.zone == SlotZone::Party)
    {
        return activeSave.sav->partyCount() < 6;
    }
    if (heldOrigin.zone == SlotZone::SaveBox)
    {
        auto existing = activeSave.sav->pkm(heldOrigin.box, heldOrigin.slot);
        return !existing || existing->species() == pksm::Species::None;
    }
    return false;
}

ActionResult StorageSession::cloneHeldToOrigin()
{
    if (!canCloneHeld())
    {
        return {false, "Original slot is occupied or full!"};
    }
    auto copy = heldPokemon->clone();
    if (heldOrigin.zone == SlotZone::Party)
    {
        int slot = std::min(heldOrigin.slot, static_cast<int>(activeSave.sav->partyCount()));
        activeSave.sav->pkm(*copy, slot);
        activeSave.sav->fixParty();
    }
    else
    {
        activeSave.sav->pkm(*copy, heldOrigin.box, heldOrigin.slot, false);
        activeSave.sav->finishEditing();
    }
    heldWasEdited = true;
    dirty = true;
    refreshCache();
    return {true, "Cloned Pokemon into original slot!"};
}

ActionResult StorageSession::releaseHeld()
{
    if (!heldPokemon)
        return {false, ""};
    std::string name = i18n::species(pksm::Language::ENG, heldPokemon->species());
    heldPokemon.reset();
    heldWasEdited = false;
    heldWasSwapped = false;
    if (!heldIsSandbox){
        dirty = true;
    }
    heldIsSandbox = false;
    return {true, "Released " + name + " from Sandbox."};
}

ActionResult StorageSession::renameHeld(const std::string &newNickname)
{
    if (!activeSave.sav || !heldPokemon)
        return {false, ""};
    if (newNickname.empty())
    {
        std::string defName = i18n::species(heldPokemon->language(), heldPokemon->species());
        if (defName.empty())
            defName = i18n::species(pksm::Language::ENG, heldPokemon->species());
        heldPokemon->nickname(defName);
        heldPokemon->nicknamed(false);
    }
    else
    {
        heldPokemon->nickname(newNickname);
        heldPokemon->nicknamed(true);
    }
    heldPokemon->refreshChecksum();
    heldWasEdited = true;
    dirty = true;
    return {true, "Updated nickname to " + heldPokemon->nickname() + "!"};
}
bool StorageSession::canTradeEvolve(const pksm::PKX &pkm, pksm::Species &outTargetSpecies, bool &outConsumesItem) const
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

    if (spec == pksm::Species::Kadabra)
        return accept(pksm::Species::Alakazam, false);
    if (spec == pksm::Species::Machoke)
        return accept(pksm::Species::Machamp, false);
    if (spec == pksm::Species::Graveler)
        return accept(pksm::Species::Golem, false);
    if (spec == pksm::Species::Haunter)
        return accept(pksm::Species::Gengar, false);
    if (spec == pksm::Species::Boldore)
        return accept(pksm::Species::Gigalith, false);
    if (spec == pksm::Species::Gurdurr)
        return accept(pksm::Species::Conkeldurr, false);
    if (spec == pksm::Species::Phantump)
        return accept(pksm::Species::Trevenant, false);
    if (spec == pksm::Species::Pumpkaboo)
        return accept(pksm::Species::Gourgeist, false);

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

ActionResult StorageSession::tradeEvolveHeld()
{
    if (!activeSave.sav || !heldPokemon)
        return {false, ""};

    pksm::Species oldSpec = heldPokemon->species();
    pksm::Species targetSpec = pksm::Species::None;
    bool consumesItem = false;
    if (!canTradeEvolve(*heldPokemon, targetSpec, consumesItem))
    {
        return {false, "This Pokemon cannot trade evolve."};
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
        heldPokemon->heldItem(0);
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
    refreshDexCount();

    heldWasEdited = true;
    dirty = true;
    return {true, "Evolved into " + i18n::species(pksm::Language::ENG, targetSpec) + "!"};
}

void StorageSession::fillDefaultLevelUpMoves(pksm::PKX &pkm) const
{
    if (!activeSave.sav)
        return;
    const auto &legal = activeSave.sav->availableMoves();
    const pksm::Move candidates[] = {
        pksm::Move::Tackle,
        pksm::Move::BodySlam,
        pksm::Move::Earthquake,
        pksm::Move::Psychic,
        pksm::Move::Surf,
        pksm::Move::Flamethrower,
        pksm::Move::Thunderbolt,
        pksm::Move::IceBeam};

    int slot = 0;
    for (pksm::Move m : candidates)
    {
        if (slot >= 4)
            break;
        if (legal.find(m) != legal.end())
        {
            pkm.move(slot, m);
            pkm.PP(slot, pkm.maxPP(slot));
            slot++;
        }
    }
    if (slot == 0 && !legal.empty())
    {
        for (pksm::Move m : legal)
        {
            if (m != pksm::Move::None)
            {
                pkm.move(0, m);
                pkm.PP(0, pkm.maxPP(0));
                break;
            }
        }
    }
    pkm.fixMoves();
}

ActionResult StorageSession::createInSandbox(uint16_t speciesId, uint8_t level, bool shiny, SafetyMode safetyMode)
{
    if (!activeSave.sav || heldPokemon)
        return {false, ""};
    if (safetyMode == SafetyMode::Normal)
    {
        return {false, "Switch to Expert/Force mode to create Pokemon!"};
    }

    uint16_t maxSpec = static_cast<uint16_t>(activeSave.sav->maxSpecies());
    uint16_t clampedId = std::clamp<uint16_t>(speciesId, 1, std::max<uint16_t>(1, maxSpec));
    pksm::Species spec = static_cast<pksm::Species>(clampedId);

    auto pkm = activeSave.sav->emptyPkm();
    if (!pkm)
        return {false, "Could not allocate PKX."};

    pkm->species(spec);
    pkm->level(std::clamp<uint8_t>(level, 1, 100));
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
    if (shiny)
        pkm->shiny(true);

    fillDefaultLevelUpMoves(*pkm);
    pkm->healPP();

    pkm->refreshChecksum();

    heldIsSandbox = true;
    heldPokemon = std::move(pkm);
    heldOrigin = SlotRef{SlotZone::SaveBox, currentBox, 0};
    heldWasEdited = true;
    heldWasSwapped = false;

    return {true, "Created " + i18n::species(pksm::Language::ENG, spec) + " with moves in Sandbox!"};
}

ActionResult StorageSession::healHeld()
{
    if (!heldPokemon)
        return {false, "No Pokemon held."};
    heldPokemon->healPP();
    heldWasEdited = true;
    dirty = true;
    return {true, "Restored HP and PP!"};
}

ActionResult StorageSession::toggleHeldShiny(SafetyMode safetyMode)
{
    if (!heldPokemon)
        return {false, "No Pokemon held."};

    if (safetyMode == SafetyMode::Normal)
    {
        return {false, "Switch to Expert/Force mode to toggle Shiny!"};
    }
    heldPokemon->shiny(!heldPokemon->shiny());
    heldPokemon->refreshChecksum();
    heldWasEdited = true;
    dirty = true;
    return {true, heldPokemon->shiny() ? "Pokemon is now Shiny!" : "Removed Shiny status."};
}
