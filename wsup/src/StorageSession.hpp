#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "SaveManager.hpp"
#include "AppState.hpp"

enum class SlotZone
{
    SaveBox,
    Party,
    BankBox // Reserved for v0.3 Local WSUP Bank
};

struct SlotRef
{
    SlotZone zone = SlotZone::SaveBox;
    int box = 0;
    int slot = 0;
};

struct ActionResult
{
    bool ok = false;
    std::string message; // Toast feedback for UI (empty if silent)
};

class StorageSession
{
    bool heldIsSandbox = false;

public:
    bool isHoldingSandbox() const { return heldPokemon != nullptr && heldIsSandbox; }
    StorageSession() = default;

    // Lifecycle & Persistence
    ActionResult load(const std::string &savePath, AppState &state);
    ActionResult saveToDisk(AppState &state);
    void reset();
    void refreshCache();

    // Core Slot Actions (SaveBox, Party, and v0.3 BankBox)
    ActionResult pickUp(const SlotRef &from);
    ActionResult placeOrSwap(const SlotRef &to, bool confirmedBufferedApply);
    ActionResult returnHeldToOrigin();

    // Held / Sandbox Actions
    bool canTradeEvolve(const pksm::PKX &pkm, pksm::Species &outTargetSpecies, bool &outConsumesItem) const;
    ActionResult tradeEvolveHeld();
    ActionResult createInSandbox(uint16_t speciesId, uint8_t level, bool shiny, SafetyMode safetyMode);
    ActionResult cloneHeldToOrigin();
    ActionResult releaseHeld();
    ActionResult renameHeld(const std::string &newNickname);

    // Hands-on coding task methods (implement in StorageSession.cpp!)
    ActionResult healHeld();
    ActionResult toggleHeldShiny(SafetyMode safetyMode);

    // Read-Only Queries for UI
    bool isLoaded() const { return activeSave.sav != nullptr; }
    bool isDirty() const { return dirty; }
    bool isHolding() const { return heldPokemon != nullptr; }
    bool isHeldEdited() const { return heldWasEdited; }
    bool isHeldSwapped() const { return heldWasSwapped; }
    bool canCloneHeld() const;

    const pksm::PKX *getHeldPokemon() const { return heldPokemon.get(); }
    pksm::PKX *getHeldPokemonMutable() { return heldPokemon.get(); }
    void markHeldEdited()
    {
        heldWasEdited = true;
        dirty = true;
        refreshDexCount();
    }

    const pksm::PKX *getSlotPokemon(const SlotRef &ref) const;
    const std::vector<std::unique_ptr<pksm::PKX>> &getBoxSlots() const { return cachedBoxSlots; }
    const std::vector<std::unique_ptr<pksm::PKX>> &getPartySlots() const { return cachedPartySlots; }
    const std::vector<std::unique_ptr<pksm::PKX>> &getBankSlots() const { return emptyBankSlots; }

    int getCurrentBox() const { return currentBox; }
    void setCurrentBox(int box);
    int getMaxBoxes() const { return maxBoxes; }
    int getMaxSlotsPerBox() const { return maxSlotsPerBox; }
    int getDexCaught() const { return dexCaughtCount; }
    int getDexTotal() const { return dexTotalCount; }
    const std::string &getGameTitle() const { return gameTitle; }
    const std::string &getTrainerLabel() const { return trainerLabel; }
    const LoadedSave &getLoadedSave() const { return activeSave; }

private:
    LoadedSave activeSave;
    std::string loadedSavePath;
    std::string gameTitle = "POKEMON SAVE";
    std::string trainerLabel = "TRAINER";

    int currentBox = 0;
    int maxBoxes = 1;
    int maxSlotsPerBox = 30;
    int dexCaughtCount = 0;
    int dexTotalCount = 151;
    bool dirty = false;

    // Held / Sandbox RAM slot
    std::unique_ptr<pksm::PKX> heldPokemon;
    SlotRef heldOrigin{};
    bool heldWasEdited = false;
    bool heldWasSwapped = false;
    bool wasDirtyBeforePickup = false;

    std::vector<std::unique_ptr<pksm::PKX>> cachedBoxSlots;
    std::vector<std::unique_ptr<pksm::PKX>> cachedPartySlots;
    std::vector<std::unique_ptr<pksm::PKX>> emptyBankSlots;

    void refreshDexCount();
    void fillDefaultLevelUpMoves(pksm::PKX &pkm) const;
};
