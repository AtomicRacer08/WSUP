#pragma once
#include <SDL2/SDL.h>
#include <memory>
#include <vector>
#include "../TextRenderer.hpp"
#include "PokemonIconRenderer.hpp"
#include "pkx/PKX.hpp"

class PartyColumnWidget {
public:
    static constexpr int PARTY_SLOTS = 6;

    void setBounds(const SDL_Rect& rect) { bounds = rect; }
    const SDL_Rect& getBounds() const { return bounds; }

    void render(SDL_Renderer* renderer, const TextRenderer& text, PokemonIconRenderer& icons,
                const std::vector<std::unique_ptr<pksm::PKX>>& partySlots,
                bool hasFocus, int cursorSlot) const;

    // Returns clicked party slot (0..5) or -1
    int hitTest(int tx, int ty) const;

private:
    SDL_Rect bounds{ 564, 96, 152, 510 };
    SDL_Rect getSlotRect(int slotIdx) const;
};
