#pragma once
#include <SDL2/SDL.h>
#include <memory>
#include <string>
#include <vector>
#include "../TextRenderer.hpp"
#include "PokemonIconRenderer.hpp"
#include "pkx/PKX.hpp"

class BoxGridWidget
{
public:
    static constexpr int COLS = 6;
    static constexpr int ROWS = 5;
    static constexpr int SLOTS_PER_BOX = COLS * ROWS; // 30

    void setBounds(const SDL_Rect &rect) { bounds = rect; }
    const SDL_Rect &getBounds() const { return bounds; }

    void setTitle(const std::string &titleText) { title = titleText; }
    void setLockedPlaceholder(bool locked, const std::string &msg = "")
    {
        isLocked = locked;
        lockedMessage = msg;
    }

    // Renders the 6x5 box grid. slots holds up to 30 entries (nullptr = empty slot).
    void render(SDL_Renderer *renderer, const TextRenderer &text, PokemonIconRenderer &icons,
                const std::vector<std::unique_ptr<pksm::PKX>> &slots,
                int activeSlotCount, bool hasFocus, int cursorSlot) const;

    // Returns clicked slot index (0..29), -2 for prev box arrow, -3 for next box arrow, or -1 if outside
    int hitTest(int tx, int ty) const;

private:
    SDL_Rect bounds{24, 96, 520, 510};
    std::string title = "BOX 1";
    bool isLocked = false;
    std::string lockedMessage;

    SDL_Rect getHeaderRect() const;
    SDL_Rect getPrevArrowRect() const;
    SDL_Rect getNextArrowRect() const;
    SDL_Rect getCellRect(int slotIdx) const;
};
