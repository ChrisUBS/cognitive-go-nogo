#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <random>
#include <string>
#include <vector>

const SDL_Color GREEN = {0, 255, 0, 255};
const SDL_Color RED = {255, 0, 0, 255};
const SDL_Color YELLOW = {255, 255, 0, 255};
const SDL_Color BLACK = {0, 0, 0, 255};
const SDL_Color WHITE = {255, 255, 255, 255};

constexpr int WINDOW_WIDTH = 800;
constexpr int WINDOW_HEIGHT = 600;
constexpr float CIRCLE_RADIUS = 150.0f;
constexpr float FIX_RADIUS = 10.0f;
constexpr float TRIGGER_THRESHOLD = 0.5f;
constexpr int FIX_MS = 500;
constexpr int TRIAL_MS = 1000;
constexpr int ITI_MS = 500;

struct Ensayo {
    SDL_Color color;
    std::string tipo;  // "Go" o "NoGo"
    std::string lado;  // "izquierda", "derecha" o "ninguno"
};

struct TriggerState {
    bool lt = false;
    bool rt = false;
};

struct TriggerCalibration {
    float ltBase = 0.0f;
    float rtBase = 0.0f;
};

bool sameColor(const SDL_Color& a, const SDL_Color& b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

int colorIndex(const SDL_Color& color) {
    if (sameColor(color, GREEN)) return 0;
    if (sameColor(color, RED)) return 1;
    return 2;
}

float clamp01(float value) {
    return std::max(0.0f, std::min(1.0f, value));
}

float normalizeTrigger(Sint16 value) {
    return clamp01(static_cast<float>(value) / 32767.0f);
}

bool pumpEvents(bool& running) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            running = false;
            return false;
        }
    }
    return true;
}

bool sleepWithEvents(bool& running, int durationMs) {
    const Uint64 start = SDL_GetTicks();
    while (running && (SDL_GetTicks() - start) < static_cast<Uint64>(durationMs)) {
        if (!pumpEvents(running)) return false;
        SDL_Delay(10);
    }
    return running;
}

void clearWithColor(SDL_Renderer* renderer, const SDL_Color& color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderClear(renderer);
}

void drawFilledCircle(SDL_Renderer* renderer, float cx, float cy, float radius, const SDL_Color& color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    const int r = static_cast<int>(radius);
    for (int dy = -r; dy <= r; ++dy) {
        const float dx = std::sqrt((radius * radius) - static_cast<float>(dy * dy));
        SDL_RenderLine(renderer, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

TriggerCalibration calibrateTriggers(SDL_Gamepad* gamepad) {
    SDL_UpdateGamepads();
    TriggerCalibration calib;
    calib.ltBase = normalizeTrigger(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
    calib.rtBase = normalizeTrigger(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
    return calib;
}

TriggerState readTriggers(SDL_Gamepad* gamepad, const TriggerCalibration& calib, float threshold) {
    SDL_UpdateGamepads();
    float lt = normalizeTrigger(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER)) - calib.ltBase;
    float rt = normalizeTrigger(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) - calib.rtBase;
    if (lt < 0.0f) lt = 0.0f;
    if (rt < 0.0f) rt = 0.0f;
    return {lt > threshold, rt > threshold};
}

int main(int, char**) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        std::cerr << "ERROR: SDL_Init fallo: " << SDL_GetError() << "\n";
        return -1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "Tarea Go/No-Go con Gatillos Xbox (SDL3)",
        WINDOW_WIDTH,
        WINDOW_HEIGHT,
        0
    );
    if (!window) {
        std::cerr << "ERROR: SDL_CreateWindow fallo: " << SDL_GetError() << "\n";
        SDL_Quit();
        return -1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) {
        std::cerr << "ERROR: SDL_CreateRenderer fallo: " << SDL_GetError() << "\n";
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

    int gamepadCount = 0;
    SDL_JoystickID* gamepads = SDL_GetGamepads(&gamepadCount);
    if (!gamepads || gamepadCount <= 0) {
        std::cout << "WARNING: No se detecto mando Xbox. Conectalo y reinicia.\n";
        if (!gamepads) {
            std::cout << "SDL_GetGamepads fallo: " << SDL_GetError() << "\n";
        }
        SDL_free(gamepads);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

    const SDL_JoystickID gamepadId = gamepads[0];
    SDL_free(gamepads);
    if (!SDL_IsGamepad(gamepadId)) {
        std::cout << "WARNING: El primer dispositivo no es un gamepad compatible.\n";
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

    SDL_Gamepad* gamepad = SDL_OpenGamepad(gamepadId);
    if (!gamepad) {
        std::cerr << "ERROR: SDL_OpenGamepad fallo: " << SDL_GetError() << "\n";
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

    std::cout << "Control: " << SDL_GetGamepadName(gamepad) << "\n";

    if (!SDL_GamepadHasAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) ||
        !SDL_GamepadHasAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) {
        std::cout << "WARNING: Este gamepad no reporta gatillos analogicos.\n";
        SDL_CloseGamepad(gamepad);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

    std::cout << "OK: Mando Xbox detectado. Controles:\n";
    std::cout << "   Gatillo DERECHO (RT) -> circulo VERDE\n";
    std::cout << "   Gatillo IZQUIERDO (LT) -> circulo ROJO\n";
    std::cout << "   En estimulo AMARILLO no debes presionar nada.\n";

    std::cout << "Suelta ambos gatillos para calibrar...\n";
    bool running = true;
    if (!sleepWithEvents(running, 300)) {
        SDL_CloseGamepad(gamepad);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    }
    const TriggerCalibration calib = calibrateTriggers(gamepad);
    std::cout << "Mapeo LT: AXIS_LEFT_TRIGGER | RT: AXIS_RIGHT_TRIGGER\n";

    std::vector<Ensayo> ensayos;
    for (int i = 0; i < 15; ++i) {
        ensayos.push_back({GREEN, "Go", "derecha"});
        ensayos.push_back({RED, "Go", "izquierda"});
    }
    for (int i = 0; i < 10; ++i) {
        ensayos.push_back({YELLOW, "NoGo", "ninguno"});
    }

    std::mt19937 rng(std::random_device{}());
    std::array<std::vector<Ensayo>, 3> buckets;
    for (const auto& e : ensayos) {
        buckets[colorIndex(e.color)].push_back(e);
    }
    for (auto& bucket : buckets) {
        std::shuffle(bucket.begin(), bucket.end(), rng);
    }

    std::array<int, 3> remaining = {
        static_cast<int>(buckets[0].size()),
        static_cast<int>(buckets[1].size()),
        static_cast<int>(buckets[2].size())
    };
    std::vector<Ensayo> ordenados;
    ordenados.reserve(ensayos.size());
    int prevColor = -1;

    while (ordenados.size() < ensayos.size()) {
        std::vector<int> candidates;
        candidates.reserve(3);
        for (int color = 0; color < 3; ++color) {
            if (remaining[color] == 0 || color == prevColor) continue;

            std::array<int, 3> nextRemaining = remaining;
            nextRemaining[color]--;
            const int total = nextRemaining[0] + nextRemaining[1] + nextRemaining[2];
            const int maxRemaining = std::max({nextRemaining[0], nextRemaining[1], nextRemaining[2]});
            if (maxRemaining > (total - maxRemaining + 1)) continue;

            const int sameAsPrev = nextRemaining[color];
            const int others = total - sameAsPrev;
            if (sameAsPrev > others) continue;

            candidates.push_back(color);
        }

        if (candidates.empty()) {
            std::cerr << "ERROR: No se pudo generar una secuencia sin colores repetidos.\n";
            SDL_CloseGamepad(gamepad);
            SDL_DestroyRenderer(renderer);
            SDL_DestroyWindow(window);
            SDL_Quit();
            return -1;
        }

        std::uniform_int_distribution<int> pick(0, static_cast<int>(candidates.size()) - 1);
        int chosen = candidates[pick(rng)];
        ordenados.push_back(std::move(buckets[chosen].back()));
        buckets[chosen].pop_back();
        remaining[chosen]--;
        prevColor = chosen;
    }

    ensayos = std::move(ordenados);

    int aciertosGo = 0, fallosGo = 0, aciertosNoGo = 0, fallosNoGo = 0;
    std::vector<int> tiemposRespuesta;

    const float centerX = WINDOW_WIDTH / 2.0f;
    const float centerY = WINDOW_HEIGHT / 2.0f;

    clearWithColor(renderer, BLACK);
    drawFilledCircle(renderer, centerX, centerY, FIX_RADIUS, WHITE);
    SDL_RenderPresent(renderer);
    if (!sleepWithEvents(running, FIX_MS)) {
        SDL_CloseGamepad(gamepad);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    }

    for (size_t i = 0; i < ensayos.size(); ++i) {
        if (!running) break;
        if (!SDL_GamepadConnected(gamepad)) {
            std::cout << "WARNING: Mando desconectado. Saliendo.\n";
            SDL_CloseGamepad(gamepad);
            SDL_DestroyRenderer(renderer);
            SDL_DestroyWindow(window);
            SDL_Quit();
            return -1;
        }

        const Ensayo& e = ensayos[i];

        clearWithColor(renderer, BLACK);
        drawFilledCircle(renderer, centerX, centerY, CIRCLE_RADIUS, e.color);
        SDL_RenderPresent(renderer);

        std::string estimuloTxt;
        if (e.tipo == "Go") {
            estimuloTxt = (e.lado == "izquierda") ? "ROJO (LT)" : "VERDE (RT)";
        } else {
            estimuloTxt = "AMARILLO (NoGo)";
        }
        std::cout << "\nEnsayo " << (i + 1) << "/" << ensayos.size()
                  << " - Estimulo: " << estimuloTxt << "\n";

        const Uint64 start = SDL_GetTicks();
        bool respondido = false;
        int tiempoResp = 0;
        TriggerState prev = readTriggers(gamepad, calib, TRIGGER_THRESHOLD);

        while (running && (SDL_GetTicks() - start) < static_cast<Uint64>(TRIAL_MS)) {
            if (!pumpEvents(running)) break;
            if (!SDL_GamepadConnected(gamepad)) {
                std::cout << "WARNING: Mando desconectado. Saliendo.\n";
                SDL_CloseGamepad(gamepad);
                SDL_DestroyRenderer(renderer);
                SDL_DestroyWindow(window);
                SDL_Quit();
                return -1;
            }

            TriggerState current = readTriggers(gamepad, calib, TRIGGER_THRESHOLD);
            const bool ltNew = current.lt && !prev.lt;
            const bool rtNew = current.rt && !prev.rt;
            prev = current;

            if ((ltNew || rtNew) && !respondido) {
                respondido = true;
                tiempoResp = static_cast<int>(SDL_GetTicks() - start);

                std::string respuestaTxt;
                bool respuestaCorrecta = false;

                if (ltNew && rtNew) {
                    respuestaTxt = "LT+RT";
                    if (e.tipo == "Go") fallosGo++;
                    else fallosNoGo++;
                } else if (ltNew) {
                    respuestaTxt = "LT";
                    if (e.tipo == "Go" && e.lado == "izquierda") {
                        respuestaCorrecta = true;
                        aciertosGo++;
                        tiemposRespuesta.push_back(tiempoResp);
                    } else {
                        if (e.tipo == "Go") fallosGo++;
                        else fallosNoGo++;
                    }
                } else if (rtNew) {
                    respuestaTxt = "RT";
                    if (e.tipo == "Go" && e.lado == "derecha") {
                        respuestaCorrecta = true;
                        aciertosGo++;
                        tiemposRespuesta.push_back(tiempoResp);
                    } else {
                        if (e.tipo == "Go") fallosGo++;
                        else fallosNoGo++;
                    }
                }

                std::cout << "Respuesta: " << respuestaTxt
                          << " en " << tiempoResp << " ms -> "
                          << (respuestaCorrecta ? "CORRECTO" : "INCORRECTO") << "\n";
            }

            SDL_Delay(1);
        }

        if (!respondido) {
            const bool correcta = (e.tipo == "NoGo");
            if (e.tipo == "Go") fallosGo++;
            else aciertosNoGo++;
            std::cout << "Respuesta: ninguna -> " << (correcta ? "CORRECTO" : "INCORRECTO") << "\n";
        }

        if (!sleepWithEvents(running, ITI_MS)) break;
    }

    clearWithColor(renderer, BLACK);
    SDL_RenderPresent(renderer);
    std::cout << "La tarea ha concluido. Gracias por tu participacion.\n";
    sleepWithEvents(running, 3000);

    std::cout << "\n--- RESULTADOS ---\n";
    std::cout << "Aciertos Go (gatillo correcto): " << aciertosGo << "\n";
    std::cout << "Fallos Go: " << fallosGo << "\n";
    std::cout << "Aciertos No-Go (no presiono): " << aciertosNoGo << "\n";
    std::cout << "Fallos No-Go (presiono en amarillo): " << fallosNoGo << "\n";
    if (!tiemposRespuesta.empty()) {
        int suma = 0;
        for (int t : tiemposRespuesta) suma += t;
        std::cout << "Tiempo medio reaccion (ms): "
                  << (suma / static_cast<int>(tiemposRespuesta.size())) << "\n";
    }

    SDL_CloseGamepad(gamepad);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
