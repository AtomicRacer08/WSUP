#include "TextRenderer.hpp"
#include "ThaleahFontData.hpp"

bool TextRenderer::init(const std::string& fontPath) {
    (void)fontPath;
    if (TTF_Init() != 0) {
        return false;
    }

    fontSmall  = TTF_OpenFontRW(SDL_RWFromConstMem(ThaleahFat_ttf, ThaleahFat_ttf_len), 1, 16);
    fontMedium = TTF_OpenFontRW(SDL_RWFromConstMem(ThaleahFat_ttf, ThaleahFat_ttf_len), 1, 32);
    fontLarge  = TTF_OpenFontRW(SDL_RWFromConstMem(ThaleahFat_ttf, ThaleahFat_ttf_len), 1, 48);

    return fontSmall != nullptr && fontMedium != nullptr && fontLarge != nullptr;
}



void TextRenderer::destroy() {
    if (fontSmall)  { TTF_CloseFont(fontSmall);  fontSmall = nullptr; }
    if (fontMedium) { TTF_CloseFont(fontMedium); fontMedium = nullptr; }
    if (fontLarge)  { TTF_CloseFont(fontLarge);  fontLarge = nullptr; }
    TTF_Quit();
}

TTF_Font* TextRenderer::pickFont(int size) const {
    if (size <= 20) return fontSmall;
    if (size >= 40) return fontLarge;
    return fontMedium;
}

void TextRenderer::drawText(SDL_Renderer* renderer, const std::string& text, int x, int y, SDL_Color color, int size) const {
    if (text.empty()) return;
    TTF_Font* font = pickFont(size);
    if (!font) return;

    SDL_Surface* surface = TTF_RenderText_Solid(font, text.c_str(), color);
    if (!surface) return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (texture) {
        SDL_Rect dst = { x, y, surface->w, surface->h };
        SDL_RenderCopy(renderer, texture, nullptr, &dst);
        SDL_DestroyTexture(texture);
    }
    SDL_FreeSurface(surface);
}

void TextRenderer::drawCentered(SDL_Renderer* renderer, const std::string& text, int centerX, int y, SDL_Color color, int size) const {
    if (text.empty()) return;
    TTF_Font* font = pickFont(size);
    if (!font) return;

    int w = 0, h = 0;
    if (TTF_SizeText(font, text.c_str(), &w, &h) == 0) {
        drawText(renderer, text, centerX - (w / 2), y, color, size);
    }
}