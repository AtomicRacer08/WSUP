#include "DualDisplay.hpp"

bool DualDisplay::init() {
    m_window = SDL_CreateWindow("WSUP", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 1280, 720, 0);
    if (!m_window) return false;

    m_renderer = SDL_CreateRenderer(m_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    return m_renderer != nullptr;
}

void DualDisplay::present() {
    SDL_RenderPresent(m_renderer);
}

void DualDisplay::destroy() {
    if (m_renderer) { SDL_DestroyRenderer(m_renderer); m_renderer = nullptr; }
    if (m_window)   { SDL_DestroyWindow(m_window);     m_window   = nullptr; }
}
