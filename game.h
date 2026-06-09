#pragma once

#include <SDL3/SDL.h>

bool iniciarJuego(SDL_Renderer* renderer, const char* rutaMapa, const char* rutaPacman);
void destruirRecursos();
void procesarEntrada(const bool* keys);
void dibujarEscena(SDL_Renderer* renderer);
