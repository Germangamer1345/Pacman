#include "game.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <vector>
#include <ctime>
#include <SDL3_image/SDL_image.h>
#include <iostream>
using namespace std;

struct Record {
    char nombre[20];
    int puntos;
};

static Record* records = nullptr;
static int cantidadRecords = 0;
static int mejorPuntaje = 0;

struct Fantasma{
    float x, y;

    // posición inicial
    float spawnX, spawnY;

    float dx, dy;
    float speed;    
    int texIndex;
};

static const int MAP_REN = 22;
static const int MAP_COL = 19;
static int mapa[MAP_REN][MAP_COL];
static bool mapaCargado = false;
static SDL_Texture* pacmanTexture = nullptr;
static float pacmanX = 9 * 32.0f;
static float pacmanY = 12 * 32.0f;
static double pacmanAngle = 0.0;
static int puntuacionActual = 0;
static const char* rutaMapaGlobal = nullptr;
static bool puertaAbierta = false;
static Uint64 tiempoInicio = 0;
static const int DELAY_PUERTA = 5000; // 5 segundos
static bool modoSuper = false;
static Uint64 tiempoSuper = 0;
static const int DURACION_SUPER = 8000; // 8 segundos
static bool delayReinicio = false;
static bool delayNivelCompleto = false;
static Uint64 tiempoReinicio = 0;
static const int RETRASO_REINICIO = 3000; // 3 segundos para mostrar puntuación o reiniciar nivel
static std::vector<Fantasma> fantasmas;


// Sistema de dirección encolada
static float sigDx = 0.0f;
static float sigDy = 0.0f;
static float actDx = 0.0f;
static float actDy = 0.0f;

static bool esMuro(int fila, int columna) {

    if (fila < 0 || fila >= MAP_REN ||
        columna < 0 || columna >= MAP_COL) {
        return true;
    }

    int celda = mapa[fila][columna];

    // muro normal
    if (celda == 1)
        return true;

    // puerta cerrada
    if (celda == 7 && !puertaAbierta)
        return true;

    return false;
}

static bool puedeMover(float nuevaX, float nuevoY) {
    float izq = nuevaX;
    float arriba = nuevoY;
    float der = nuevaX + 31.0f;
    float abajo = nuevoY + 31.0f;

    int colIzq = static_cast<int>(izq / 32.0f);
    int colDer = static_cast<int>(der / 32.0f);
    int filaArriba = static_cast<int>(arriba / 32.0f);
    int filaAbajo = static_cast<int>(abajo / 32.0f);

    return !esMuro(filaArriba, colIzq)
        && !esMuro(filaArriba, colDer)
        && !esMuro(filaAbajo, colIzq)
        && !esMuro(filaAbajo, colDer);
}

static std::vector<SDL_Texture*> ghostTextures;
static SDL_Texture* scaredGhostTexture = nullptr;

static void guardarRecord() {

    if (records == nullptr)
        return;

    strcpy(records[0].nombre, "Jugador");
    records[0].puntos = mejorPuntaje;

    FILE* archivo = fopen("record.dat", "wb");

    if (archivo == nullptr)
        return;

    fwrite(records, sizeof(Record), 1, archivo);

    fclose(archivo);
}

static void cargarRecord() {

    FILE* archivo = fopen("record.dat", "rb");

    if (archivo == nullptr)
        return;

    if (records != nullptr &&
        fread(records, sizeof(Record), 1, archivo) == 1) {

        mejorPuntaje = records[0].puntos;
    }

    fclose(archivo);
}

static bool cargarMapa(const char* ruta) {
    FILE* archivo = fopen(ruta, "r");
    if (archivo == NULL) {
        return false;
    }

    fantasmas.clear();

    char linea[64];
    for (int i = 0; i < MAP_REN; i++) {
        if (!fgets(linea, sizeof(linea), archivo)) {
            break;
        }
        for (int j = 0; j < MAP_COL; j++) {
            char caracter = linea[j];
            if (caracter == '1') {
                mapa[i][j] = 1;
            } else if (caracter == '0') {
                mapa[i][j] = 2; // punto/pepita
            } else if (caracter == '7') {
                mapa[i][j] = 7; // puerta fantasma
            } 
            else if (caracter == '8') {
                mapa[i][j] = 8; // super pastilla
            }else {
                mapa[i][j] = 0; // celda libre sin punto
                // '3','4','5','6' = posiciones iniciales de distintos fantasmas
                if (caracter >= '3' && caracter <= '6') {
                    int id = caracter - '3';
                    Fantasma f;
                    f.x = j * 32.0f;
                    f.y = i * 32.0f;
                    f.spawnX = f.x;
                    f.spawnY = f.y;
                    f.dx = 0.0f;
                    f.dy = 0.0f;
                    f.speed = 0.0f;
                    f.texIndex = id; // asigna la textura según el dígito en el mapa
                    fantasmas.push_back(f);
                } else if (caracter == '2') {
                    pacmanX = j * 32.0f;
                    pacmanY = i * 32.0f;
                }
            }
        }
    }

    fclose(archivo);
    mapaCargado = true;
    return true;
}

static const float SPEED = 1.5f;
static const float PACMAN_SPEED = 2.0f;

static void actualizarPuntos();
static void reiniciarNivel();
static bool nivelCompletado();

static void colisionpacfantasma() {

    for (Fantasma& fantasma : fantasmas) {

        float dx =
            (pacmanX + 16.0f) -
            (fantasma.x + 16.0f);

        float dy =
            (pacmanY + 16.0f) -
            (fantasma.y + 16.0f);

        float distancia =
            sqrt(dx * dx + dy * dy);

        if (distancia < 20.0f) {

            // Pacman tiene poder
            if (modoSuper) {

                // Regresar fantasma al spawn
                fantasma.x = fantasma.spawnX;
                fantasma.y = fantasma.spawnY;

                fantasma.dx = 0;
                fantasma.dy = 0;

                // puntos extra
                puntuacionActual += 200;
            }
            else {

                // Pacman muere: iniciar delay de reinicio para mostrar puntuación
                if (!delayReinicio && !delayNivelCompleto) {
                    if (puntuacionActual > mejorPuntaje) {
                        mejorPuntaje = puntuacionActual;
                        guardarRecord();
                    }
                    delayReinicio = true;
                    tiempoReinicio = SDL_GetTicks();
                    actDx = 0.0f;
                    actDy = 0.0f;
                    sigDx = 0.0f;
                    sigDy = 0.0f;
                }
                break;
            }
        }
    }
}

static void reiniciarNivel() {

    if (rutaMapaGlobal == nullptr) {
        return;
    }

    if (!cargarMapa(rutaMapaGlobal)) {
        return;
    }

    // Reiniciar movimiento
    sigDx = 0.0f;
    sigDy = 0.0f;
    actDx = 0.0f;
    actDy = 0.0f;

    // Reiniciar puerta
    puertaAbierta = false;
    tiempoInicio = SDL_GetTicks();

    // Reiniciar super pastilla
    modoSuper = false;
    tiempoSuper = 0;

    // Reiniciar puntuación
    puntuacionActual = 0;
}

static bool nivelCompletado() {
    if (!mapaCargado) {
        return false;
    }
    for (int i = 0; i < MAP_REN; i++) {
        for (int j = 0; j < MAP_COL; j++) {
            if (mapa[i][j] == 2 || mapa[i][j] == 8) {
                return false;
            }
        }
    }
    return true;
}

static void actualizarFantasmas() {
    for (Fantasma& fantasma : fantasmas) {

        float centroX = round(fantasma.x / 32.0f) * 32.0f;
        float centroY = round(fantasma.y / 32.0f) * 32.0f;

        // Ajustar al centro de la cuadrícula
        if (abs(fantasma.x - centroX) < SPEED)
            fantasma.x = centroX;

        if (abs(fantasma.y - centroY) < SPEED)
            fantasma.y = centroY;

        bool centrado =
            ((int)fantasma.x % 32 == 0) &&
            ((int)fantasma.y % 32 == 0);

        if (centrado) {

            struct Direccion {
                float dx, dy;
            };

            vector<Direccion> opciones;

            // Revisar posibles caminos
            if (puedeMover(fantasma.x + SPEED, fantasma.y))
                opciones.push_back({ SPEED, 0 });

            if (puedeMover(fantasma.x - SPEED, fantasma.y))
                opciones.push_back({ -SPEED, 0 });

            if (puedeMover(fantasma.x, fantasma.y + SPEED))
                opciones.push_back({ 0, SPEED });

            if (puedeMover(fantasma.x, fantasma.y - SPEED))
                opciones.push_back({ 0, -SPEED });

            // Evitar dar media vuelta inmediata
            vector<Direccion> validas;

            for (auto& d : opciones) {
                if (d.dx != -fantasma.dx ||
                    d.dy != -fantasma.dy) {
                    validas.push_back(d);
                }
            }

            // Elegir nueva dirección aleatoria
            if (!validas.empty()) {
                int i = rand() % validas.size();
                fantasma.dx = validas[i].dx;
                fantasma.dy = validas[i].dy;
            }
        }

        // Movimiento
        float nextX = fantasma.x + fantasma.dx;
        float nextY = fantasma.y + fantasma.dy;

        if (puedeMover(nextX, nextY)) {
            fantasma.x = nextX;
            fantasma.y = nextY;
        }
        else {
            // Si choca, buscar nueva dirección inmediatamente
            fantasma.dx = 0;
            fantasma.dy = 0;
        }
    }
}

static bool cargarTexturasFantasmas(SDL_Renderer* renderer) {
    for (SDL_Texture* t : ghostTextures) {
        if (t != nullptr) {
            SDL_DestroyTexture(t);
        }
    }
    ghostTextures.clear();
    if (scaredGhostTexture != nullptr) {
        SDL_DestroyTexture(scaredGhostTexture);
        scaredGhostTexture = nullptr;
    }

    // Intentar cargar hasta 4 imágenes: fantasma0.png .. fantasma3.png
    for (int i = 0; i < 4; ++i) {
        char ruta[256];
        // Busca archivos en el directorio actual con nombres estándares
        sprintf(ruta, "fantasma%d.png", i);
        SDL_Texture* t = IMG_LoadTexture(renderer, ruta);
        if (!t) {
            std::cout << "No se pudo cargar "
              << ruta
              << "\nError SDL: "
              << SDL_GetError()
              << std::endl;
        }
        if (t) {
            ghostTextures.push_back(t);
        } else {
            // No hay imagen: crear una textura objetivo y dibujar un fantasma simple
            const Uint8 colores[4][3] = {
                {255, 0, 0},     // Blinky
                {255, 165, 0},   // Clyde
                {0, 255, 255},   // Inky
                {255, 192, 203}  // Pinky
            };
            Uint8 r = colores[i][0];
            Uint8 g = colores[i][1];
            Uint8 b = colores[i][2];
            SDL_Texture* tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, 32, 32);
            if (tex) {
                // Guardar el target actual
                SDL_Texture* prevTarget = SDL_GetRenderTarget(renderer);
                SDL_SetRenderTarget(renderer, tex);
                // Fondo del fantasma
                SDL_SetRenderDrawColor(renderer, r, g, b, 255);
                SDL_RenderClear(renderer);
                // Ojos blancos
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                SDL_FRect ojo1f = {6.0f, 8.0f, 6.0f, 6.0f};
                SDL_FRect ojo2f = {20.0f, 8.0f, 6.0f, 6.0f};
                SDL_RenderFillRect(renderer, &ojo1f);
                SDL_RenderFillRect(renderer, &ojo2f);
                // Pupilas negras
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_FRect pup1f = {8.0f, 10.0f, 3.0f, 3.0f};
                SDL_FRect pup2f = {22.0f, 10.0f, 3.0f, 3.0f};
                SDL_RenderFillRect(renderer, &pup1f);
                SDL_RenderFillRect(renderer, &pup2f);
                // Restaurar target
                SDL_SetRenderTarget(renderer, prevTarget);
                ghostTextures.push_back(tex);
            } else {
                ghostTextures.push_back(nullptr);
            }
        }
    }
    // Cargar la textura de fantasmas asustados
    scaredGhostTexture = IMG_LoadTexture(renderer, "asustado.png");
    if (!scaredGhostTexture) {
        std::cout << "No se pudo cargar asustado.png"
                  << "\nError SDL: "
                  << SDL_GetError()
                  << std::endl;
    }

    return true;
}

static void dibujarFantasmas(SDL_Renderer* renderer) {
    // Colores por defecto (fallback) para 4 fantasmas
    const Uint8 colores[4][3] = {
        {255, 0, 0},     // Blinky (rojo)
        {255, 165, 0},   // Clyde (naranja)
        {0, 255, 255},   // Inky (azul)
        {255, 192, 203}  // Pinky (rosa)
    };

    for (const Fantasma& fantasma : fantasmas) {
        int idx = fantasma.texIndex;
        SDL_Texture* textureToRender = nullptr;
        if (modoSuper && scaredGhostTexture != nullptr) {
            textureToRender = scaredGhostTexture;
        } else if (idx >= 0 && idx < static_cast<int>(ghostTextures.size()) && ghostTextures[idx] != nullptr) {
            textureToRender = ghostTextures[idx];
        }

        SDL_FRect dest = { fantasma.x, fantasma.y, 32.0f, 32.0f };
        if (textureToRender != nullptr) {
            SDL_RenderTexture(renderer, textureToRender, NULL, &dest);
        } else {
            // Fallback por color según el id (si no hay textura)
            int colorIdx = (idx >= 0 && idx < 4) ? idx : 0;
            SDL_SetRenderDrawColor(renderer, colores[colorIdx][0], colores[colorIdx][1], colores[colorIdx][2], 255);
            SDL_RenderFillRect(renderer, &dest);
        }
    }
}

static bool cargarPacman(SDL_Renderer* renderer, const char* ruta) {
    if (renderer == nullptr) {
        return false;
    }

    SDL_Surface* surface = IMG_Load(ruta);

    if (surface == NULL) {
            std::cout << "Error cargando PNG: "
              << ruta
              << "\nError SDL: "
              << SDL_GetError()
              << std::endl;
        return false;
    }

    pacmanTexture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
    return pacmanTexture != nullptr;
}

bool iniciarJuego(SDL_Renderer* renderer, const char* rutaMapa, const char* rutaPacman) {
    rutaMapaGlobal = rutaMapa;
    records = (Record*)malloc(sizeof(Record));

    if (records != nullptr) {
        cantidadRecords = 1;
    }
    strcpy(records[0].nombre, "Jugador");
    records[0].puntos = mejorPuntaje;

    if (records != nullptr) {
        cantidadRecords = 10;
    }

    cargarRecord();
    if (!cargarMapa(rutaMapa)) {
        return false;
    }
    if (!cargarPacman(renderer, rutaPacman)) {
        return false;
    }
    // Intentar cargar texturas de fantasmas (si existen archivos fantasma0.png..fantasma3.png)
    cargarTexturasFantasmas(renderer);
    puntuacionActual = 0;
    puertaAbierta = false;
    tiempoInicio = SDL_GetTicks();
    srand(time(NULL));
    return true;
}

static void actualizarPacman() {

    // Intentar cambiar de dirección
    if (sigDx != 0.0f || sigDy != 0.0f) {

        // Centro de la celda actual
        float centroX = round(pacmanX / 32.0f) * 32.0f;
        float centroY = round(pacmanY / 32.0f) * 32.0f;

        // Si quiere subir/bajar, alinear X
        if (sigDy != 0.0f) {
            if (abs(pacmanX - centroX) < SPEED) {
                pacmanX = centroX;
            }
        }

        // Si quiere izquierda/derecha, alinear Y
        if (sigDx != 0.0f) {
            if (abs(pacmanY - centroY) < SPEED) {
                pacmanY = centroY;
            }
        }

        float sigX = pacmanX + sigDx;
        float sigY = pacmanY + sigDy;

        if (puedeMover(sigX, sigY)) {
            actDx = sigDx;
            actDy = sigDy;

            if (actDx > 0.0f) {         // derecha
                pacmanAngle = 180.0;
            }
            else if (actDx < 0.0f) {    // izquierda
                pacmanAngle = 0.0;
            }
            else if (actDy < 0.0f) {    // arriba
                pacmanAngle = 90.0;
            }
            else if (actDy > 0.0f) {    // abajo
                pacmanAngle = 270.0;
            }
        }
    }

    // Seguir movimiento actual
    float nextX = pacmanX + actDx;
    float nextY = pacmanY + actDy;

    if (puedeMover(nextX, nextY)) {
        pacmanX = nextX;
        pacmanY = nextY;
        actualizarPuntos();
    }
}

void procesarEntrada(const bool* keys) {
    if (!keys) return;

    if (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP]) {
        sigDx = 0;
        sigDy = -PACMAN_SPEED;
    }
    else if (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN]) {
        sigDx = 0;
        sigDy = PACMAN_SPEED;
    }
    else if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT]) {
        sigDx = -PACMAN_SPEED;
        sigDy = 0;
    }
    else if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) {
        sigDx = PACMAN_SPEED;
        sigDy = 0;
    }

    actualizarPacman();
}

static void dibujarMapa(SDL_Renderer* renderer) {
    if (!mapaCargado) {
        return;
    }

    SDL_SetRenderDrawColor(renderer, 0, 0, 255, 255);
    for (int i = 0; i < MAP_REN; i++) {
        for (int j = 0; j < MAP_COL; j++) {
            if (mapa[i][j] == 1) {
                SDL_FRect pared = {j * 32.0f, i * 32.0f, 32.0f, 32.0f};
                SDL_RenderFillRect(renderer, &pared);
            }
        }
    }
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    for (int i = 0; i < MAP_REN; i++) {
        for (int j = 0; j < MAP_COL; j++) {
            if (mapa[i][j] == 2) {
                SDL_FRect punto = {j * 32.0f + 12.0f, i * 32.0f + 12.0f, 8.0f, 8.0f};
                SDL_RenderFillRect(renderer, &punto);
            }
            if (mapa[i][j] == 8) {

            SDL_FRect superPunto = {
                j * 32.0f + 8.0f,
                i * 32.0f + 8.0f,
                16.0f,
                16.0f
            };
            SDL_RenderFillRect(renderer, &superPunto);
            }       
        }
    }
}

static void actualizarPuntos() {
    if (mapaCargado) {
        int col = static_cast<int>((pacmanX + 16.0f) / 32.0f);
        int ren = static_cast<int>((pacmanY + 16.0f) / 32.0f);
        if (col >= 0 && col < MAP_COL && ren >= 0 && ren < MAP_REN) {
            if (mapa[ren][col] == 2) {
                mapa[ren][col] = 0;
                puntuacionActual += 10;
            }
            else if (mapa[ren][col] == 8) {
            mapa[ren][col] = 0;
            // activar modo super
            modoSuper = true;
            tiempoSuper = SDL_GetTicks();
            puntuacionActual += 50;
            }
        }
    }
}

static const int DIGITO_PATRON[10][7] = {
    {0x1F, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1F},
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x1F, 0x01, 0x01, 0x1F, 0x10, 0x10, 0x1F},
    {0x1F, 0x01, 0x01, 0x1F, 0x01, 0x01, 0x1F},
    {0x11, 0x11, 0x11, 0x1F, 0x01, 0x01, 0x01},
    {0x1F, 0x10, 0x10, 0x1F, 0x01, 0x01, 0x1F},
    {0x1F, 0x10, 0x10, 0x1F, 0x11, 0x11, 0x1F},
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x1F, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x1F},
    {0x1F, 0x11, 0x11, 0x1F, 0x01, 0x01, 0x1F}
};

static void dibujarDigito(SDL_Renderer* renderer, int digito, float x, float y, float tamaño) {
    if (digito < 0 || digito > 9) {
        return;
    }
    for (int fila = 0; fila < 7; fila++) {
        int bits = DIGITO_PATRON[digito][fila];
        for (int col = 0; col < 5; col++) {
            if (bits & (1 << (4 - col))) {
                SDL_FRect pixel = { x + col * tamaño, y + fila * tamaño, tamaño - 1.0f, tamaño - 1.0f };
                SDL_RenderFillRect(renderer, &pixel);
            }
        }
    }
}

static void dibujarNumero(SDL_Renderer* renderer, int numero, float x, float y, float tamaño) {
    char buffer[16];
    sprintf(buffer, "%d", numero);
    for (int i = 0; buffer[i] != '\0'; i++) {
        int digito = buffer[i] - '0';
        dibujarDigito(renderer, digito, x + i * (tamaño * 6.0f), y, tamaño);
    }
}

static void dibujarPuntuacion(SDL_Renderer* renderer)
{
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);

    dibujarNumero(
        renderer,
        puntuacionActual,
        500,
        10,
        2.5f
    );

    dibujarNumero(
        renderer,
        mejorPuntaje,
        500,
        40,
        2.5f
    );
}

static void dibujarPacmanInterno(SDL_Renderer* renderer)
{
    if (pacmanTexture == nullptr)
        return;

    SDL_FRect destino = {
        pacmanX,
        pacmanY,
        32.0f,
        32.0f
    };

    SDL_FPoint centro = {
        16.0f,
        16.0f
    };

    SDL_RenderTextureRotated(
        renderer,
        pacmanTexture,
        nullptr,        // dibuja toda la textura
        &destino,
        pacmanAngle,
        &centro,
        SDL_FLIP_NONE
    );
}

void dibujarEscena(SDL_Renderer* renderer) {
    if (modoSuper && SDL_GetTicks() - tiempoSuper >= DURACION_SUPER) {
    modoSuper = false;
    }
    if (!puertaAbierta &&
    SDL_GetTicks() - tiempoInicio >= DELAY_PUERTA) {

    puertaAbierta = true;
    }
    if (delayReinicio) {
        if (SDL_GetTicks() - tiempoReinicio >= RETRASO_REINICIO) {
            delayReinicio = false;
            reiniciarNivel();
        }

        dibujarMapa(renderer);
        dibujarFantasmas(renderer);
        dibujarPacmanInterno(renderer);
        dibujarPuntuacion(renderer);
        return;
    }

    actualizarFantasmas();
    actualizarPuntos();

    if (!delayNivelCompleto && nivelCompletado()) {

    if (puntuacionActual > mejorPuntaje) {
        mejorPuntaje = puntuacionActual;
        guardarRecord();
    }

        delayNivelCompleto = true;
        tiempoReinicio = SDL_GetTicks();

        actDx = 0.0f;
        actDy = 0.0f;
        sigDx = 0.0f;
        sigDy = 0.0f;
    }

    if (delayNivelCompleto) {
        if (SDL_GetTicks() - tiempoReinicio >= RETRASO_REINICIO) {
            delayNivelCompleto = false;
            reiniciarNivel();
        }

        dibujarMapa(renderer);
        dibujarFantasmas(renderer);
        dibujarPacmanInterno(renderer);
        dibujarPuntuacion(renderer);
        return;
    }

    dibujarMapa(renderer);
    dibujarFantasmas(renderer);
    dibujarPacmanInterno(renderer);
    dibujarPuntuacion(renderer);
    colisionpacfantasma();
}

void destruirRecursos() {

    if (pacmanTexture != nullptr) {
        SDL_DestroyTexture(pacmanTexture);
        pacmanTexture = nullptr;
    }

    if (records != nullptr) {
        free(records);
        records = nullptr;
    }

    // Liberar texturas de fantasmas
    for (SDL_Texture* t : ghostTextures) {
        if (t != nullptr) {
            SDL_DestroyTexture(t);
        }
    }

    ghostTextures.clear();

    if (scaredGhostTexture != nullptr) {
        SDL_DestroyTexture(scaredGhostTexture);
        scaredGhostTexture = nullptr;
    }
}
