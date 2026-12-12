#pragma once
#include <SDL2/SDL.h>
#include <string>
#include "../TextRenderer.hpp"

enum class OskResult {
    None,
    Confirmed,
    Cancelled
};

class OnScreenKeyboard {
public:
    OnScreenKeyboard() = default;

    void open(const std::string& title, const std::string& initialText, int maxChars);
    void close() { active = false; }
    bool isOpen() const { return active; }

    OskResult handleEvent(const SDL_Event& event);
    void render(SDL_Renderer* renderer, const TextRenderer& text) const;

    const std::string& getText() const { return buffer; }

private:
    bool active = false;
    std::string modalTitle = "RENAME POKEMON";
    std::string buffer;
    int maxLength = 12;
    bool uppercase = true;

    // 4 rows x 11 keys grid + bottom action row (row 4: 0=SHIFT, 1=SPACE, 2=BACKSPACE, 3=DEFAULT, 4=OK)
    int cursorRow = 0;
    int cursorCol = 0;

    char getKeyChar(int row, int col) const;
    void appendChar(char c);
    void backspace();
};
