#include "PillButton.hpp"

namespace
{
    void fillRoundedPill(SDL_Renderer *r, SDL_Rect rect, SDL_Color col)
    {
        SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
        int rad = rect.h / 2;
        // Inside fillRoundedPill:
        if (rad < 2 || rect.w < rect.h)
        {
            SDL_RenderFillRect(r, &rect);
            return;
        }

        SDL_Rect center{rect.x + rad, rect.y, rect.w - 2 * rad, rect.h};
        SDL_RenderFillRect(r, &center);

        int cxL = rect.x + rad;
        int cxR = rect.x + rect.w - rad - 1;
        int cy = rect.y + rad;
        for (int dy = -rad; dy <= rad; ++dy)
        {
            int dx = 0;
            while ((dx + 1) * (dx + 1) + dy * dy <= rad * rad)
                ++dx;
            SDL_RenderDrawLine(r, cxL - dx, cy + dy, cxL, cy + dy);
            SDL_RenderDrawLine(r, cxR, cy + dy, cxR + dx, cy + dy);
        }
    }
}

PillButton::PillButton(const std::string &badgeText, const std::string &labelText, SDL_Color badgeBg)
    : badge(badgeText), label(labelText), badgeColor(badgeBg) {}

void PillButton::setContent(const std::string &badgeText, const std::string &labelText, SDL_Color badgeBg)
{
    badge = badgeText;
    label = labelText;
    badgeColor = badgeBg;
}

void PillButton::render(SDL_Renderer* renderer, const TextRenderer& text) const {
    if (bounds.w <= 0 || bounds.h <= 0) return;

    fillRoundedPill(renderer, bounds, { 28, 36, 56, 255 });

    int pad = 5;
    int d   = bounds.h - pad * 2;
    int textX = bounds.x + 16;

    if (d > 8) {
        SDL_Rect circle{ bounds.x + pad, bounds.y + pad, d, d };
        fillRoundedPill(renderer, circle, badgeColor);
        text.drawCentered(renderer, badge,
                          circle.x + (circle.w / 2) + 1,
                          circle.y + (circle.h / 2) - 15,
                          { 255, 255, 255, 255 }, 30);
        textX = circle.x + circle.w + 14;
    }

    int textY = bounds.y + (bounds.h / 2) - 15;
    text.drawText(renderer, label, textX, textY, { 240, 244, 252, 255 }, 22);
}



bool PillButton::isTapped(const SDL_Event &event) const
{
    if (event.type != SDL_FINGERDOWN)
        return false;
    int tx = static_cast<int>(event.tfinger.x * 1280.0f);
    int ty = static_cast<int>(event.tfinger.y * 720.0f);
    return (tx >= bounds.x && tx <= bounds.x + bounds.w &&
            ty >= bounds.y && ty <= bounds.y + bounds.h);
}
