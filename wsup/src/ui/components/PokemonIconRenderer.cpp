#include "PokemonIconRenderer.hpp"
#include "../BallSprites.hpp"
#include <SDL2/SDL_image.h>
#include <string>

PokemonIconRenderer::~PokemonIconRenderer() {
    destroy();
}

void PokemonIconRenderer::init(SDL_Renderer* renderer) {
    if (initialized || !renderer) return;

    SDL_RWops* baseRw = SDL_RWFromConstMem(BallSprites::BALL_BASE_PNG, BallSprites::BALL_BASE_PNG_SIZE);
    if (baseRw) {
        ballBaseTex = IMG_LoadTextureTyped_RW(renderer, baseRw, 1, "PNG");
    }

    SDL_RWops* topRw = SDL_RWFromConstMem(BallSprites::BALL_TOP_MASK_PNG, BallSprites::BALL_TOP_MASK_PNG_SIZE);
    if (topRw) {
        ballTopTex = IMG_LoadTextureTyped_RW(renderer, topRw, 1, "PNG");
    }

    initialized = true;
}

void PokemonIconRenderer::destroy() {
    if (ballBaseTex) {
        SDL_DestroyTexture(ballBaseTex);
        ballBaseTex = nullptr;
    }
    if (ballTopTex) {
        SDL_DestroyTexture(ballTopTex);
        ballTopTex = nullptr;
    }
    for (auto& kv : externalSpriteCache) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    externalSpriteCache.clear();
    missingExternalSprites.clear();
    initialized = false;
}

SDL_Texture* PokemonIconRenderer::getExternalSprite(SDL_Renderer* renderer, uint16_t speciesId) {
    if (speciesId == 0) return nullptr;
    if (missingExternalSprites.count(speciesId)) return nullptr;

    auto it = externalSpriteCache.find(speciesId);
    if (it != externalSpriteCache.end()) {
        return it->second;
    }

    const char* paths[2] = {
        "sd:/wiiu/apps/wsup/sprites/",
        "fs:/vol/external01/wiiu/apps/wsup/sprites/"
    };

    for (const char* base : paths) {
        std::string fullPath = std::string(base) + std::to_string(speciesId) + ".png";
        SDL_Texture* tex = IMG_LoadTexture(renderer, fullPath.c_str());
        if (tex) {
            externalSpriteCache[speciesId] = tex;
            return tex;
        }
    }

    missingExternalSprites[speciesId] = true;
    return nullptr;
}

SDL_Color PokemonIconRenderer::getTypeColor(pksm::Type type) {
    switch (type) {
        case pksm::Type::Normal:   return { 175, 175, 130, 255 };
        case pksm::Type::Fighting: return { 215,  65,  55, 255 };
        case pksm::Type::Flying:   return { 168, 144, 245, 255 };
        case pksm::Type::Poison:   return { 180,  75, 180, 255 };
        case pksm::Type::Ground:   return { 228, 196, 108, 255 };
        case pksm::Type::Rock:     return { 192, 168,  68, 255 };
        case pksm::Type::Bug:      return { 168, 195,  45, 255 };
        case pksm::Type::Ghost:    return { 125,  98, 175, 255 };
        case pksm::Type::Steel:    return { 184, 188, 214, 255 };
        case pksm::Type::Fire:     return { 242, 110,  55, 255 };
        case pksm::Type::Water:    return {  95, 155, 248, 255 };
        case pksm::Type::Grass:    return { 105, 208,  85, 255 };
        case pksm::Type::Electric: return { 250, 210,  50, 255 };
        case pksm::Type::Psychic:  return { 248,  92, 142, 255 };
        case pksm::Type::Ice:      return { 140, 222, 225, 255 };
        case pksm::Type::Dragon:   return { 120,  70, 250, 255 };
        case pksm::Type::Dark:     return { 125,  98,  82, 255 };
        case pksm::Type::Fairy:    return { 242, 155, 180, 255 };
        default:                   return {   0,   0,   0,   0 }; // Unknown / Fakemon -> skip top tint to show '?'
    }
}

void PokemonIconRenderer::renderShinyBadge(SDL_Renderer* renderer, const SDL_Rect& dstRect) {
    // Crisp 4-point pixel sparkle in top-right corner of dstRect
    int cx = dstRect.x + dstRect.w - 7;
    int cy = dstRect.y + 7;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    // Subtle dark backing for high contrast over any type color
    SDL_SetRenderDrawColor(renderer, 14, 18, 28, 220);
    SDL_Rect bg = { cx - 5, cy - 5, 11, 11 };
    SDL_RenderFillRect(renderer, &bg);

    // Gold 4-point sparkle cross
    SDL_SetRenderDrawColor(renderer, 255, 215, 50, 255);
    SDL_Rect hBar = { cx - 4, cy - 1, 9, 3 };
    SDL_Rect vBar = { cx - 1, cy - 4, 3, 9 };
    SDL_RenderFillRect(renderer, &hBar);
    SDL_RenderFillRect(renderer, &vBar);

    // Bright white sparkle core
    SDL_SetRenderDrawColor(renderer, 255, 252, 220, 255);
    SDL_Rect core = { cx - 1, cy - 1, 3, 3 };
    SDL_RenderFillRect(renderer, &core);
}

void PokemonIconRenderer::renderPokemon(SDL_Renderer* renderer, const pksm::PKX& pkm, const SDL_Rect& dstRect) {
    if (!initialized) init(renderer);

    uint16_t spec = static_cast<uint16_t>(pkm.species());
    if (spec == 0) return;

    // 1. Optional external sprite override (sd:/wiiu/apps/wsup/sprites/<dex>.png)
    SDL_Texture* extTex = getExternalSprite(renderer, spec);
    if (extTex) {
        SDL_RenderCopy(renderer, extTex, nullptr, &dstRect);
    } else {
        // 2. Built-in 2-layer shaded Pokeball fallback
        if (ballBaseTex) {
            SDL_SetTextureColorMod(ballBaseTex, 255, 255, 255);
            SDL_RenderCopy(renderer, ballBaseTex, nullptr, &dstRect);
        }

        // 3. Layer 2: Primary type color tint on top dome (skipped if type is None/Invalid so '?' stays visible)
        pksm::Type t1 = pkm.type1();
        SDL_Color tint = getTypeColor(t1);
        if (ballTopTex && tint.a > 0) {
            SDL_SetTextureColorMod(ballTopTex, tint.r, tint.g, tint.b);
            SDL_RenderCopy(renderer, ballTopTex, nullptr, &dstRect);
            SDL_SetTextureColorMod(ballTopTex, 255, 255, 255);
        }
    }

    // 4. Shiny sparkle badge (works automatically on both Pokeballs and external sprites)
    if (pkm.shiny()) {
        renderShinyBadge(renderer, dstRect);
    }
}

void PokemonIconRenderer::renderEmptySlot(SDL_Renderer* renderer, const SDL_Rect& dstRect) const {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 55, 68, 95, 90);
    SDL_Rect dot = { dstRect.x + dstRect.w / 2 - 4, dstRect.y + dstRect.h / 2 - 4, 8, 8 };
    SDL_RenderFillRect(renderer, &dot);
}
