#include "OnScreenKeyboard.hpp"
#include <algorithm>
#include <cctype>

void OnScreenKeyboard::open(const std::string& title, const std::string& initialText, int maxChars) {
    modalTitle = title;
    maxLength = std::max(1, maxChars);
    buffer = initialText.substr(0, static_cast<size_t>(maxLength));
    uppercase = true;
    cursorRow = 0;
    cursorCol = 0;
    active = true;
}

char OnScreenKeyboard::getKeyChar(int row, int col) const {
    static const char* ROWS_UPPER[4] = {
        "1234567890-",
        "QWERTYUIOP!",
        "ASDFGHJKL?'",
        "ZXCVBNM.,/ "
    };
    static const char* ROWS_LOWER[4] = {
        "1234567890-",
        "qwertyuiop!",
        "asdfghjkl?'",
        "zxcvbnm.,/ "
    };
    if (row < 0 || row >= 4 || col < 0 || col >= 11) return '\0';
    return uppercase ? ROWS_UPPER[row][col] : ROWS_LOWER[row][col];
}

void OnScreenKeyboard::appendChar(char c) {
    // TODO (Step 1): Check if static_cast<int>(buffer.size()) < maxLength
    if (static_cast<int>(buffer.size()) < maxLength)
    {
        buffer.push_back(c);
    }
}

void OnScreenKeyboard::backspace() {
    if (!buffer.empty())
    {
        buffer.pop_back();
    }
}
OskResult OnScreenKeyboard::handleEvent(const SDL_Event& event) {
    if (!active) return OskResult::None;

    auto activateCurrentCell = [&]() -> OskResult {
        if (cursorRow < 4) {
            appendChar(getKeyChar(cursorRow, cursorCol));
            return OskResult::None;
        }
        // Bottom action row (cursorRow == 4): 0=SHIFT, 1=SPACE, 2=BACKSPACE, 3=DEFAULT, 4=OK
        if (cursorCol == 0) { uppercase = !uppercase; return OskResult::None; }
        if (cursorCol == 1) { appendChar(' '); return OskResult::None; }
        if (cursorCol == 2) { backspace(); return OskResult::None; }
        if (cursorCol == 3) { buffer.clear(); active = false; return OskResult::Confirmed; } // Empty = Reset to default species name
        if (cursorCol == 4) { active = false; return OskResult::Confirmed; }
        return OskResult::None;
    };

    if (event.type == SDL_CONTROLLERBUTTONDOWN) {
        switch (event.cbutton.button) {
        case SDL_CONTROLLER_BUTTON_B:
            active = false;
            return OskResult::Cancelled;
        case SDL_CONTROLLER_BUTTON_Y:
            backspace();
            return OskResult::None;
        case SDL_CONTROLLER_BUTTON_X:
            appendChar(' ');
            return OskResult::None;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
            uppercase = !uppercase;
            return OskResult::None;
        case SDL_CONTROLLER_BUTTON_START:
            active = false;
            return OskResult::Confirmed;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            cursorRow = (cursorRow + 4) % 5;
            if (cursorRow == 4 && cursorCol > 4) cursorCol = 4;
            return OskResult::None;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            cursorRow = (cursorRow + 1) % 5;
            if (cursorRow == 4 && cursorCol > 4) cursorCol = 4;
            return OskResult::None;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: {
            int cols = (cursorRow == 4) ? 5 : 11;
            cursorCol = (cursorCol + cols - 1) % cols;
            return OskResult::None;
        }
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: {
            int cols = (cursorRow == 4) ? 5 : 11;
            cursorCol = (cursorCol + 1) % cols;
            return OskResult::None;
        }
        case SDL_CONTROLLER_BUTTON_A:
            return activateCurrentCell();
        default:
            return OskResult::None;
        }
    } else if (event.type == SDL_FINGERDOWN) {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);

        // 4 x 11 character grid
        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 11; ++c) {
                SDL_Rect keyRect = { 248 + c * 72, 275 + r * 62, 64, 52 };
                if (tx >= keyRect.x && tx <= keyRect.x + keyRect.w &&
                    ty >= keyRect.y && ty <= keyRect.y + keyRect.h) {
                    cursorRow = r;
                    cursorCol = c;
                    return activateCurrentCell();
                }
            }
        }
        // Bottom 5 action buttons
        for (int c = 0; c < 5; ++c) {
            SDL_Rect actRect = { 248 + c * 158, 530, 148, 52 };
            if (tx >= actRect.x && tx <= actRect.x + actRect.w &&
                ty >= actRect.y && ty <= actRect.y + actRect.h) {
                cursorRow = 4;
                cursorCol = c;
                return activateCurrentCell();
            }
        }
        // Top-right [B] Cancel button
        SDL_Rect cancelRect = { 910, 118, 122, 42 };
        if (tx >= cancelRect.x && tx <= cancelRect.x + cancelRect.w &&
            ty >= cancelRect.y && ty <= cancelRect.y + cancelRect.h) {
            active = false;
            return OskResult::Cancelled;
        }
    }
    return OskResult::None;
}

void OnScreenKeyboard::render(SDL_Renderer* renderer, const TextRenderer& text) const {
    if (!active) return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 6, 10, 18, 215);
    SDL_Rect dim = { 0, 0, 1280, 720 };
    SDL_RenderFillRect(renderer, &dim);

    SDL_Rect modal = { 215, 95, 850, 515 };
    SDL_SetRenderDrawColor(renderer, 20, 27, 44, 255);
    SDL_RenderFillRect(renderer, &modal);
    SDL_SetRenderDrawColor(renderer, 0, 175, 230, 255);
    SDL_RenderDrawRect(renderer, &modal);

    text.drawText(renderer, modalTitle, 248, 122, { 242, 247, 255, 255 }, 26);

    SDL_Rect cancelRect = { 910, 118, 122, 42 };
    SDL_SetRenderDrawColor(renderer, 185, 58, 68, 255);
    SDL_RenderFillRect(renderer, &cancelRect);
    text.drawCentered(renderer, "[B] CANCEL", cancelRect.x + cancelRect.w / 2, cancelRect.y + 10, { 255, 255, 255, 255 }, 17);

    // Text input preview box
    SDL_Rect inputBox = { 248, 178, 784, 68 };
    SDL_SetRenderDrawColor(renderer, 12, 17, 28, 255);
    SDL_RenderFillRect(renderer, &inputBox);
    SDL_SetRenderDrawColor(renderer, 75, 165, 235, 255);
    SDL_RenderDrawRect(renderer, &inputBox);

    text.drawText(renderer, buffer + "_", 268, 198, { 255, 255, 255, 255 }, 28);
    std::string countStr = std::to_string(buffer.size()) + "/" + std::to_string(maxLength);
    text.drawText(renderer, countStr, 955, 202, { 150, 175, 210, 255 }, 20);

    // 4 x 11 keys
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 11; ++c) {
            SDL_Rect keyRect = { 248 + c * 72, 275 + r * 62, 64, 52 };
            bool sel = (cursorRow == r && cursorCol == c);
            SDL_SetRenderDrawColor(renderer, sel ? 0 : 32, sel ? 155 : 44, sel ? 210 : 68, 255);
            SDL_RenderFillRect(renderer, &keyRect);
            SDL_SetRenderDrawColor(renderer, sel ? 140 : 60, sel ? 225 : 80, sel ? 255 : 115, 255);
            SDL_RenderDrawRect(renderer, &keyRect);

            char ch = getKeyChar(r, c);
            std::string label = (ch == ' ') ? "SPC" : std::string(1, ch);
            text.drawCentered(renderer, label, keyRect.x + keyRect.w / 2, keyRect.y + 13, { 245, 248, 255, 255 }, 22);
        }
    }

    // Bottom 5 action keys
    const char* actLabels[5] = {
        uppercase ? "SHIFT: ABC" : "SHIFT: abc",
        "[X] SPACE",
        "[Y] DEL",
        "DEFAULT",
        "[+] OK"
    };
    const SDL_Color actColors[5] = {
        { 58, 74, 110, 255 },
        { 58, 74, 110, 255 },
        { 180, 85, 65, 255 },
        { 195, 140, 42, 255 },
        { 38, 165, 105, 255 }
    };
    for (int c = 0; c < 5; ++c) {
        SDL_Rect actRect = { 248 + c * 158, 530, 148, 52 };
        bool sel = (cursorRow == 4 && cursorCol == c);
        SDL_SetRenderDrawColor(renderer, actColors[c].r, actColors[c].g, actColors[c].b, 255);
        SDL_RenderFillRect(renderer, &actRect);
        if (sel) {
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            SDL_RenderDrawRect(renderer, &actRect);
        }
        text.drawCentered(renderer, actLabels[c], actRect.x + actRect.w / 2, actRect.y + 15, { 255, 255, 255, 255 }, 17);
    }
}
