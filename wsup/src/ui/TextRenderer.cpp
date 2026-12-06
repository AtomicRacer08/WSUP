#include "TextRenderer.hpp"
#include "ThaleahFontData.hpp"

namespace
{
    inline std::string sanitizeDisplayText(const std::string &raw, const std::string &fallbackIfEmpty = "")
    {
        std::string out;
        out.reserve(raw.size());
        for (size_t i = 0; i < raw.size(); ++i)
        {
            unsigned char c = static_cast<unsigned char>(raw[i]);
            // Skip UTF-8 right single quote E2 80 99 (ThaleahFat lacks ' glyph)
            if (c == 0xE2 && i + 2 < raw.size() &&
                static_cast<unsigned char>(raw[i + 1]) == 0x80 &&
                static_cast<unsigned char>(raw[i + 2]) == 0x99)
            {
                i += 2;
                continue;
            }
            // Map UTF-8 female/male signs E2 99 80 / E2 99 82 -> F / M
            if (c == 0xE2 && i + 2 < raw.size() &&
                static_cast<unsigned char>(raw[i + 1]) == 0x99)
            {
                unsigned char third = static_cast<unsigned char>(raw[i + 2]);
                if (third == 0x80) { out.push_back('F'); i += 2; continue; }
                if (third == 0x82) { out.push_back('M'); i += 2; continue; }
            }
            // Keep printable ASCII except apostrophe (ThaleahFat lacks ' glyph)
            if (c >= 0x20 && c <= 0x7E && c != '\'')
            {
                out.push_back(static_cast<char>(c));
            }
        }
        return out.empty() ? fallbackIfEmpty : out;
    }
}


bool TextRenderer::init(const std::string &fontPath)
{
    (void)fontPath;
    if (TTF_Init() != 0)
    {
        return false;
    }

    fontSmall = TTF_OpenFontRW(SDL_RWFromConstMem(ThaleahFat_ttf, ThaleahFat_ttf_len), 1, 16);
    fontMedium = TTF_OpenFontRW(SDL_RWFromConstMem(ThaleahFat_ttf, ThaleahFat_ttf_len), 1, 32);
    fontLarge = TTF_OpenFontRW(SDL_RWFromConstMem(ThaleahFat_ttf, ThaleahFat_ttf_len), 1, 48);

    return fontSmall != nullptr && fontMedium != nullptr && fontLarge != nullptr;
}

void TextRenderer::destroy()
{
    for (auto &kv : cache)
    {
        if (kv.second.texture)
        {
            SDL_DestroyTexture(kv.second.texture);
        }
    }
    cache.clear();

    if (fontSmall)
    {
        TTF_CloseFont(fontSmall);
        fontSmall = nullptr;
    }
    if (fontMedium)
    {
        TTF_CloseFont(fontMedium);
        fontMedium = nullptr;
    }
    if (fontLarge)
    {
        TTF_CloseFont(fontLarge);
        fontLarge = nullptr;
    }
    TTF_Quit();
}

TTF_Font *TextRenderer::pickFont(int size) const
{
    if (size <= 20)
        return fontSmall;
    if (size >= 40)
        return fontLarge;
    return fontMedium;
}

void TextRenderer::drawText(SDL_Renderer *renderer, const std::string &text, int x, int y, SDL_Color color, int size) const
{
    std::string clean = sanitizeDisplayText(text);
    if (clean.empty())
        return;
    TTF_Font *font = pickFont(size);
    if (!font)
        return;

    std::string key = std::to_string(size) + "_" +
                      std::to_string(color.r) + "_" +
                      std::to_string(color.g) + "_" +
                      std::to_string(color.b) + "_" +
                      std::to_string(color.a) + "_" + clean;

    auto it = cache.find(key);
    if (it == cache.end())
    {
        SDL_Surface *surface = TTF_RenderText_Solid(font, clean.c_str(), color);
        if (!surface)
            return;
        SDL_Texture *tex = SDL_CreateTextureFromSurface(renderer, surface);
        CachedText entry{tex, surface->w, surface->h};
        SDL_FreeSurface(surface);
        if (!tex)
            return;
        it = cache.emplace(std::move(key), entry).first;
    }

    SDL_Rect dst = {x, y, it->second.w, it->second.h};
    SDL_RenderCopy(renderer, it->second.texture, nullptr, &dst);
}

void TextRenderer::drawCentered(SDL_Renderer *renderer, const std::string &text, int centerX, int y, SDL_Color color, int size) const
{
    std::string clean = sanitizeDisplayText(text);
    if (clean.empty())
        return;
    TTF_Font *font = pickFont(size);
    if (!font)
        return;

    int w = 0, h = 0;
    if (TTF_SizeText(font, clean.c_str(), &w, &h) == 0)
    {
        drawText(renderer, clean, centerX - (w / 2), y, color, size);
    }
}

