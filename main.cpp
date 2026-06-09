#include <SDL3/SDL.h>
#include <cstdio>
#include <iostream>
#include <string>
#include "game.h"
#include  <SDL3_image/SDL_image.h>
using namespace std;

static bool existeArchivo(const string& ruta) {
    FILE* archivo = fopen(ruta.c_str(), "rb");
    if (archivo) {
        fclose(archivo);
        return true;
    }
    return false;
}

static string buscarRutaRecurso(const string& basePath, const string& nombre) {
    string ruta = basePath + nombre;
    if (existeArchivo(ruta)) {
        return ruta;
    }

    string rutaActual = string("./") + nombre;
    if (existeArchivo(rutaActual)) {
        return rutaActual;
    }

    string rutaPadre = basePath + "..\\" + nombre;
    if (existeArchivo(rutaPadre)) {
        return rutaPadre;
    }

    return ruta;
}

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        cout << SDL_GetError();
        return 1;
    }

    const char* basePath = SDL_GetBasePath();
    if (basePath == nullptr) {
        cout << "No se pudo obtener la ruta base: " << SDL_GetError();
        SDL_Quit();
        return 1;
    }

    string rutaBase(basePath);
    string rutaMapa = buscarRutaRecurso(rutaBase, "mapa.txt");
    string rutaPacman = buscarRutaRecurso(rutaBase, "Pac-man.png");

    SDL_Window* window = SDL_CreateWindow("Pac Man", 1000, 800, 0);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, NULL);

    if (!iniciarJuego(renderer, rutaMapa.c_str(), rutaPacman.c_str())) {
        cout << "No se pudo inicializar el juego." << endl;
        destruirRecursos();
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    bool running = true;
    SDL_Event event;

    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            }
        }

        const bool* keys = SDL_GetKeyboardState(NULL);
        procesarEntrada(keys);

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);

        dibujarEscena(renderer);

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
    destruirRecursos();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}

