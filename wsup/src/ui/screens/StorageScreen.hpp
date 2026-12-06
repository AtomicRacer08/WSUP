#pragma once
#include <SDL2/SDL.h>
#include <memory>
#include <string>
#include <vector>
#include "../Screen.hpp"
#include "../widgets/PillButton.hpp"
#include "../components/PokemonIconRenderer.hpp"
#include "../components/BoxGridWidget.hpp"
#include "../components/PartyColumnWidget.hpp"
#include "../../SaveManager.hpp"

class StorageScreen : public Screen
{
public:
    StorageScreen();
    ~StorageScreen() override;

    void handleEvent(const SDL_Event &event, AppState &state) override;
    void update(AppState &state) override;
    void render(SDL_Renderer *renderer, const TextRenderer &text, const AppState &state) override;

private:
    enum class FocusArea
    {
        SaveBox,
        Party
    };

    LoadedSave activeSave; // Holds unwrapped pksm::Sav in RAM
    std::string loadedSavePath;
    std::string gameTitle = "POKEMON SAVE";
    std::string trainerLabel = "TRAINER";

    int currentBox = 0;
    int maxBoxes = 1;
    int maxSlotsPerBox = 30;
    int dexCaughtCount = 0;
    int dexTotalCount = 151;
    FocusArea focus = FocusArea::SaveBox;
    int boxCursor = 0;   // 0..29
    int partyCursor = 0; // 0..5

    bool isDirty = false; // True once RAM save is modified
    bool isExitConfirmOpen = false;
    bool exitToGoodbye = false;

        // Held / Sandbox Slot state
    std::unique_ptr<pksm::PKX> heldPokemon;
    bool heldFromParty = false;
    int heldOriginBox = 0;
    int heldOriginSlot = 0;
    bool heldWasEdited = false;
    bool heldWasSwapped = false;
    bool wasDirtyBeforePickup = false;


    // Context / Action Modal & Swap-Confirm Modal state
    bool isActionMenuOpen = false;
    int actionMenuCursor = 0;
    bool isApplyConfirmOpen = false;
    // Create Pokemon in Sandbox modal state (Expert / Force modes only)
    bool isCreateModalOpen = false;
    int createModalCursor = 0;     // 0: Species, 1: Level, 2: Shiny, 3: Create
    uint16_t createSpeciesId = 64; // Default: #064 Kadabra (ready for Trade Evolve!)
    uint8_t createLevel = 25;
    bool createShiny = false;


    std::vector<std::unique_ptr<pksm::PKX>> cachedBoxSlots;
    std::vector<std::unique_ptr<pksm::PKX>> cachedPartySlots;
    std::vector<std::unique_ptr<pksm::PKX>> emptyBankSlots;

    PokemonIconRenderer iconRenderer;
    BoxGridWidget saveBoxWidget;
    PartyColumnWidget partyWidget;
    BoxGridWidget bankBoxWidget;

    PillButton pillMenu{ "A", "PICK UP", { 0, 175, 230, 255 } };
    PillButton pillActions{ "X", "ACTIONS", { 165, 105, 240, 255 } };
    PillButton pillSave{ "Y", "SAVE", { 55, 195, 115, 255 } };
    PillButton pillBack{ "B", "BACK", { 225, 75, 85, 255 } };
    PillButton pillPrevBox{ "L", "PREV BOX", { 120, 135, 165, 255 } };
    PillButton pillNextBox{ "R", "NEXT BOX", { 120, 135, 165, 255 } };

    void pickUpSelected(AppState& state);
    void placeOrSwapSelected(AppState& state, bool confirmedBufferedApply);
    void returnHeldToOrigin(AppState& state);

    bool canTradeEvolve(const pksm::PKX& pkm, pksm::Species& outTargetSpecies, bool& outConsumesItem) const;
    bool performTradeEvolution(AppState& state);

    void handleActionMenuEvent(const SDL_Event& event, AppState& state);
    void renderActionMenu(SDL_Renderer* renderer, const TextRenderer& text) const;
    void handleApplyConfirmEvent(const SDL_Event& event, AppState& state);
    void renderApplyConfirm(SDL_Renderer* renderer, const TextRenderer& text) const;

    void loadActiveSave(AppState &state);
    void refreshCachedSlots();
    bool commitSaveToDisk(AppState &state);
    void requestExit(AppState &state, bool toGoodbye);
    void resetState();

    const pksm::PKX *getHighlightedPokemon() const;
    void handleExitModalEvent(const SDL_Event &event, AppState &state);
    void renderExitModal(SDL_Renderer *renderer, const TextRenderer &text) const;

    void createPokemonInSandbox(AppState& state);
    void handleCreateModalEvent(const SDL_Event& event, AppState& state);
    void renderCreateModal(SDL_Renderer* renderer, const TextRenderer& text) const;

};
