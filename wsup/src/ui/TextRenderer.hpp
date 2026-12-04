#pragma once
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>

class TextRenderer {
public:
    bool init(const std::string& fontPath);
    void destroy();

    void drawText(SDL_Renderer* renderer, const std::string& text, int x, int y, SDL_Color color, int size = 32) const;
    void drawCentered(SDL_Renderer* renderer, const std::string& text, int centerX, int y, SDL_Color color, int size = 32) const;
    bool isReady() const { return fontSmall != nullptr; }

private:
    TTF_Font* fontSmall = nullptr;
    TTF_Font* fontMedium = nullptr;
    TTF_Font* fontLarge = nullptr;

    TTF_Font* pickFont(int size) const;
};