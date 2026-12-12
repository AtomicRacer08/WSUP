#pragma once
#include <SDL2/SDL.h>
#include <string>
#include "../Screen.hpp"
#include "../widgets/PillButton.hpp"
#include "../components/PokemonIconRenderer.hpp"
#include "../components/BoxGridWidget.hpp"
#include "../components/PartyColumnWidget.hpp"
#include "../../StorageSession.hpp"
#include "../components/OnScreenKeyboard.hpp"


class StorageScreen : public Screen {
public:
    StorageScreen();
    ~StorageScreen() override;

    void handleEvent(const SDL_Event& event, AppState& state) override;
    void update(AppState& state) override;
    void render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) override;

private:
    enum class FocusArea {
        SaveBox,
        Party
    };

    StorageSession session;
    std::string loadedSavePath;

    FocusArea focus = FocusArea::SaveBox;
    int boxCursor = 0;   // 0..29
    int partyCursor = 0; // 0..5

    // Modal state
    bool isExitConfirmOpen = false;
    bool exitToGoodbye = false;
    bool isActionMenuOpen = false;
    int actionMenuCursor = 0;
    bool isApplyConfirmOpen = false;
    bool isReleaseConfirmOpen = false;

    // Create Pokemon in Sandbox modal state (Expert / Force modes)
    bool isCreateModalOpen = false;
    int createModalCursor = 0;     // 0: Species, 1: Level, 2: Shiny, 3: Create
    uint16_t createSpeciesId = 64; // Default: #064 Kadabra
    uint8_t createLevel = 25;
    bool createShiny = false;

    PokemonIconRenderer iconRenderer;
    BoxGridWidget saveBoxWidget;
    PartyColumnWidget partyWidget;
    BoxGridWidget bankBoxWidget;
    OnScreenKeyboard oskModal;


    PillButton pillMenu{ "A", "PICK UP", { 0, 175, 230, 255 } };
    PillButton pillActions{ "X", "ACTIONS", { 165, 105, 240, 255 } };
    PillButton pillSave{ "Y", "SAVE", { 55, 195, 115, 255 } };
    PillButton pillBack{ "B", "BACK", { 225, 75, 85, 255 } };
    PillButton pillPrevBox{ "L", "PREV BOX", { 120, 135, 165, 255 } };
    PillButton pillNextBox{ "R", "NEXT BOX", { 120, 135, 165, 255 } };

    SlotRef getSelectedSlotRef() const;
    const pksm::PKX* getHighlightedPokemon() const;
    void syncBoxTitle();
    void showToast(AppState& state, const std::string& msg, int frames = 120);
    void requestExit(AppState& state, bool toGoodbye);

    void handleActionMenuEvent(const SDL_Event& event, AppState& state);
    void renderActionMenu(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) const;
    void handleApplyConfirmEvent(const SDL_Event& event, AppState& state);
    void renderApplyConfirm(SDL_Renderer* renderer, const TextRenderer& text) const;
    void handleReleaseConfirmEvent(const SDL_Event& event, AppState& state);
    void renderReleaseConfirm(SDL_Renderer* renderer, const TextRenderer& text) const;
    void handleExitModalEvent(const SDL_Event& event, AppState& state);
    void renderExitModal(SDL_Renderer* renderer, const TextRenderer& text) const;
    void handleCreateModalEvent(const SDL_Event& event, AppState& state);
    void renderCreateModal(SDL_Renderer* renderer, const TextRenderer& text) const;
};
