#pragma once
#include <string>
#include <unordered_map>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

class TextRenderer {
public:
    bool init(const std::string& fontPath);
    void destroy();

    void drawText(SDL_Renderer* renderer, const std::string& text, int x, int y, SDL_Color color, int size = 24) const;
    void drawCentered(SDL_Renderer* renderer, const std::string& text, int centerX, int y, SDL_Color color, int size = 24) const;

private:
    struct CachedText {
        SDL_Texture* texture = nullptr;
        int w = 0;
        int h = 0;
    };

    TTF_Font* fontSmall  = nullptr;
    TTF_Font* fontMedium = nullptr;
    TTF_Font* fontLarge  = nullptr;
    mutable std::unordered_map<std::string, CachedText> cache;

    TTF_Font* pickFont(int size) const;
};
