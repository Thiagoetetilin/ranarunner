// Rana Runner
// Hecho con raylib (C++17).
//
// Controles:
//   ESPACIO / FLECHA ARRIBA / W : saltar
//   FLECHA ABAJO / S            : agacharse (en el aire, caer mas rapido)
//   ESPACIO / ENTER / R         : reiniciar tras perder
//
// Obstaculos (depredadores):
//   Serpiente -> saltar
//   Garza     -> saltar alto (es la mas alta)
//   Halcon    -> agacharse si vuela bajo, o correr por debajo si vuela alto

#include "raylib.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <vector>

namespace {

constexpr int   SCREEN_W    = 900;
constexpr int   SCREEN_H    = 450;
constexpr float GROUND_Y    = 360.0f;
constexpr float FROG_X      = 110.0f;
constexpr float GRAVITY     = 2200.0f;
constexpr float JUMP_V      = 800.0f;
constexpr float START_SPEED = 380.0f;
constexpr float MAX_SPEED   = 900.0f;

constexpr float FROG_HIT_W        = 32.0f;
constexpr float FROG_HIT_H_STAND  = 40.0f;
constexpr float FROG_HIT_H_DUCK   = 26.0f;

enum class Kind { Snake, Heron, Hawk };

struct Obstacle {
    Kind  kind;
    float x, y, w, h;
};

struct Deco {
    float x;
    float size;
};

struct World {
    std::vector<Deco> reeds, pads, tufts, stars;
};

struct Game {
    float frogY     = GROUND_Y;
    float vy        = 0.0f;
    bool  onGround  = true;
    bool  ducking   = false;
    bool  dead      = false;
    float speed     = START_SPEED;
    float elapsed   = 0.0f;
    float score     = 0.0f;
    float distSince = 0.0f;
    float nextGap   = 600.0f;
    std::vector<Obstacle> obs;
};


Color Mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return Color{
        (unsigned char)(a.r + (b.r - a.r) * t),
        (unsigned char)(a.g + (b.g - a.g) * t),
        (unsigned char)(a.b + (b.b - a.b) * t),
        255};
}

void Tri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    DrawTriangle(a, b, c, col);
    DrawTriangle(a, c, b, col);
}

int LoadHighScore() {
    int hi = 0;
    if (FILE* f = std::fopen("highscore.txt", "r")) {
        if (std::fscanf(f, "%d", &hi) != 1) hi = 0;
        std::fclose(f);
    }
    return hi;
}

void SaveHighScore(int hi) {
    if (FILE* f = std::fopen("highscore.txt", "w")) {
        std::fprintf(f, "%d\n", hi);
        std::fclose(f);
    }
}

void ResetGame(Game& g) {
    g = Game{};
}


void InitWorld(World& w) {
    for (int i = 0; i < 12; ++i)
        w.reeds.push_back({(float)(i * 80 + GetRandomValue(0, 40)), (float)GetRandomValue(50, 90)});
    for (int i = 0; i < 6; ++i)
        w.pads.push_back({(float)(i * 160 + GetRandomValue(0, 60)), (float)GetRandomValue(14, 24)});
    for (int i = 0; i < 22; ++i)
        w.tufts.push_back({(float)(i * 45 + GetRandomValue(0, 30)), 0.0f});
    for (int i = 0; i < 40; ++i)
        w.stars.push_back({(float)GetRandomValue(0, SCREEN_W), (float)GetRandomValue(10, 250)});
}

void ScrollDecos(std::vector<Deco>& v, float dx) {
    for (auto& d : v) {
        d.x -= dx;
        if (d.x < -40.0f) d.x += SCREEN_W + 80 + GetRandomValue(0, 60);
    }
}

void DrawBackground(const World& w, float day) {
    // Cielo
    Color top = Mix(Color{15, 20, 50, 255}, Color{135, 206, 235, 255}, day);
    Color bot = Mix(Color{40, 55, 90, 255}, Color{200, 235, 220, 255}, day);
    DrawRectangleGradientV(0, 0, SCREEN_W, (int)GROUND_Y, top, bot);

    // Estrellas de noche
    if (day < 0.5f) {
        unsigned char a = (unsigned char)((0.5f - day) * 2.0f * 255.0f);
        for (const auto& s : w.stars)
            DrawCircleV({s.x, s.size}, 1.5f, Color{255, 255, 255, a});
    }

    // Sol / luna
    DrawCircle(760, 70, 30, Mix(Color{225, 230, 250, 255}, Color{255, 236, 120, 255}, day));

    // Colinas lejanas
    Color hill1 = Mix(Color{20, 45, 40, 255}, Color{102, 160, 110, 255}, day);
    Color hill2 = Mix(Color{25, 55, 45, 255}, Color{128, 185, 125, 255}, day);
    DrawEllipse(200, (int)GROUND_Y - 10, 280, 95, hill1);
    DrawEllipse(660, (int)GROUND_Y - 10, 320, 70, hill2);

    // Charca (franja de agua)
    Color water = Mix(Color{20, 50, 80, 255}, Color{66, 165, 200, 255}, day);
    DrawRectangle(0, (int)GROUND_Y - 28, SCREEN_W, 28, water);

    // Nenufares
    Color pad = Mix(Color{20, 80, 40, 255}, Color{60, 160, 70, 255}, day);
    for (const auto& p : w.pads)
        DrawEllipse((int)p.x, (int)GROUND_Y - 14, p.size, p.size * 0.35f, pad);

    // Juncos
    Color reed  = Mix(Color{25, 70, 40, 255}, Color{70, 140, 60, 255}, day);
    Color cattail = Mix(Color{50, 30, 20, 255}, Color{110, 70, 40, 255}, day);
    for (const auto& r : w.reeds) {
        DrawLineEx({r.x, GROUND_Y - 10}, {r.x + 3, GROUND_Y - 10 - r.size}, 2.5f, reed);
        DrawEllipse((int)r.x + 3, (int)(GROUND_Y - 10 - r.size), 3.5f, 9.0f, cattail);
    }

    // Suelo de barro + pasto
    Color soil  = Mix(Color{40, 28, 20, 255}, Color{121, 85, 60, 255}, day);
    Color grass = Mix(Color{30, 90, 40, 255}, Color{76, 160, 60, 255}, day);
    DrawRectangle(0, (int)GROUND_Y, SCREEN_W, SCREEN_H - (int)GROUND_Y, soil);
    DrawRectangle(0, (int)GROUND_Y, SCREEN_W, 8, grass);
    for (const auto& t : w.tufts) {
        DrawLineEx({t.x, GROUND_Y}, {t.x - 3, GROUND_Y - 8}, 2.0f, grass);
        DrawLineEx({t.x, GROUND_Y}, {t.x + 3, GROUND_Y - 8}, 2.0f, grass);
    }
}

// ---------- personajes ----------

void DrawFrog(float y, bool duck, bool air, float t, bool dead) {
    const Color green{76, 175, 80, 255};
    const Color dark{46, 125, 50, 255};
    const Color belly{215, 235, 170, 255};

    float bh    = duck ? 11.0f : 18.0f;
    float cx    = FROG_X + 22.0f;
    float cy    = y - bh - 4.0f;
    float swing = air ? 0.0f : std::sin(t * 18.0f) * 3.0f;

    // Patas
    if (air) {
        DrawLineEx({cx - 8, cy + 4}, {cx - 30, cy + 10}, 6.0f, dark);
        DrawLineEx({cx + 10, cy + 6}, {cx + 28, cy + 12}, 4.0f, dark);
    } else {
        DrawEllipse((int)(cx - 12), (int)(y - 6), 13.0f, 6.0f, dark);
        DrawEllipse((int)(cx + 14 + swing * 0.5f), (int)(y - 3), 7.0f, 3.0f, dark);
    }

    // Cuerpo y panza
    DrawEllipse((int)cx, (int)cy, 24.0f, bh, green);
    DrawEllipse((int)cx + 2, (int)(cy + bh * 0.4f), 16.0f, bh * 0.55f, belly);

    // Ojo
    float ex = cx + 12.0f, ey = cy - bh + 2.0f;
    DrawCircleV({ex, ey}, 7.0f, green);
    DrawCircleV({ex + 1, ey}, 5.0f, WHITE);
    if (dead) {
        DrawLineEx({ex - 2, ey - 3}, {ex + 5, ey + 3}, 2.0f, BLACK);
        DrawLineEx({ex - 2, ey + 3}, {ex + 5, ey - 3}, 2.0f, BLACK);
    } else {
        DrawCircleV({ex + 2, ey}, 2.5f, BLACK);
    }

    // Boca
    DrawLineEx({cx + 10, cy + 2}, {cx + 24, cy + 3}, 1.5f, dark);
}

void DrawSnake(const Obstacle& o, float t) {
    const Color body{107, 142, 35, 255};
    const Color light{154, 190, 70, 255};
    float headY = o.y + o.h * 0.5f;
    for (int i = 6; i >= 0; --i) {
        float r  = std::max(3.0f, 10.0f - i * 0.9f);
        float px = o.x + 12.0f + i * 9.0f;
        float py = o.y + o.h - r - 1.0f + std::sin(t * 10.0f + i * 0.9f) * 1.5f;
        if (i == 0) headY = py;
        DrawCircleV({px, py}, r, (i % 2) ? body : light);
    }
    DrawCircleV({o.x + 9, headY - 3}, 2.5f, BLACK);
    if (std::fmod(t, 0.6f) < 0.15f)
        DrawLineEx({o.x + 2, headY + 3}, {o.x - 8, headY + 3}, 2.0f, RED);
}

void DrawHeron(const Obstacle& o, float t) {
    const Color grey{120, 144, 156, 255};
    const Color dark{69, 90, 100, 255};
    const Color leg{255, 167, 38, 255};
    const Color beak{255, 213, 79, 255};
    float sw = std::sin(t * 8.0f) * 4.0f;

    DrawLineEx({o.x + 18, o.y + 62}, {o.x + 14 + sw, o.y + o.h}, 3.0f, leg);
    DrawLineEx({o.x + 24, o.y + 62}, {o.x + 26 - sw, o.y + o.h}, 3.0f, leg);
    DrawEllipse((int)(o.x + 24), (int)(o.y + 52), 20.0f, 13.0f, grey);
    DrawEllipse((int)(o.x + 38), (int)(o.y + 50), 8.0f, 5.0f, dark);
    DrawLineEx({o.x + 10, o.y + 48}, {o.x + 14, o.y + 30}, 5.0f, grey);
    DrawLineEx({o.x + 14, o.y + 30}, {o.x + 8, o.y + 12}, 5.0f, grey);
    DrawCircleV({o.x + 8, o.y + 10}, 6.0f, grey);
    DrawCircleV({o.x + 6, o.y + 9}, 1.5f, BLACK);
    Tri({o.x - 14, o.y + 12}, {o.x + 4, o.y + 7}, {o.x + 4, o.y + 15}, beak);
}

void DrawHawk(const Obstacle& o, float t) {
    const Color body{121, 85, 72, 255};
    const Color wing{93, 64, 55, 255};
    const Color beak{255, 213, 79, 255};
    float cx = o.x + 30.0f, cy = o.y + o.h * 0.5f;
    float tipY = cy - 6.0f + std::sin(t * 14.0f) * 24.0f;

    Tri({cx - 8, cy}, {cx + 14, cy}, {cx + 4, tipY}, wing);
    Tri({cx + 18, cy}, {cx + 40, cy - 5}, {cx + 40, cy + 5}, wing);
    DrawEllipse((int)cx, (int)cy, 22.0f, 9.0f, body);
    DrawCircleV({o.x + 9, cy - 1}, 7.0f, body);
    Tri({o.x - 8, cy}, {o.x + 3, cy - 4}, {o.x + 3, cy + 3}, beak);
    DrawCircleV({o.x + 8, cy - 3}, 1.5f, BLACK);
}

void DrawObstacle(const Obstacle& o, float t) {
    switch (o.kind) {
        case Kind::Snake: DrawSnake(o, t); break;
        case Kind::Heron: DrawHeron(o, t); break;
        case Kind::Hawk:  DrawHawk(o, t);  break;
    }
}


void SpawnObstacle(Game& g) {
    int r = GetRandomValue(0, 99);
    Obstacle o{};
    Kind kind;
    if (g.score < 250.0f) kind = (r < 60) ? Kind::Snake : Kind::Heron;
    else if (r < 35)      kind = Kind::Snake;
    else if (r < 65)      kind = Kind::Heron;
    else                  kind = Kind::Hawk;

    o.kind = kind;
    o.x = SCREEN_W + 20.0f;
    switch (kind) {
        case Kind::Snake:
            o.w = 70; o.h = 22; o.y = GROUND_Y - o.h;
            break;
        case Kind::Heron:
            o.w = 40; o.h = 100; o.y = GROUND_Y - o.h;
            break;
        case Kind::Hawk: {
            o.w = 56; o.h = 26;
            bool low = GetRandomValue(0, 99) < 60;
            // bajo: hay que agacharse. alto: se pasa corriendo por debajo.
            o.y = low ? GROUND_Y - 30.0f - o.h : GROUND_Y - 70.0f - o.h;
            break;
        }
    }
    g.obs.push_back(o);
}

bool Collides(const Game& g) {
    float hbH = g.ducking ? FROG_HIT_H_DUCK : FROG_HIT_H_STAND;
    Rectangle frog{FROG_X + 6.0f, g.frogY - hbH, FROG_HIT_W, hbH};
    for (const auto& o : g.obs) {
        Rectangle r{o.x + 4.0f, o.y + 2.0f, o.w - 8.0f, o.h - 4.0f};
        if (CheckCollisionRecs(frog, r)) return true;
    }
    return false;
}

void UpdateGame(Game& g, World& w, float dt, bool jumpPressed, bool duckHeld) {
    g.elapsed += dt;
    g.speed = std::min(MAX_SPEED, START_SPEED + g.elapsed * 7.0f);

    // Salto y fisica
    if (g.onGround && jumpPressed) {
        g.vy = -JUMP_V;
        g.onGround = false;
    }
    if (!g.onGround) {
        float gr = GRAVITY * (duckHeld ? 1.8f : 1.0f);
        g.vy += gr * dt;
        g.frogY += g.vy * dt;
        if (g.frogY >= GROUND_Y) {
            g.frogY = GROUND_Y;
            g.vy = 0.0f;
            g.onGround = true;
        }
    }
    g.ducking = g.onGround && duckHeld;

    // Puntaje
    g.score += g.speed * dt * 0.04f;

    // Aparicion de obstaculos
    g.distSince += g.speed * dt;
    if (g.distSince >= g.nextGap) {
        SpawnObstacle(g);
        g.distSince = 0.0f;
        float minGap = 0.8f * g.speed + 120.0f;
        g.nextGap = minGap + (float)GetRandomValue(0, 300);
    }

    // Mover obstaculos (los halcones vuelan un poco mas rapido)
    for (auto& o : g.obs) {
        float extra = (o.kind == Kind::Hawk) ? 60.0f : 0.0f;
        o.x -= (g.speed + extra) * dt;
    }
    g.obs.erase(std::remove_if(g.obs.begin(), g.obs.end(),
                               [](const Obstacle& o) { return o.x + o.w < -20.0f; }),
                g.obs.end());

    // Parallax
    ScrollDecos(w.reeds, g.speed * 0.30f * dt);
    ScrollDecos(w.pads,  g.speed * 0.50f * dt);
    ScrollDecos(w.tufts, g.speed * 1.00f * dt);

    if (Collides(g)) g.dead = true;
}

void DrawCentered(const char* text, int y, int size, Color c) {
    int wdt = MeasureText(text, size);
    DrawText(text, (SCREEN_W - wdt) / 2, y, size, c);
}

}  // namespace

int main() {
    InitWindow(SCREEN_W, SCREEN_H, "Rana Runner");
    SetTargetFPS(60);
    SetRandomSeed((unsigned int)std::time(nullptr));

    World world;
    InitWorld(world);
    Game game;
    int highScore = LoadHighScore();

    while (!WindowShouldClose()) {
        float dt = std::min(GetFrameTime(), 0.033f);
        float t  = (float)GetTime();

        bool jumpPressed = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
        bool duckHeld    = IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S);

        if (!game.dead) {
            UpdateGame(game, world, dt, jumpPressed, duckHeld);
            if (game.dead) {
                int s = (int)game.score;
                if (s > highScore) {
                    highScore = s;
                    SaveHighScore(highScore);
                }
            }
        } else if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R)) {
            ResetGame(game);
        }

        // Ciclo dia/noche segun el puntaje
        float day = 0.5f + 0.5f * std::cos(game.score / 100.0f);

        BeginDrawing();
        ClearBackground(BLACK);
        DrawBackground(world, day);

        for (const auto& o : game.obs) DrawObstacle(o, t);
        DrawFrog(game.frogY, game.ducking, !game.onGround, t, game.dead);

        // HUD
        char buf[64];
        std::snprintf(buf, sizeof(buf), "HI %05d   %05d", highScore, (int)game.score);
        Color hud = day > 0.5f ? Color{40, 50, 40, 255} : Color{230, 235, 245, 255};
        DrawText(buf, SCREEN_W - MeasureText(buf, 22) - 20, 16, 22, hud);

        if (!game.dead && game.elapsed < 4.0f)
            DrawCentered("ESPACIO / ARRIBA: saltar    ABAJO: agacharse", 30, 20, hud);

        if (game.dead) {
            DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.45f));
            DrawCentered("GAME OVER", 150, 56, WHITE);
            DrawCentered("Apreta ESPACIO para reiniciar", 225, 24, RAYWHITE);
        }
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
