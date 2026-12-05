#pragma once
#include "../TextRenderer.hpp"
#include <string>
#include <SDL2/SDL.h>

class PillButton {
public:
    PillButton() = default;
    PillButton(const std::string& badgeText, const std::string& labelText,
               SDL_Color badgeBg = { 0, 175, 230, 255 });

    void setBounds(const SDL_Rect& rect) { bounds = rect; }
    const SDL_Rect& getBounds() const { return bounds; }

    void setContent(const std::string& badgeText, const std::string& labelText,
                    SDL_Color badgeBg = { 0, 175, 230, 255 });

    void render(SDL_Renderer* renderer, const TextRenderer& text) const;
    bool isTapped(const SDL_Event& event) const;

private:
    SDL_Rect bounds{ 0, 0, 0, 0 };
    std::string badge;
    std::string label;
    SDL_Color badgeColor{ 0, 175, 230, 255 };
};
