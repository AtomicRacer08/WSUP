#include "BoxGridWidget.hpp"
#include "utils/i18n.hpp"
#include <algorithm>

namespace {
    bool ptInRect(int x, int y, const SDL_Rect& r) {
        return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
    }

    std::string shortSpeciesName(pksm::Species spec) {
        std::string raw = i18n::species(pksm::Language::ENG, spec);
        std::string clean;
        for (size_t i = 0; i < raw.size(); ++i) {
            unsigned char c = static_cast<unsigned char>(raw[i]);
            if (c == 0xE2 && i + 2 < raw.size() &&
                static_cast<unsigned char>(raw[i + 1]) == 0x99) {
                unsigned char third = static_cast<unsigned char>(raw[i + 2]);
                if (third == 0x80) { clean.push_back('F'); i += 2; continue; }
                if (third == 0x82) { clean.push_back('M'); i += 2; continue; }
            }
            if (c >= 0x20 && c <= 0x7E && c != '\'') {
                clean.push_back(static_cast<char>(c));
            }
        }
        if (clean.empty() || clean == "???") {
            return "#" + std::to_string(static_cast<uint16_t>(spec));
        }
        if (clean.size() > 8) {
            return clean.substr(0, 7) + ".";
        }
        return clean;
    }
}

SDL_Rect BoxGridWidget::getHeaderRect() const {
    return { bounds.x + 12, bounds.y + 10, bounds.w - 24, 38 };
}

SDL_Rect BoxGridWidget::getPrevArrowRect() const {
    SDL_Rect h = getHeaderRect();
    return { h.x, h.y, 44, h.h };
}

SDL_Rect BoxGridWidget::getNextArrowRect() const {
    SDL_Rect h = getHeaderRect();
    return { h.x + h.w - 44, h.y, 44, h.h };
}

SDL_Rect BoxGridWidget::getCellRect(int slotIdx) const {
    int row = slotIdx / COLS;
    int col = slotIdx % COLS;
    constexpr int cellW = 76;
    constexpr int cellH = 82;
    constexpr int gapX = 8;
    constexpr int gapY = 6;
    int gridStartX = bounds.x + (bounds.w - (COLS * cellW + (COLS - 1) * gapX)) / 2;
    int gridStartY = bounds.y + 56;
    return { gridStartX + col * (cellW + gapX), gridStartY + row * (cellH + gapY), cellW, cellH };
}

int BoxGridWidget::hitTest(int tx, int ty) const {
    if (isLocked || !ptInRect(tx, ty, bounds)) return -1;
    if (ptInRect(tx, ty, getPrevArrowRect())) return -2;
    if (ptInRect(tx, ty, getNextArrowRect())) return -3;

    for (int i = 0; i < SLOTS_PER_BOX; ++i) {
        if (ptInRect(tx, ty, getCellRect(i))) {
            return i;
        }
    }
    return -1;
}

void BoxGridWidget::render(SDL_Renderer* renderer, const TextRenderer& text, PokemonIconRenderer& icons,
                           const std::vector<std::unique_ptr<pksm::PKX>>& slots,
                           int activeSlotCount, bool hasFocus, int cursorSlot) const {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    // Outer pane card
    SDL_SetRenderDrawColor(renderer, 20, 27, 42, 245);
    SDL_RenderFillRect(renderer, &bounds);
    SDL_SetRenderDrawColor(renderer, hasFocus ? 75 : 48, hasFocus ? 175 : 62, hasFocus ? 245 : 88, 255);
    SDL_RenderDrawRect(renderer, &bounds);

    // Box Header bar
    SDL_Rect hdr = getHeaderRect();
    SDL_SetRenderDrawColor(renderer, 30, 41, 64, 255);
    SDL_RenderFillRect(renderer, &hdr);

    if (!isLocked) {
        text.drawCentered(renderer, "<", hdr.x + 22, hdr.y + 7, { 160, 195, 240, 255 }, 22);
        text.drawCentered(renderer, ">", hdr.x + hdr.w - 22, hdr.y + 7, { 160, 195, 240, 255 }, 22);
    }
    text.drawCentered(renderer, title, hdr.x + hdr.w / 2, hdr.y + 7,
                      isLocked ? SDL_Color{ 130, 145, 175, 255 } : SDL_Color{ 240, 246, 255, 255 }, 22);

    if (isLocked) {
        for (int i = 0; i < SLOTS_PER_BOX; ++i) {
            SDL_Rect cell = getCellRect(i);
            SDL_SetRenderDrawColor(renderer, 26, 34, 52, 180);
            SDL_RenderFillRect(renderer, &cell);
            SDL_SetRenderDrawColor(renderer, 40, 52, 76, 180);
            SDL_RenderDrawRect(renderer, &cell);
        }
        SDL_Rect banner = { bounds.x + 40, bounds.y + bounds.h / 2 - 22, bounds.w - 80, 68 };
        SDL_SetRenderDrawColor(renderer, 16, 22, 36, 235);
        SDL_RenderFillRect(renderer, &banner);
        SDL_SetRenderDrawColor(renderer, 65, 85, 120, 255);
        SDL_RenderDrawRect(renderer, &banner);
        text.drawCentered(renderer, lockedMessage.empty() ? "WSUP BANK (COMING IN v0.3)" : lockedMessage,
                          banner.x + banner.w / 2, banner.y + 22, { 175, 195, 225, 255 }, 20);
        return;
    }

    // 6x5 Slot Grid
    for (int i = 0; i < SLOTS_PER_BOX; ++i) {
        SDL_Rect cell = getCellRect(i);
        bool isSlotAvailable = (i < activeSlotCount);
        bool selected = (hasFocus && isSlotAvailable && i == cursorSlot);

          if (!isSlotAvailable) {
            SDL_SetRenderDrawColor(renderer, 16, 21, 33, 160);
            SDL_RenderFillRect(renderer, &cell);
            SDL_SetRenderDrawColor(renderer, 34, 44, 65, 160);
            SDL_RenderDrawRect(renderer, &cell);
            SDL_RenderDrawLine(renderer, cell.x + 8, cell.y + 8, cell.x + cell.w - 8, cell.y + cell.h - 8);
            SDL_RenderDrawLine(renderer, cell.x + cell.w - 8, cell.y + 8, cell.x + 8, cell.y + cell.h - 8);
            continue;
        }

        SDL_SetRenderDrawColor(renderer, selected ? 42 : 28, selected ? 58 : 37, selected ? 90 : 56, 255);
        SDL_RenderFillRect(renderer, &cell);

        SDL_SetRenderDrawColor(renderer, selected ? 85 : 46, selected ? 200 : 60, selected ? 255 : 85, 255);
        SDL_RenderDrawRect(renderer, &cell);
        if (selected) {
            SDL_Rect inner = { cell.x + 1, cell.y + 1, cell.w - 2, cell.h - 2 };
            SDL_RenderDrawRect(renderer, &inner);
        }

        const pksm::PKX* pkm = (i < static_cast<int>(slots.size())) ? slots[i].get() : nullptr;
        SDL_Rect iconRect = { cell.x + (cell.w - 56) / 2, cell.y + 4, 56, 56 };

        if (pkm && pkm->species() != pksm::Species::None) {
            icons.renderPokemon(renderer, *pkm, iconRect);
            std::string label = shortSpeciesName(pkm->species());
            text.drawCentered(renderer, label, cell.x + cell.w / 2, cell.y + 62, { 220, 230, 248, 255 }, 13);
        }
    }
}
