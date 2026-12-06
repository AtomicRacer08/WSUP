#include "PartyColumnWidget.hpp"
#include "utils/i18n.hpp"

namespace
{
    bool ptInRect(int x, int y, const SDL_Rect &r)
    {
        return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
    }

    std::string shortPartyName(pksm::Species spec)
    {
        std::string name = i18n::species(pksm::Language::ENG, spec);
        if (name.empty() || name == "???")
        {
            return "#" + std::to_string(static_cast<uint16_t>(spec));
        }
        if (name.size() > 7)
        {
            return name.substr(0, 6) + ".";
        }
        return name;
    }
}

SDL_Rect PartyColumnWidget::getSlotRect(int slotIdx) const
{
    constexpr int gapY = 6;
    int slotW = bounds.w - 16;
    int slotH = 68;
    return {bounds.x + 8, bounds.y + 56 + slotIdx * (slotH + gapY), slotW, slotH};
}

int PartyColumnWidget::hitTest(int tx, int ty) const
{
    if (!ptInRect(tx, ty, bounds))
        return -1;
    for (int i = 0; i < PARTY_SLOTS; ++i)
    {
        if (ptInRect(tx, ty, getSlotRect(i)))
            return i;
    }
    return -1;
}

void PartyColumnWidget::render(SDL_Renderer *renderer, const TextRenderer &text, PokemonIconRenderer &icons,
                               const std::vector<std::unique_ptr<pksm::PKX>> &partySlots,
                               bool hasFocus, int cursorSlot) const
{
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    SDL_SetRenderDrawColor(renderer, 20, 27, 42, 245);
    SDL_RenderFillRect(renderer, &bounds);
    SDL_SetRenderDrawColor(renderer, hasFocus ? 75 : 48, hasFocus ? 175 : 62, hasFocus ? 245 : 88, 255);
    SDL_RenderDrawRect(renderer, &bounds);

    SDL_Rect hdr = {bounds.x + 10, bounds.y + 10, bounds.w - 20, 38};
    SDL_SetRenderDrawColor(renderer, 30, 41, 64, 255);
    SDL_RenderFillRect(renderer, &hdr);
    text.drawCentered(renderer, "PARTY", hdr.x + hdr.w / 2, hdr.y + 7, {240, 246, 255, 255}, 20);

    for (int i = 0; i < PARTY_SLOTS; ++i)
    {
        SDL_Rect slotRect = getSlotRect(i);
        bool selected = (hasFocus && i == cursorSlot);

        SDL_SetRenderDrawColor(renderer, selected ? 42 : 28, selected ? 58 : 37, selected ? 90 : 56, 255);
        SDL_RenderFillRect(renderer, &slotRect);
        SDL_SetRenderDrawColor(renderer, selected ? 85 : 46, selected ? 200 : 60, selected ? 255 : 85, 255);
        SDL_RenderDrawRect(renderer, &slotRect);
        if (selected)
        {
            SDL_Rect inner = {slotRect.x + 1, slotRect.y + 1, slotRect.w - 2, slotRect.h - 2};
            SDL_RenderDrawRect(renderer, &inner);
        }

        const pksm::PKX *pkm = (i < static_cast<int>(partySlots.size())) ? partySlots[i].get() : nullptr;
        SDL_Rect iconRect = {slotRect.x + 6, slotRect.y + 6, 56, 56};

        if (pkm && pkm->species() != pksm::Species::None)
        {
            icons.renderPokemon(renderer, *pkm, iconRect);
            text.drawText(renderer, shortPartyName(pkm->species()), slotRect.x + 66, slotRect.y + 14, {235, 242, 255, 255}, 14);
            text.drawText(renderer, "Lv." + std::to_string(pkm->level()), slotRect.x + 66, slotRect.y + 36, {150, 185, 235, 255}, 14);
        }
    }
}
