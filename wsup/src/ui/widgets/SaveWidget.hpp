#pragma once
#include <SDL2/SDL.h>
#include "../../SaveManager.hpp"
#include "../TextRenderer.hpp"

enum class CardAction {
    None,
    Select,
    Open
};

class SaveWidget {
public:
    bool isHighlighted = false;

    void setData(const SaveSlotInfo& newInfo) { info_ = newInfo; }
    SaveSlotInfo& getInfoMutable() { return info_; }
    const SaveSlotInfo& getInfo() const { return info_; }

    void setBounds(const SDL_Rect& rect) { bounds_ = rect; }
    const SDL_Rect& getBounds() const { return bounds_; }

    CardAction handleEvent(const SDL_Event& event) const;
    void render(SDL_Renderer* renderer, const TextRenderer& text) const;

private:
    SaveSlotInfo info_{};
    SDL_Rect bounds_{0, 0, 240, 150};

    SDL_Color getGameAccentColor() const;
};
