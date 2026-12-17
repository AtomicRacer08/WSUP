#include "SaveWidget.hpp"
#include <cctype>

namespace {
    std::string toUpperAscii(std::string s) {
        for (char& c : s) {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        return s;
    }
}

SDL_Color SaveWidget::getGameAccentColor() const {
    const std::string& g = info_.folderName;
    if (g == "Pokemon_Red" || g == "Pokemon_Ruby" || g == "Pokemon_FireRed" || g == "Pokemon_Omega_Ruby")
        return {255, 95, 95, 255};
    if (g == "Pokemon_Blue" || g == "Pokemon_Sapphire" || g == "Pokemon_X" || g == "Pokemon_Alpha_Sapphire")
        return {85, 175, 255, 255};
    if (g == "Pokemon_Yellow" || g == "Pokemon_Gold" || g == "Pokemon_HeartGold")
        return {255, 210, 75, 255};
    if (g == "Pokemon_Green" || g == "Pokemon_Emerald" || g == "Pokemon_LeafGreen")
        return {75, 225, 130, 255};
    if (g == "Pokemon_Silver" || g == "Pokemon_SoulSilver" || g == "Pokemon_White" || g == "Pokemon_White_2" || g == "Pokemon_Platinum")
        return {215, 225, 245, 255};
    if (g == "Pokemon_Diamond")
        return {135, 205, 255, 255};
    if (g == "Pokemon_Pearl")
        return {245, 165, 215, 255};
    if (g == "Pokemon_Black" || g == "Pokemon_Black_2")
        return {165, 175, 195, 255};
    if (g == "Pokemon_Y")
        return {245, 85, 115, 255};
    if (g == "Pokemon_Sun" || g == "Pokemon_Ultra_Sun")
        return {255, 165, 65, 255};
    if (g == "Pokemon_Moon" || g == "Pokemon_Ultra_Moon")
        return {185, 135, 255, 255};
    if (g == "Pokemon_Crystal")
        return {115, 235, 245, 255};
    return {255, 210, 90, 255};
}

CardAction SaveWidget::handleEvent(const SDL_Event& event) const {
    if (event.type == SDL_FINGERDOWN) {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);

        if (tx >= bounds_.x && tx <= bounds_.x + bounds_.w &&
            ty >= bounds_.y && ty <= bounds_.y + bounds_.h) {
            return isHighlighted ? CardAction::Open : CardAction::Select;
        }
    }
    return CardAction::None;
}

void SaveWidget::render(SDL_Renderer* renderer, const TextRenderer& text) const {
    SDL_Color accent = getGameAccentColor();
    const SDL_Color white  = {240, 244, 252, 255};
    const SDL_Color silver = {175, 188, 212, 255};

    // 1. Card background (subtle lift when highlighted)
    SDL_SetRenderDrawColor(renderer, isHighlighted ? 34 : 26, isHighlighted ? 48 : 34, isHighlighted ? 76 : 52, 255);
    SDL_RenderFillRect(renderer, &bounds_);

    // 2. Top signature color strip (4px)
    SDL_Rect topBar{bounds_.x, bounds_.y, bounds_.w, 4};
    SDL_SetRenderDrawColor(renderer, accent.r, accent.g, accent.b, 255);
    SDL_RenderFillRect(renderer, &topBar);

    // 3. Optional [BAK] badge in top-right corner when a backup exists
    if (info_.hasBackup) {
        SDL_Rect bakBadge{bounds_.x + bounds_.w - 50, bounds_.y + 12, 38, 20};
        SDL_SetRenderDrawColor(renderer, 40, 155, 95, 255);
        SDL_RenderFillRect(renderer, &bakBadge);
        text.drawCentered(renderer, "BAK", bakBadge.x + bakBadge.w / 2, bakBadge.y + 3, white, 13);
    }

    // 4. Hero Game Title (split cleanly onto 2 lines if long like "POKEMON SOULSILVER")
    std::string upperGame = toUpperAscii(info_.gameName);
    int titleFontSize = (upperGame.size() > 13) ? 20 : 24;
    if (upperGame.size() > 14 && upperGame.rfind("POKEMON ", 0) == 0) {
        text.drawText(renderer, "POKEMON", bounds_.x + 14, bounds_.y + 12, accent, 18);
        text.drawText(renderer, upperGame.substr(8), bounds_.x + 14, bounds_.y + 33, accent, 21);
    } else {
        text.drawText(renderer, upperGame, bounds_.x + 14, bounds_.y + 18, accent, titleFontSize);
    }

    // 5. Trainer Name
    std::string trainerLine = "TRAINER: " + toUpperAscii(info_.trainerName);
    text.drawText(renderer, trainerLine, bounds_.x + 14, bounds_.y + 72, white, 20);

    // 6. Bottom Metadata Row: compact [NAND]/[USB]/[RETROARCH]/[MAELLE] pill + TID | TitleID (or SD CARD)
    SDL_Color badgeColor = {110, 95, 185, 255}; // NAND (indigo)
    int badgeW = 48;
    if (info_.storageLabel == "USB") {
        badgeColor = {35, 135, 155, 255}; // USB (teal)
    } else if (info_.storageLabel == "RETROARCH") {
        badgeColor = {145, 75, 165, 255}; // RETROARCH (violet)
        badgeW = 86;
    } else if (info_.storageLabel == "MAELLE") {
        badgeColor = {42, 145, 105, 255}; // MAELLE (emerald)
        badgeW = 68;
    }

    SDL_Rect badge{bounds_.x + 14, bounds_.y + 112, badgeW, 22};
    SDL_SetRenderDrawColor(renderer, badgeColor.r, badgeColor.g, badgeColor.b, 255);
    SDL_RenderFillRect(renderer, &badge);
    text.drawCentered(renderer, info_.storageLabel, badge.x + badge.w / 2, badge.y + 3, white, 13);

    std::string idLabel = info_.titleId.empty() ? "SD CARD" : info_.titleId;
    std::string meta = "TID: " + std::to_string(info_.tid) + " | " + idLabel;
    text.drawText(renderer, meta, bounds_.x + 14 + badgeW + 6, bounds_.y + 115, silver, 13);

    // 7. Border: Gray by default, 3px Wii U Cyan (#009AC7) when highlighted
    if (isHighlighted) {
        SDL_SetRenderDrawColor(renderer, 0, 154, 199, 255);
        for (int i = 0; i < 3; ++i) {
            SDL_Rect frame{bounds_.x - i, bounds_.y - i, bounds_.w + i * 2, bounds_.h + i * 2};
            SDL_RenderDrawRect(renderer, &frame);
        }
    } else {
        SDL_SetRenderDrawColor(renderer, 75, 88, 112, 255);
        SDL_RenderDrawRect(renderer, &bounds_);
    }
}
