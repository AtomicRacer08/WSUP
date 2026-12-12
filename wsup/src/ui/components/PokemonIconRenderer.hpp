#pragma once
#include <SDL2/SDL.h>
#include <unordered_map>
#include <cstdint>
#include "pkx/PKX.hpp"

class PokemonIconRenderer {
public:
    PokemonIconRenderer() = default;
    ~PokemonIconRenderer();

    void init(SDL_Renderer* renderer);
    void destroy();

    // Renders either an external sprite (sd:/wiiu/apps/wsup/sprites/<dex>.png)
    // or the 2-layer type-tinted Pokeball fallback into dstRect (56x56 recommended),
    // plus a top-right gold sparkle badge automatically if pkm.shiny() is true.
    void renderPokemon(SDL_Renderer* renderer, const pksm::PKX& pkm, const SDL_Rect& dstRect);

    // Renders a subtle empty slot center dot
    void renderEmptySlot(SDL_Renderer* renderer, const SDL_Rect& dstRect) const;

    void clearMissingCache() { missingExternalSprites.clear(); }
private:
    SDL_Texture* ballBaseTex = nullptr;
    SDL_Texture* ballTopTex = nullptr;
    bool initialized = false;

    std::unordered_map<uint16_t, SDL_Texture*> externalSpriteCache;
    std::unordered_map<uint16_t, bool> missingExternalSprites;

    SDL_Texture* getExternalSprite(SDL_Renderer* renderer, uint16_t speciesId);
    static SDL_Color getTypeColor(pksm::Type type);
    static void renderShinyBadge(SDL_Renderer* renderer, const SDL_Rect& dstRect);
};
