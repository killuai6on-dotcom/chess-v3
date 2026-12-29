// Шахматы для Nintendo Switch (homebrew). Игра с другом и с ботом, профиль, рейтинг, обучение.
#include <SDL.h>
#include <SDL_ttf.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unordered_map>
#include <vector>
#ifdef __SWITCH__
#include <switch.h>
#endif
#include "chess.hpp"
#include "bot.hpp"
#include "lessons.hpp"

namespace ch = chess;

static const int SW = 1280, SH = 720;

// ---------------------------------------------------------------- цвета и темы
struct RGBA { Uint8 r, g, b, a; };
static RGBA withA(RGBA c, Uint8 a) { c.a = a; return c; }

struct UiTheme {
    const char* name;
    RGBA bg, panel, panel2, text, dim, accent, light, dark, wFill, wLine, bFill, bLine;
};

static const UiTheme THEMES[] = {
    {"Классика", {38, 34, 30, 255}, {54, 48, 42, 255}, {72, 64, 56, 255}, {240, 232, 220, 255}, {165, 154, 140, 255},
     {218, 165, 32, 255}, {240, 217, 181, 255}, {181, 136, 99, 255}, {252, 250, 245, 255}, {40, 30, 20, 255},
     {36, 31, 28, 255}, {214, 198, 176, 255}},
    {"Изумруд", {33, 37, 32, 255}, {46, 52, 44, 255}, {64, 72, 60, 255}, {236, 240, 230, 255}, {150, 162, 145, 255},
     {129, 182, 76, 255}, {238, 238, 210, 255}, {118, 150, 86, 255}, {252, 252, 250, 255}, {30, 40, 25, 255},
     {34, 38, 33, 255}, {200, 215, 190, 255}},
    {"Ночь", {16, 20, 30, 255}, {26, 32, 46, 255}, {42, 50, 70, 255}, {225, 232, 245, 255}, {130, 142, 165, 255},
     {96, 150, 255, 255}, {173, 189, 214, 255}, {86, 106, 142, 255}, {250, 252, 255, 255}, {15, 20, 35, 255},
     {20, 24, 36, 255}, {170, 190, 225, 255}},
    {"Минимал", {244, 244, 246, 255}, {255, 255, 255, 255}, {226, 226, 231, 255}, {30, 30, 34, 255}, {120, 120, 128, 255},
     {40, 40, 44, 255}, {236, 236, 238, 255}, {166, 168, 178, 255}, {255, 255, 255, 255}, {30, 30, 34, 255},
     {42, 42, 46, 255}, {205, 205, 210, 255}},
    {"Закат", {36, 24, 34, 255}, {52, 36, 50, 255}, {74, 52, 70, 255}, {250, 235, 235, 255}, {178, 148, 163, 255},
     {255, 140, 105, 255}, {250, 222, 200, 255}, {196, 120, 120, 255}, {255, 252, 248, 255}, {60, 25, 35, 255},
     {52, 28, 40, 255}, {240, 200, 190, 255}},
};
static const int NTHEMES = sizeof(THEMES) / sizeof(THEMES[0]);
static int themeIdx = 0;
static bool autoFlip = false;
static const UiTheme& TH() { return THEMES[themeIdx]; }

static RGBA onColor(RGBA bg) {
    int lum = (bg.r * 299 + bg.g * 587 + bg.b * 114) / 1000;
    return lum > 140 ? RGBA{25, 25, 28, 255} : RGBA{250, 250, 250, 255};
}

// ---------------------------------------------------------------- SDL и рисование
static SDL_Window* win = nullptr;
static SDL_Renderer* ren = nullptr;
static std::string assetDir;

static void setc(RGBA c) { SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a); }
static void fillRect(int x, int y, int w, int h, RGBA c) {
    setc(c);
    SDL_Rect r = {x, y, w, h};
    SDL_RenderFillRect(ren, &r);
}
static void fillRR(int x, int y, int w, int h, int rad, RGBA c) {
    setc(c);
    if (rad * 2 > h) rad = h / 2;
    if (rad * 2 > w) rad = w / 2;
    for (int i = 0; i < rad; i++) {
        float dy = rad - i - 0.5f;
        int inset = rad - (int)std::floor(std::sqrt((float)rad * rad - dy * dy) + 0.5f);
        SDL_RenderDrawLine(ren, x + inset, y + i, x + w - 1 - inset, y + i);
        SDL_RenderDrawLine(ren, x + inset, y + h - 1 - i, x + w - 1 - inset, y + h - 1 - i);
    }
    SDL_Rect m = {x, y + rad, w, h - 2 * rad};
    SDL_RenderFillRect(ren, &m);
}
static void fillCircle(int cx, int cy, int r, RGBA c) {
    setc(c);
    for (int dy = -r; dy <= r; dy++) {
        int half = (int)std::sqrt((float)(r * r - dy * dy));
        SDL_RenderDrawLine(ren, cx - half, cy + dy, cx + half, cy + dy);
    }
}
static void ringCircle(int cx, int cy, int r, int t, RGBA c) {
    setc(c);
    int ri = r - t;
    for (int dy = -r; dy <= r; dy++) {
        int ho = (int)std::sqrt((float)(r * r - dy * dy));
        if (std::abs(dy) >= ri) {
            SDL_RenderDrawLine(ren, cx - ho, cy + dy, cx + ho, cy + dy);
        } else {
            int hi = (int)std::sqrt((float)(ri * ri - dy * dy));
            SDL_RenderDrawLine(ren, cx - ho, cy + dy, cx - hi, cy + dy);
            SDL_RenderDrawLine(ren, cx + hi, cy + dy, cx + ho, cy + dy);
        }
    }
}
static void frameRect(int x, int y, int w, int h, int t, RGBA c) {
    fillRect(x, y, w, t, c);
    fillRect(x, y + h - t, w, t, c);
    fillRect(x, y, t, h, c);
    fillRect(x + w - t, y, t, h, c);
}

// ---------------------------------------------------------------- текст
static std::unordered_map<int, TTF_Font*> fonts;
static TTF_Font* getFont(int size) {
    auto it = fonts.find(size);
    if (it != fonts.end()) return it->second;
    TTF_Font* f = TTF_OpenFont((assetDir + "DejaVuSans.ttf").c_str(), size);
    fonts[size] = f;
    return f;
}
struct TexInfo { SDL_Texture* t; int w, h; };
static std::unordered_map<std::string, TexInfo> textCache;
static TexInfo textTex(const std::string& s, int size, RGBA c) {
    char key[32];
    snprintf(key, sizeof key, "%d|%02x%02x%02x|", size, c.r, c.g, c.b);
    std::string k = std::string(key) + s;
    auto it = textCache.find(k);
    if (it != textCache.end()) return it->second;
    if (textCache.size() > 500) {
        for (auto& e : textCache) SDL_DestroyTexture(e.second.t);
        textCache.clear();
    }
    TexInfo ti = {nullptr, 0, 0};
    TTF_Font* f = getFont(size);
    if (f && !s.empty()) {
        SDL_Color sc = {c.r, c.g, c.b, 255};
        SDL_Surface* surf = TTF_RenderUTF8_Blended(f, s.c_str(), sc);
        if (surf) {
            ti.t = SDL_CreateTextureFromSurface(ren, surf);
            ti.w = surf->w;
            ti.h = surf->h;
            SDL_FreeSurface(surf);
        }
    }
    textCache[k] = ti;
    return ti;
}
// align: 0 - слева, 1 - по центру, 2 - справа; y - вертикальный центр
static int drawText(const std::string& s, int size, RGBA c, int x, int y, int align = 0) {
    TexInfo ti = textTex(s, size, c);
    if (!ti.t) return 0;
    int dx = align == 1 ? x - ti.w / 2 : (align == 2 ? x - ti.w : x);
    SDL_Rect d = {dx, y - ti.h / 2, ti.w, ti.h};
    SDL_SetTextureAlphaMod(ti.t, c.a);
    SDL_RenderCopy(ren, ti.t, nullptr, &d);
    return ti.w;
}

// ---------------------------------------------------------------- фигуры и аватар
static SDL_Texture* pieceTex[2][7];
static SDL_Texture* avatarTex = nullptr;

static void freePieces() {
    for (int c = 0; c < 2; c++)
        for (int t = 0; t < 7; t++)
            if (pieceTex[c][t]) { SDL_DestroyTexture(pieceTex[c][t]); pieceTex[c][t] = nullptr; }
}
static SDL_Texture* makePiece(Uint16 glyph, RGBA fill, RGBA line) {
    TTF_Font* f = getFont(66);
    if (!f) return nullptr;
    SDL_Color sf = {fill.r, fill.g, fill.b, 255}, sl = {line.r, line.g, line.b, 255};
    SDL_Surface* o = TTF_RenderGlyph_Blended(f, glyph, sl);
    SDL_Surface* i = TTF_RenderGlyph_Blended(f, glyph, sf);
    if (!o || !i) { if (o) SDL_FreeSurface(o); if (i) SDL_FreeSurface(i); return nullptr; }
    int pad = 4;
    SDL_Surface* d = SDL_CreateRGBSurfaceWithFormat(0, o->w + 2 * pad, o->h + 2 * pad, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_FillRect(d, nullptr, 0);
    SDL_SetSurfaceBlendMode(o, SDL_BLENDMODE_BLEND);
    SDL_SetSurfaceBlendMode(i, SDL_BLENDMODE_BLEND);
    for (int k = 0; k < 16; k++) {
        float a = k * 3.14159265f / 8.0f;
        SDL_Rect r = {pad + (int)std::lround(std::cos(a) * 2.6f), pad + (int)std::lround(std::sin(a) * 2.6f), 0, 0};
        SDL_BlitSurface(o, nullptr, d, &r);
    }
    SDL_Rect r = {pad, pad, 0, 0};
    SDL_BlitSurface(i, nullptr, d, &r);
    SDL_Texture* t = SDL_CreateTextureFromSurface(ren, d);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_FreeSurface(o);
    SDL_FreeSurface(i);
    SDL_FreeSurface(d);
    return t;
}
static void buildPieces() {
    freePieces();
    const Uint16 glyph[7] = {0, 0x265F, 0x265E, 0x265D, 0x265C, 0x265B, 0x265A};
    for (int t = 1; t <= 6; t++) {
        pieceTex[0][t] = makePiece(glyph[t], TH().wFill, TH().wLine);
        pieceTex[1][t] = makePiece(glyph[t], TH().bFill, TH().bLine);
    }
}
static void drawPiece(int piece, int cx, int cy, int scalePct = 100) {
    if (!piece) return;
    SDL_Texture* t = pieceTex[piece > 0 ? 0 : 1][std::abs(piece)];
    if (!t) return;
    int w, h;
    SDL_QueryTexture(t, nullptr, nullptr, &w, &h);
    w = w * scalePct / 100;
    h = h * scalePct / 100;
    SDL_Rect d = {cx - w / 2, cy - h / 2, w, h};
    SDL_RenderCopy(ren, t, nullptr, &d);
}
static void loadAvatar() {
    SDL_Surface* s = SDL_LoadBMP((assetDir + "avatar.bmp").c_str());
    if (!s) return;
    SDL_Surface* a = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(s);
    if (!a) return;
    SDL_LockSurface(a);
    float r = a->w / 2.0f;
    for (int y = 0; y < a->h; y++) {
        Uint32* row = (Uint32*)((Uint8*)a->pixels + y * a->pitch);
        for (int x = 0; x < a->w; x++) {
            float dx = x + 0.5f - r, dy = y + 0.5f - r;
            float dist = std::sqrt(dx * dx + dy * dy);
            float al = std::min(1.0f, std::max(0.0f, r - dist));
            Uint32 px = row[x];
            Uint32 alpha = (Uint32)(al * 255.0f);
            row[x] = (px & 0x00FFFFFF) | (alpha << 24);
        }
    }
    SDL_UnlockSurface(a);
    avatarTex = SDL_CreateTextureFromSurface(ren, a);
    SDL_SetTextureBlendMode(avatarTex, SDL_BLENDMODE_BLEND);
    SDL_FreeSurface(a);
}
static void drawAvatar(int cx, int cy, int size) {
    fillCircle(cx, cy, size / 2 + 5, TH().accent);
    if (avatarTex) {
        SDL_Rect d = {cx - size / 2, cy - size / 2, size, size};
        SDL_RenderCopy(ren, avatarTex, nullptr, &d);
    } else {
        fillCircle(cx, cy, size / 2, TH().panel2);
    }
}

// ---------------------------------------------------------------- настройки
static std::string settingsPath() {
#ifdef __SWITCH__
    return "sdmc:/switch/chess/settings.ini";
#else
    return "settings.ini";
#endif
}
static void saveSettings() {
#ifdef __SWITCH__
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/chess", 0777);
#endif
    FILE* f = fopen(settingsPath().c_str(), "w");
    if (!f) return;
    fprintf(f, "theme=%d\nautoflip=%d\n", themeIdx, autoFlip ? 1 : 0);
    fclose(f);
}
static void loadSettings() {
    FILE* f = fopen(settingsPath().c_str(), "r");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof line, f)) {
        int v;
        if (sscanf(line, "theme=%d", &v) == 1 && v >= 0 && v < NTHEMES) themeIdx = v;
        if (sscanf(line, "autoflip=%d", &v) == 1) autoFlip = v != 0;
    }
    fclose(f);
}

// ---------------------------------------------------------------- кнопки и экраны
struct UiBtn {
    SDL_Rect r;
    std::string label, sub;
    int id;
    bool enabled = true;
    int piece = 0; // если нужно нарисовать фигуру
    bool selected = false;
};

enum class UiScreen { Main, FriendTime, Themes, Game, BotSetup, Learn, Profile, Lesson };
enum UiDlg { D_NONE = 0, D_RESIGN, D_DRAW, D_MENU, D_RESULT, D_PROMO };

enum BtnId {
    B_BOT = 1, B_FRIEND, B_LEARN, B_PROFILE, B_THEMES, B_EXIT,
    B_FREE = 100, B_T10, B_T5, B_T1, B_BACK_MAIN,
    B_THEME0 = 200, B_THEME_BACK = 299,
    B_UNDO = 300, B_FLIP, B_DRAWOFFER, B_RESIGN, B_AUTOFLIP, B_TOMENU,
    B_YES = 400, B_NO, B_REMATCH, B_VIEW,
    B_LEVEL0 = 600, B_COLOR = 610, B_TIME, B_START,
    B_LESSON0 = 700, B_HINT = 800, B_RESTART, B_NEXT, B_LESSONS,
    B_PROMO0 = 500 // +тип фигуры
};

static UiScreen scr = UiScreen::Main;
static std::vector<UiBtn> btns;
static int focus = 0;
static bool padMode = false;
static bool running = true;

// игра
static ch::Game game;
static int timeSec = 0; // 0 - без времени
static double clk[2];
static bool flipped = false;
static int selSq = -1;
static std::vector<ch::Move> selMoves;
static int dlg = D_NONE;
static int promoFrom = -1, promoTo = -1;
static int cursorSq = 12;

// ---------------------------------------------------------------- профиль, бот, уроки
struct Profile { int rating = 800, best = 800, wins = 0, losses = 0, draws = 0, done = 0, level = 1; };
static Profile prof;
static std::string profilePath() {
    std::string p = settingsPath();
    return p.substr(0, p.size() - std::strlen("settings.ini")) + "profile.ini";
}
static void saveProfile() {
    saveSettings(); // создаёт папку
    FILE* f = fopen(profilePath().c_str(), "w");
    if (!f) return;
    fprintf(f, "%d %d %d %d %d %d %d\n", prof.rating, prof.best, prof.wins, prof.losses, prof.draws, prof.done, prof.level);
    fclose(f);
}
static void loadProfile() {
    FILE* f = fopen(profilePath().c_str(), "r");
    if (!f) return;
    Profile p;
    if (fscanf(f, "%d %d %d %d %d %d %d", &p.rating, &p.best, &p.wins, &p.losses, &p.draws, &p.done, &p.level) == 7 &&
        p.level >= 0 && p.level < bot::LEVELS) prof = p;
    fclose(f);
}

static bool vsBot = false, humanWhite = true, rated = false;
static int colorChoice = 0, timeChoice = 0; // цвет: белые/чёрные/случайно
static const int TIMES[4] = {0, 600, 300, 60};
static std::string note; // сообщение после партии или от бота
static Uint32 botAt = 0;

static int lessonIdx = 0, lessonStep = 0;
static std::vector<std::string> lineMoves, lineTexts;
static std::string coach;
static bool hint = false;
static Uint32 replyAt = 0;

static bool botTurn() {
    return scr == UiScreen::Game && vsBot && !game.over() && game.current().whiteToMove != humanWhite;
}
static void rateGame() {
    if (!rated || !game.over()) return;
    rated = false;
    double s = game.result() == ch::Result::Draw ? 0.5 : ((game.result() == ch::Result::WhiteWins) == humanWhite ? 1.0 : 0.0);
    double e = 1.0 / (1.0 + std::pow(10.0, (bot::RATING[prof.level] - prof.rating) / 400.0));
    int d = (int)std::lround(32 * (s - e));
    prof.rating = std::max(100, prof.rating + d);
    prof.best = std::max(prof.best, prof.rating);
    if (s == 1.0) prof.wins++; else if (s == 0.0) prof.losses++; else prof.draws++;
    note = std::string("Рейтинг: ") + std::to_string(prof.rating) + (d >= 0 ? " (+" : " (") + std::to_string(d) + ")";
    saveProfile();
}

static const int BX = 40, BY = 40, SQ = 80;
static const int PX = 720, PW = 520;

static SDL_Rect sqRect(int s) {
    int f = s & 7, r = s >> 3;
    int col = flipped ? 7 - f : f;
    int row = flipped ? r : 7 - r;
    return {BX + col * SQ, BY + row * SQ, SQ, SQ};
}
static int pointToSq(int x, int y) {
    if (x < BX || y < BY || x >= BX + 8 * SQ || y >= BY + 8 * SQ) return -1;
    int col = (x - BX) / SQ, row = (y - BY) / SQ;
    int f = flipped ? 7 - col : col;
    int r = flipped ? row : 7 - row;
    return r * 8 + f;
}

static void addBtn(int x, int y, int w, int h, const std::string& label, int id, bool en = true, const std::string& sub = "") {
    UiBtn b;
    b.r = {x, y, w, h};
    b.label = label;
    b.sub = sub;
    b.id = id;
    b.enabled = en;
    btns.push_back(b);
}

static bool canUndo() {
    if (vsBot && (game.moves().size() < (humanWhite ? 1u : 2u) || (game.over() && note.size()))) return false;
    return !game.moves().empty() && (!game.over() || game.reason() == ch::Reason::Checkmate);
}

static void rebuild() {
    btns.clear();
    focus = 0;
    if (dlg != D_NONE) {
        const int bx = 360, by = 300;
        if (dlg == D_PROMO) {
            for (int i = 0; i < 4; i++) {
                const int types[4] = {ch::QUEEN, ch::ROOK, ch::BISHOP, ch::KNIGHT};
                addBtn(BX + 110 + i * 105, BY + 270, 100, 100, "", B_PROMO0 + types[i]);
                btns.back().piece = types[i];
            }
        } else if (dlg == D_RESULT) {
            addBtn(350, by + 90, 180, 64, "Реванш", B_REMATCH);
            addBtn(550, by + 90, 180, 64, "Доска", B_VIEW);
            addBtn(750, by + 90, 180, 64, "В меню", B_TOMENU);
        } else {
            addBtn(bx + 60, by + 100, 200, 64, "Да", B_YES);
            addBtn(bx + 300, by + 100, 200, 64, "Нет", B_NO);
            focus = 1; // по умолчанию "Нет", чтобы не нажать случайно
        }
        return;
    }
    switch (scr) {
        case UiScreen::Main:
            addBtn(80, 180, 560, 68, "Игра с ботом", B_BOT, true, "5 уровней, на рейтинг");
            addBtn(80, 260, 560, 68, "Игра с другом", B_FRIEND, true, "на одной консоли");
            addBtn(80, 340, 560, 68, "Обучение", B_LEARN, true, "дебюты, гамбиты, тактика");
            addBtn(80, 420, 560, 68, "Профиль и рейтинг", B_PROFILE);
            addBtn(80, 500, 560, 68, "Темы оформления", B_THEMES);
            addBtn(80, 580, 560, 68, "Выход", B_EXIT);
            focus = 1;
            break;
        case UiScreen::FriendTime:
            addBtn(360, 190, 560, 68, "Играть без часов", B_FREE);
            addBtn(360, 340, 560, 68, "Блиц 10 минут", B_T10);
            addBtn(360, 420, 560, 68, "Блиц 5 минут", B_T5);
            addBtn(360, 500, 560, 68, "Блиц 1 минута", B_T1);
            addBtn(360, 610, 560, 60, "Назад", B_BACK_MAIN);
            break;
        case UiScreen::Themes:
            for (int i = 0; i < NTHEMES; i++) {
                addBtn(360, 150 + i * 80, 560, 68, THEMES[i].name, B_THEME0 + i);
                btns.back().selected = (i == themeIdx);
            }
            addBtn(360, 150 + NTHEMES * 80 + 10, 560, 60, "Назад", B_THEME_BACK);
            focus = themeIdx;
            break;
        case UiScreen::BotSetup: {
            for (int i = 0; i < bot::LEVELS; i++) {
                addBtn(360, 145 + i * 68, 560, 60, std::string(bot::NAMES[i]) + "  (" + std::to_string(bot::RATING[i]) + ")", B_LEVEL0 + i);
                btns.back().selected = i == prof.level;
            }
            const char* colors[3] = {"белые", "чёрные", "случайно"};
            const char* times[4] = {"без часов", "10 минут", "5 минут", "1 минута"};
            addBtn(360, 495, 275, 56, std::string("Цвет: ") + colors[colorChoice], B_COLOR);
            addBtn(645, 495, 275, 56, times[timeChoice], B_TIME);
            addBtn(360, 565, 560, 60, "Начать партию", B_START);
            addBtn(360, 635, 560, 56, "Назад", B_BACK_MAIN);
            focus = bot::LEVELS + 2;
            break;
        }
        case UiScreen::Learn:
            for (int i = 0; i < NLESSONS; i++)
                addBtn(i < 7 ? 80 : 660, 140 + (i < 7 ? i : i - 7) * 70, 540, 60,
                       std::string(prof.done & (1 << i) ? "✓ " : "") + LESSONS[i].name, B_LESSON0 + i);
            addBtn(360, 645, 560, 56, "Назад", B_BACK_MAIN);
            break;
        case UiScreen::Profile:
            addBtn(360, 610, 560, 60, "Назад", B_BACK_MAIN);
            break;
        case UiScreen::Lesson:
            addBtn(PX, 470, 254, 56, "Подсказка", B_HINT);
            addBtn(PX + 266, 470, 254, 56, "Сначала", B_RESTART);
            addBtn(PX, 540, PW, 56, "Следующий урок", B_NEXT);
            addBtn(PX, 610, PW, 56, "К списку уроков", B_LESSONS);
            break;
        case UiScreen::Game: {
            const int w = 254;
            addBtn(PX, 376, w, 46, "Ход назад", B_UNDO, canUndo());
            addBtn(PX + w + 12, 376, w, 46, "Повернуть", B_FLIP);
            addBtn(PX, 432, w, 46, "Ничья", B_DRAWOFFER, !game.over());
            addBtn(PX + w + 12, 432, w, 46, "Сдаться", B_RESIGN, !game.over());
            addBtn(PX, 488, PW, 46, std::string("Авто-поворот: ") + (autoFlip ? "вкл" : "выкл"), B_AUTOFLIP);
            addBtn(PX, 544, PW, 46, "В меню", B_TOMENU);
            break;
        }
    }
}

static void gotoScreen(UiScreen s) {
    scr = s;
    dlg = D_NONE;
    rebuild();
}

static void startGame(int seconds, bool withBot = false) {
    vsBot = withBot;
    rated = withBot;
    note.clear();
    botAt = 0;
    if (withBot) humanWhite = colorChoice == 0 || (colorChoice == 2 && (SDL_GetTicks() & 1));
    game.reset();
    timeSec = seconds;
    clk[0] = clk[1] = seconds;
    flipped = withBot && !humanWhite;
    selSq = -1;
    selMoves.clear();
    dlg = D_NONE;
    cursorSq = flipped ? 52 : 12;
    scr = UiScreen::Game;
    rebuild();
}

static void selectSquare(int s) {
    selSq = s;
    selMoves.clear();
    if (s < 0) return;
    for (auto& m : game.legal())
        if (m.from == s) selMoves.push_back(m);
}

static void afterMove() {
    selectSquare(-1);
    if (autoFlip && !vsBot) flipped = !game.current().whiteToMove;
    if (game.over()) { rateGame(); dlg = D_RESULT; }
    rebuild();
}

static void startLesson(int i) {
    lessonIdx = i;
    const Lesson& L = LESSONS[i];
    ch::Position p = ch::Position::start();
    if (L.fen) ch::Position::fromFen(L.fen, p);
    game.reset(p);
    lineMoves.clear();
    lineTexts.clear();
    std::string s = L.line;
    for (size_t a = 0; a <= s.size();) {
        size_t b = s.find('|', a);
        if (b == std::string::npos) b = s.size();
        std::string part = s.substr(a, b - a);
        lineMoves.push_back(part.substr(0, 4));
        lineTexts.push_back(part.size() > 5 ? part.substr(5) : "");
        a = b + 1;
    }
    lessonStep = 0;
    coach = L.intro;
    hint = false;
    vsBot = rated = false;
    timeSec = 0;
    flipped = !L.white;
    selSq = -1;
    selMoves.clear();
    dlg = D_NONE;
    cursorSq = flipped ? 52 : 12;
    replyAt = L.white ? 0 : SDL_GetTicks() + 700;
    scr = UiScreen::Lesson;
    rebuild();
}
static bool lessonOver() { return lessonStep >= (int)lineMoves.size(); }
static void lessonAdvance() {
    lessonStep++;
    selectSquare(-1);
    if (!lessonOver()) return;
    coach = LESSONS[lessonIdx].puzzle ? "Отлично! Задача решена." : "Отлично! Урок пройден.";
    prof.done |= 1 << lessonIdx;
    saveProfile();
}
static void lessonTry(const ch::Move& m) {
    std::string uci = ch::squareName(m.from) + ch::squareName(m.to);
    ch::Position n = game.current().apply(m);
    std::vector<ch::Move> r;
    n.legalMoves(r);
    bool mate = r.empty() && n.inCheck(); // любой мат засчитывается
    if (uci != lineMoves[lessonStep] && !mate) {
        coach = "Не тот ход. Подумай ещё или нажми «Подсказка».";
        selectSquare(-1);
        return;
    }
    coach = lineTexts[lessonStep].empty() ? "Верно!" : lineTexts[lessonStep];
    game.play(m);
    hint = false;
    if (mate) lessonStep = (int)lineMoves.size() - 1;
    lessonAdvance();
    if (!lessonOver()) replyAt = SDL_GetTicks() + 700;
}
static void lessonReply() {
    replyAt = 0;
    if (lessonOver()) return;
    for (auto& m : game.legal())
        if (ch::squareName(m.from) + ch::squareName(m.to) == lineMoves[lessonStep]) {
            game.play(m);
            lessonAdvance();
            return;
        }
}
static void botMove() {
    botAt = 0;
    int ms = 2500;
    double& my = clk[humanWhite ? 1 : 0];
    if (timeSec) ms = std::max(100, std::min(ms, (int)(my * 1000 / 30)));
    Uint32 t0 = SDL_GetTicks();
    ch::Move m = bot::think(game.current(), prof.level, ms);
    if (timeSec && !game.moves().empty()) my = std::max(0.1, my - (SDL_GetTicks() - t0) / 1000.0);
    game.play(m);
    note.clear();
    afterMove();
}

static void tapSquare(int s) {
    if (game.over() || dlg != D_NONE || s < 0) return;
    if (botTurn() || (scr == UiScreen::Lesson && (replyAt || lessonOver()))) return;
    int p = game.current().sq[s];
    bool mine = p && ((p > 0) == game.current().whiteToMove);
    if (selSq >= 0) {
        std::vector<ch::Move> cand;
        for (auto& m : selMoves)
            if (m.to == s) cand.push_back(m);
        if (cand.empty()) {
            if (mine && s != selSq) selectSquare(s);
            else selectSquare(-1);
            return;
        }
        if (cand[0].promo) {
            promoFrom = selSq;
            promoTo = s;
            dlg = D_PROMO;
            rebuild();
            return;
        }
        if (scr == UiScreen::Lesson) { lessonTry(cand[0]); return; }
        game.play(cand[0]);
        afterMove();
    } else if (mine) {
        selectSquare(s);
    }
}

static void activate(int id) {
    if (id >= B_PROMO0 && id <= B_PROMO0 + 6) {
        ch::Move m = {(uint8_t)promoFrom, (uint8_t)promoTo, (int8_t)(id - B_PROMO0)};
        dlg = D_NONE;
        game.play(m);
        afterMove();
        return;
    }
    if (id >= B_THEME0 && id < B_THEME0 + NTHEMES) {
        themeIdx = id - B_THEME0;
        buildPieces();
        saveSettings();
        int f = focus;
        rebuild();
        focus = f;
        return;
    }
    if (id >= B_LEVEL0 && id < B_LEVEL0 + bot::LEVELS) {
        prof.level = id - B_LEVEL0;
        saveProfile();
        int f = focus;
        rebuild();
        focus = f;
        return;
    }
    if (id >= B_LESSON0 && id < B_LESSON0 + NLESSONS) { startLesson(id - B_LESSON0); return; }
    switch (id) {
        case B_BOT: gotoScreen(UiScreen::BotSetup); break;
        case B_LEARN: case B_LESSONS: gotoScreen(UiScreen::Learn); break;
        case B_PROFILE: gotoScreen(UiScreen::Profile); break;
        case B_COLOR: case B_TIME: {
            if (id == B_COLOR) colorChoice = (colorChoice + 1) % 3;
            else timeChoice = (timeChoice + 1) % 4;
            int f = focus;
            rebuild();
            focus = f;
            break;
        }
        case B_START: startGame(TIMES[timeChoice], true); break;
        case B_HINT: hint = true; break;
        case B_RESTART: startLesson(lessonIdx); break;
        case B_NEXT: startLesson((lessonIdx + 1) % NLESSONS); break;
        case B_FRIEND: gotoScreen(UiScreen::FriendTime); break;
        case B_THEMES: gotoScreen(UiScreen::Themes); break;
        case B_EXIT: running = false; break;
        case B_BACK_MAIN:
        case B_THEME_BACK: gotoScreen(UiScreen::Main); break;
        case B_FREE: startGame(0); break;
        case B_T10: startGame(600); break;
        case B_T5: startGame(300); break;
        case B_T1: startGame(60); break;
        case B_UNDO:
            if (canUndo()) {
                game.undo();
                if (vsBot) {
                    rated = false;
                    botAt = 0;
                    note = "Ход отменён: партия без рейтинга";
                    if (game.current().whiteToMove != humanWhite) game.undo();
                }
                if (autoFlip && !vsBot) flipped = !game.current().whiteToMove;
                selectSquare(-1);
                rebuild();
            }
            break;
        case B_FLIP: flipped = !flipped; break;
        case B_AUTOFLIP: {
            autoFlip = !autoFlip;
            if (autoFlip && !vsBot) flipped = !game.current().whiteToMove;
            saveSettings();
            int f = focus;
            rebuild();
            focus = f;
            break;
        }
        case B_DRAWOFFER: if (botTurn()) break; dlg = D_DRAW; rebuild(); break;
        case B_RESIGN: dlg = D_RESIGN; rebuild(); break;
        case B_TOMENU:
            if (game.over() || game.moves().empty()) gotoScreen(UiScreen::Main);
            else { dlg = D_MENU; rebuild(); }
            break;
        case B_YES:
            if (dlg == D_RESIGN) game.resign(vsBot ? humanWhite : game.current().whiteToMove);
            else if (dlg == D_DRAW) {
                if (vsBot && (game.moves().size() < 40 || bot::evaluate(game.current()) < 50)) note = "Бот отклонил ничью";
                else game.agreeDraw();
            }
            else if (dlg == D_MENU) {
                if (rated) { game.resign(humanWhite); rateGame(); } // выход = поражение
                gotoScreen(UiScreen::Main);
                break;
            }
            rateGame();
            dlg = game.over() ? D_RESULT : D_NONE;
            selectSquare(-1);
            rebuild();
            break;
        case B_NO: dlg = D_NONE; rebuild(); break;
        case B_VIEW: dlg = D_NONE; rebuild(); break;
        case B_REMATCH: startGame(timeSec, vsBot); break;
        default: break;
    }
}

static void tapAt(int x, int y) {
    padMode = false;
    for (size_t i = 0; i < btns.size(); i++) {
        const SDL_Rect& r = btns[i].r;
        if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) {
            if (btns[i].enabled) { focus = (int)i; activate(btns[i].id); }
            return;
        }
    }
    if ((scr == UiScreen::Game || scr == UiScreen::Lesson) && dlg == D_NONE) tapSquare(pointToSq(x, y));
}

// ---------------------------------------------------------------- кнопки геймпада
static void moveCursor(int dc, int dr) {
    int f = cursorSq & 7, r = cursorSq >> 3;
    int col = flipped ? 7 - f : f, row = flipped ? r : 7 - r;
    col = std::max(0, std::min(7, col + dc));
    row = std::max(0, std::min(7, row + dr));
    f = flipped ? 7 - col : col;
    r = flipped ? row : 7 - row;
    cursorSq = r * 8 + f;
}
static void moveFocus(int d) {
    if (btns.empty()) return;
    int n = (int)btns.size();
    for (int k = 0; k < n; k++) {
        focus = (focus + d + n) % n;
        if (btns[focus].enabled) break;
    }
}
enum PadBtn { P_A = 0, P_B = 1, P_X = 2, P_Y = 3, P_L = 6, P_R = 7, P_PLUS = 10, P_MINUS = 11, P_LEFT = 12, P_UP = 13, P_RIGHT = 14, P_DOWN = 15 };

static void padPress(int b) {
    padMode = true;
    bool boardMode = (scr == UiScreen::Game || scr == UiScreen::Lesson) && dlg == D_NONE;
    bool lesson = scr == UiScreen::Lesson;
    switch (b) {
        case P_UP: boardMode ? moveCursor(0, -1) : moveFocus(-1); break;
        case P_DOWN: boardMode ? moveCursor(0, 1) : moveFocus(1); break;
        case P_LEFT: boardMode ? moveCursor(-1, 0) : (dlg != D_NONE ? moveFocus(-1) : void()); break;
        case P_RIGHT: boardMode ? moveCursor(1, 0) : (dlg != D_NONE ? moveFocus(1) : void()); break;
        case P_A:
            if (boardMode) tapSquare(cursorSq);
            else if (focus >= 0 && focus < (int)btns.size() && btns[focus].enabled) activate(btns[focus].id);
            break;
        case P_B:
            if (dlg == D_PROMO) { dlg = D_NONE; rebuild(); }
            else if (dlg == D_RESIGN || dlg == D_DRAW || dlg == D_MENU) { dlg = D_NONE; rebuild(); }
            else if (dlg == D_RESULT) { dlg = D_NONE; rebuild(); }
            else if (lesson) { if (selSq >= 0) selectSquare(-1); else gotoScreen(UiScreen::Learn); }
            else if (boardMode) { if (selSq >= 0) selectSquare(-1); else activate(B_TOMENU); }
            else if (scr != UiScreen::Main) gotoScreen(UiScreen::Main);
            break;
        case P_Y: if (boardMode) flipped = !flipped; break;
        case P_X: if (boardMode) activate(lesson ? B_HINT : B_UNDO); break;
        case P_L: if (lesson) activate(B_RESTART); break;
        case P_R: if (lesson) activate(B_NEXT); break;
        case P_PLUS:
            if (scr == UiScreen::Main) running = false;
            else if (boardMode) activate(lesson ? B_LESSONS : B_TOMENU);
            break;
        default: break;
    }
}

// ---------------------------------------------------------------- отрисовка
static void drawButton(const UiBtn& b, bool focused) {
    const UiTheme& t = TH();
    RGBA base = b.enabled ? t.panel : withA(t.panel, 255);
    if (b.piece || dlg != D_NONE) base = t.panel2;
    if (b.selected) base = t.panel2;
    if (focused && padMode) fillRR(b.r.x - 4, b.r.y - 4, b.r.w + 8, b.r.h + 8, 16, t.accent);
    fillRR(b.r.x, b.r.y, b.r.w, b.r.h, 14, base);
    if (b.selected) fillRR(b.r.x, b.r.y, 8, b.r.h, 4, t.accent);
    RGBA tc = b.enabled ? t.text : withA(t.dim, 170);
    int cx = b.r.x + b.r.w / 2, cy = b.r.y + b.r.h / 2;
    if (b.piece) {
        drawPiece(game.current().whiteToMove ? b.piece : -b.piece, cx, cy, 110);
        return;
    }
    int fs = b.r.h >= 60 ? 30 : 22;
    if (!b.sub.empty()) {
        drawText(b.label, fs, tc, cx, cy - 10, 1);
        drawText(b.sub, 16, t.dim, cx, cy + 20, 1);
    } else {
        drawText(b.label, fs, tc, cx, cy, 1);
    }
}

static std::string fmtClock(double s) {
    if (s < 0) s = 0;
    int t = (int)std::ceil(s);
    char buf[16];
    snprintf(buf, sizeof buf, "%d:%02d", t / 60, t % 60);
    return buf;
}

static void drawStrip(bool white, int y) {
    const UiTheme& t = TH();
    bool active = !game.over() && game.current().whiteToMove == white && !game.moves().empty();
    fillRR(PX, y, PW, 60, 14, t.panel);
    fillCircle(PX + 34, y + 30, 20, white ? t.wFill : t.bFill);
    ringCircle(PX + 34, y + 30, 20, 3, white ? t.wLine : t.bLine);
    drawText(std::string(white ? "Белые" : "Чёрные") + (!vsBot ? "" : white == humanWhite ? " - вы" : std::string(" - ") + bot::NAMES[prof.level]), 26, t.text, PX + 68, y + 30);
    RGBA cb = active ? t.accent : t.panel2;
    fillRR(PX + PW - 160, y + 6, 154, 48, 10, cb);
    std::string ct = timeSec ? fmtClock(clk[white ? 0 : 1]) : "-:--";
    drawText(ct, 32, onColor(cb), PX + PW - 83, y + 30, 1);
}

static std::string resultText() {
    using R = ch::Reason;
    bool w = game.result() == ch::Result::WhiteWins;
    std::string win = w ? "Победили белые" : "Победили чёрные";
    switch (game.reason()) {
        case R::Checkmate: return "Мат! " + win;
        case R::Stalemate: return "Пат. Ничья";
        case R::Insufficient: return "Ничья: недостаточно материала";
        case R::FiftyMove: return "Ничья: правило 50 ходов";
        case R::Repetition: return "Ничья: троекратное повторение";
        case R::Resign: return std::string(w ? "Чёрные" : "Белые") + " сдались. " + win;
        case R::Timeout:
            if (game.result() == ch::Result::Draw) return "Время вышло. Ничья (нет материала для мата)";
            return "Время вышло. " + win;
        case R::Agreement: return "Ничья по согласию";
        default: return "";
    }
}

static void drawBoard() {
    const UiTheme& t = TH();
    const ch::Position& pos = game.current();
    // подложка
    fillRR(BX - 10, BY - 10, 8 * SQ + 20, 8 * SQ + 20, 14, t.panel);
    int lastFrom = -1, lastTo = -1;
    if (!game.moves().empty()) { lastFrom = game.moves().back().from; lastTo = game.moves().back().to; }
    int kingSq = -1;
    if (pos.inCheck())
        for (int i = 0; i < 64; i++)
            if (pos.sq[i] == (pos.whiteToMove ? ch::KING : -ch::KING)) kingSq = i;
    for (int s = 0; s < 64; s++) {
        SDL_Rect r = sqRect(s);
        bool lightSq = (((s >> 3) + (s & 7)) & 1) == 1;
        RGBA c = lightSq ? t.light : t.dark;
        fillRect(r.x, r.y, r.w, r.h, c);
        if (s == lastFrom || s == lastTo) fillRect(r.x, r.y, r.w, r.h, withA(t.accent, 90));
        if (s == kingSq) fillRect(r.x, r.y, r.w, r.h, {225, 50, 50, 150});
        if (s == selSq) fillRect(r.x, r.y, r.w, r.h, withA(t.accent, 150));
        // подписи координат
        RGBA lc = lightSq ? t.dark : t.light;
        int col = (r.x - BX) / SQ, row = (r.y - BY) / SQ;
        if (col == 0) drawText(std::string(1, char('1' + (s >> 3))), 16, lc, r.x + 5, r.y + 12);
        if (row == 7) drawText(std::string(1, char('a' + (s & 7))), 16, lc, r.x + SQ - 5, r.y + SQ - 11, 2);
    }
    for (int s = 0; s < 64; s++) {
        SDL_Rect r = sqRect(s);
        drawPiece(pos.sq[s], r.x + SQ / 2, r.y + SQ / 2 + 2);
    }
    // подсказки ходов
    for (auto& m : selMoves) {
        SDL_Rect r = sqRect(m.to);
        bool cap = pos.sq[m.to] != 0 || (std::abs(pos.sq[m.from]) == ch::PAWN && (m.from & 7) != (m.to & 7));
        if (cap) ringCircle(r.x + SQ / 2, r.y + SQ / 2, 38, 6, {20, 20, 20, 90});
        else fillCircle(r.x + SQ / 2, r.y + SQ / 2, 13, {20, 20, 20, 80});
    }
    if (scr == UiScreen::Lesson && hint && !replyAt && !lessonOver()) {
        const std::string& h = lineMoves[lessonStep];
        for (int k = 0; k < 4; k += 2) {
            SDL_Rect r = sqRect((h[k + 1] - '1') * 8 + (h[k] - 'a'));
            frameRect(r.x + 4, r.y + 4, r.w - 8, r.h - 8, 6, {40, 170, 90, 255});
        }
    }
    if (padMode && dlg == D_NONE && !game.over()) {
        SDL_Rect r = sqRect(cursorSq);
        frameRect(r.x, r.y, r.w, r.h, 5, t.accent);
    }
}

static void drawMoveList() {
    const UiTheme& t = TH();
    fillRR(PX, 112, PW, 232, 14, t.panel);
    const auto& sans = game.sans();
    int rows = ((int)sans.size() + 1) / 2;
    int vis = 7;
    int first = std::max(0, rows - vis);
    if (sans.empty()) {
        drawText("Ходов пока нет", 22, t.dim, PX + PW / 2, timeSec ? 210 : 228, 1);
        if (timeSec) drawText("Часы пойдут после первого хода белых", 18, t.dim, PX + PW / 2, 246, 1);
    }
    for (int i = first; i < rows; i++) {
        int y = 112 + 22 + (i - first) * 32;
        drawText(std::to_string(i + 1) + ".", 22, t.dim, PX + 20, y);
        drawText(sans[i * 2], 24, t.text, PX + 90, y);
        if (i * 2 + 1 < (int)sans.size()) drawText(sans[i * 2 + 1], 24, t.text, PX + 290, y);
    }
}

static void drawDialog() {
    const UiTheme& t = TH();
    if (dlg == D_NONE) return;
    fillRect(0, 0, SW, SH, {0, 0, 0, 150});
    if (dlg == D_PROMO) {
        fillRR(BX + 90, BY + 205, 450, 190, 18, t.panel);
        drawText("Превращение пешки", 26, t.text, BX + 315, BY + 238, 1);
        return;
    }
    int bx = 360, by = 300;
    int w = dlg == D_RESULT ? 640 : 560, h = 190;
    if (dlg == D_RESULT) bx = 320;
    fillRR(bx, by - 40, w, h + 20, 20, t.panel);
    std::string msg, sub;
    if (dlg == D_RESIGN) msg = std::string(game.current().whiteToMove ? "Белые" : "Чёрные") + " сдаются?";
    if (dlg == D_DRAW) msg = "Ничья по согласию игроков?";
    if (dlg == D_MENU) msg = "Выйти в меню? Партия будет потеряна.";
    if (dlg == D_RESULT) msg = resultText();
    drawText(msg, dlg == D_RESULT ? 28 : 30, t.text, bx + w / 2, by + 10, 1);
    if (dlg == D_MENU && rated) drawText("Будет засчитано поражение", 20, t.dim, bx + w / 2, by + 52, 1);
    if (dlg == D_RESULT && vsBot) drawText(note.empty() ? "Без рейтинга" : note, 22, t.accent, bx + w / 2, by + 55, 1);
}

static void drawGame() {
    const UiTheme& t = TH();
    drawBoard();
    bool topWhite = flipped;
    drawStrip(topWhite, 40);
    drawStrip(!topWhite, 620);
    drawMoveList();
    // статус
    std::string st;
    if (game.over()) st = resultText();
    else {
        bool w = game.current().whiteToMove;
        if (game.current().inCheck()) st = std::string("Шах ") + (w ? "белым!" : "чёрным!");
        else st = std::string("Ход ") + (w ? "белых" : "чёрных");
    }
    if (botTurn()) st = "Бот думает...";
    else if (!note.empty() && !game.over()) st = note;
    drawText(st, 22, game.over() ? t.accent : t.text, PX + PW / 2, 358, 1);
    for (size_t i = 0; i < btns.size(); i++) {
        if (dlg == D_NONE) drawButton(btns[i], (int)i == focus);
    }
    if (dlg != D_NONE) {
        // кнопки панели под затемнением
        drawDialog();
        for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], (int)i == focus);
    }
}

static void drawMain() {
    const UiTheme& t = TH();
    drawText("ШАХМАТЫ", 64, t.text, 80, 80);
    drawText("офлайн для Nintendo Switch", 22, t.dim, 84, 135);
    for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], (int)i == focus);
    // карточка тренера
    fillRR(720, 120, 480, 520, 24, t.panel);
    drawAvatar(960, 290, 220);
    drawText("Тренер", 34, t.text, 960, 440, 1);
    fillRR(760, 480, 400, 120, 16, t.panel2);
    drawText("Научу тебя дебютам,", 22, t.text, 960, 520, 1);
    drawText("гамбитам и тактике.", 22, t.text, 960, 552, 1);
    drawText("Открывай «Обучение»!", 22, t.dim, 960, 584, 1);
}

static void drawTitleScreen(const std::string& title, const std::string& sub) {
    const UiTheme& t = TH();
    drawText(title, 48, t.text, SW / 2, 70, 1);
    if (!sub.empty()) drawText(sub, 22, t.dim, SW / 2, 112, 1);
}

static void drawFriendTime() {
    const UiTheme& t = TH();
    drawTitleScreen("Игра с другом", "Выберите режим. Ходите по очереди на одном экране");
    drawText("ПРОСТО ИГРАТЬ", 18, t.dim, 360, 168);
    drawText("НА ВРЕМЯ", 18, t.dim, 360, 318);
    for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], (int)i == focus);
}

static void drawThemes() {
    const UiTheme& t = TH();
    drawTitleScreen("Темы оформления", "Тема применяется сразу и сохраняется");
    for (size_t i = 0; i < btns.size(); i++) {
        drawButton(btns[i], (int)i == focus);
        if (btns[i].id >= B_THEME0 && btns[i].id < B_THEME0 + NTHEMES) {
            const UiTheme& tt = THEMES[btns[i].id - B_THEME0];
            int x = btns[i].r.x + btns[i].r.w - 130, y = btns[i].r.y + 14;
            for (int k = 0; k < 4; k++) fillRect(x + (k % 2) * 20 + (k / 2) * 0, y + (k / 2) * 20, 20, 20, ((k % 2) ^ (k / 2)) ? tt.dark : tt.light);
            fillCircle(x + 70, y + 20, 12, tt.accent);
            if (btns[i].selected) drawText("✓", 26, t.accent, x + 105, y + 20, 1);
        }
    }
    (void)t;
}

static void drawWrapped(const std::string& s, int size, RGBA c, int x, int y, int maxW) {
    std::string line;
    for (size_t a = 0; a < s.size();) {
        size_t b = s.find(' ', a);
        if (b == std::string::npos) b = s.size();
        std::string word = s.substr(a, b - a), next = line.empty() ? word : line + " " + word;
        if (!line.empty() && textTex(next, size, c).w > maxW) {
            drawText(line, size, c, x, y);
            y += size + 8;
            line = word;
        } else line = next;
        a = b + 1;
    }
    drawText(line, size, c, x, y);
}
static void drawLesson() {
    const UiTheme& t = TH();
    drawBoard();
    fillRR(PX, 40, PW, 410, 18, t.panel);
    drawText(LESSONS[lessonIdx].name, 30, t.accent, PX + PW / 2, 75, 1);
    drawAvatar(PX + PW / 2, 180, 130);
    fillRR(PX + 20, 270, PW - 40, 160, 14, t.panel2);
    drawWrapped(coach, 24, t.text, PX + 40, 300, PW - 80);
    for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], (int)i == focus);
}
static void drawProfile() {
    const UiTheme& t = TH();
    drawTitleScreen("Профиль и рейтинг", "Рейтинг меняется после партий с ботом");
    fillRR(360, 150, 560, 430, 20, t.panel);
    drawText(std::to_string(prof.rating), 72, t.accent, SW / 2, 215, 1);
    int solved = 0;
    for (int i = 0; i < NLESSONS; i++) solved += (prof.done >> i) & 1;
    const std::string rows[] = {
        "Лучший рейтинг: " + std::to_string(prof.best),
        "Партий: " + std::to_string(prof.wins + prof.losses + prof.draws),
        "Побед: " + std::to_string(prof.wins),
        "Поражений: " + std::to_string(prof.losses),
        "Ничьих: " + std::to_string(prof.draws),
        "Уроков и задач: " + std::to_string(solved) + " из " + std::to_string(NLESSONS)};
    for (int i = 0; i < 6; i++) drawText(rows[i], 26, t.text, SW / 2, 300 + i * 46, 1);
    for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], (int)i == focus);
}

static void renderFrame() {
    const UiTheme& t = TH();
    setc(t.bg);
    SDL_RenderClear(ren);
    switch (scr) {
        case UiScreen::Main: drawMain(); break;
        case UiScreen::FriendTime: drawFriendTime(); break;
        case UiScreen::Themes: drawThemes(); break;
        case UiScreen::Game: drawGame(); break;
        case UiScreen::Lesson: drawLesson(); break;
        case UiScreen::Profile: drawProfile(); break;
        case UiScreen::BotSetup: drawTitleScreen("Игра с ботом", "Выберите уровень"); for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], (int)i == focus); break;
        case UiScreen::Learn: drawTitleScreen("Обучение", "Дебюты, гамбиты и задачи"); for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], (int)i == focus); break;
    }
    SDL_RenderPresent(ren);
}

// ---------------------------------------------------------------- часы
static void tickClock(double dt) {
    if (scr != UiScreen::Game || !timeSec || game.over() || dlg != D_NONE || game.moves().empty()) return;
    bool w = game.current().whiteToMove;
    clk[w ? 0 : 1] -= dt;
    if (clk[w ? 0 : 1] <= 0) {
        clk[w ? 0 : 1] = 0;
        game.timeout(w);
        selectSquare(-1);
        dlg = D_RESULT;
        rateGame();
        rebuild();
    }
}

// ---------------------------------------------------------------- main
#ifndef __SWITCH__
static void saveShot(const char* name) {
    renderFrame();
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, SW, SH, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(ren, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    SDL_SaveBMP(s, name);
    SDL_FreeSurface(s);
}
static int sqi(const char* n) { return (n[1] - '1') * 8 + (n[0] - 'a'); }
static void clickSq(const char* n) {
    SDL_Rect r = sqRect(sqi(n));
    tapAt(r.x + 40, r.y + 40);
}
static void demo() {
    saveShot("/tmp/shot_main.bmp");
    activate(B_FRIEND);
    saveShot("/tmp/shot_time.bmp");
    activate(B_T5);
    clickSq("e2"); saveShot("/tmp/shot_sel.bmp");
    clickSq("e4"); clickSq("e7"); clickSq("e5"); clickSq("g1"); clickSq("f3"); clickSq("b8"); clickSq("c6");
    clickSq("f1"); clickSq("b5"); clickSq("a7"); clickSq("a6");
    clickSq("e1"); clickSq("g1"); // нельзя - слон и конь мешают? конь на f3 -> нет; проверим рокировку позже
    tickClock(12.4);
    saveShot("/tmp/shot_game.bmp");
    activate(B_FLIP);
    saveShot("/tmp/shot_flip.bmp");
    activate(B_FLIP);
    // мат дурака
    activate(B_REMATCH);
    clickSq("f2"); clickSq("f3"); clickSq("e7"); clickSq("e5"); clickSq("g2"); clickSq("g4"); clickSq("d8"); clickSq("h4");
    saveShot("/tmp/shot_mate.bmp");
    activate(B_TOMENU);
    activate(B_THEMES);
    saveShot("/tmp/shot_themes.bmp");
    activate(B_THEME0 + 2);
    activate(B_THEME_BACK);
    saveShot("/tmp/shot_main2.bmp");
    activate(B_FRIEND); activate(B_FREE);
    // превращение: поставим позицию через игру: быстро - пешка a-линии
    const char* seq[] = {"a2","a4","b7","b5","a4","b5","a7","a6","b5","a6","c8","b7","a6","b7","b8","c6","b7","a8"};
    for (int i = 0; i < 18; i += 2) clickSq(seq[i]), clickSq(seq[i + 1]);
    saveShot("/tmp/shot_promo.bmp");
}
#endif

int main(int argc, char** argv) {
#ifdef __SWITCH__
    romfsInit();
    assetDir = "romfs:/";
#else
    assetDir = "romfs/";
#endif
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_TIMER) != 0) return 1;
    if (TTF_Init() != 0) return 1;
    win = SDL_CreateWindow("Chess", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SW, SH, 0);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!win || !ren) return 1;
    SDL_RenderSetLogicalSize(ren, SW, SH);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < SDL_NumJoysticks(); i++) SDL_JoystickOpen(i);

    loadSettings();
    loadProfile();
    std::srand((unsigned)SDL_GetPerformanceCounter());
    buildPieces();
    loadAvatar();
    rebuild();

#ifndef __SWITCH__
    if (argc > 1 && std::strcmp(argv[1], "--demo") == 0) {
        demo();
        return 0;
    }
#endif
    (void)argc; (void)argv;

    Uint32 last = SDL_GetTicks();
#ifdef __SWITCH__
    while (running && appletMainLoop()) {
#else
    while (running) {
#endif
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
                case SDL_QUIT: running = false; break;
                case SDL_FINGERDOWN: tapAt((int)(e.tfinger.x * SW), (int)(e.tfinger.y * SH)); break;
                case SDL_MOUSEBUTTONDOWN:
                    if (e.button.which != SDL_TOUCH_MOUSEID) {
                        float lx, ly;
                        SDL_RenderWindowToLogical(ren, e.button.x, e.button.y, &lx, &ly);
                        tapAt((int)lx, (int)ly);
                    }
                    break;
                case SDL_JOYBUTTONDOWN: padPress(e.jbutton.button); break;
                case SDL_JOYDEVICEADDED: SDL_JoystickOpen(e.jdevice.which); break;
                default: break;
            }
        }
        Uint32 now = SDL_GetTicks();
        tickClock((now - last) / 1000.0);
        last = now;
        renderFrame();
        // бот и ответы тренера: после кадра, чтобы было видно "Бот думает"
        if (scr == UiScreen::Lesson && replyAt && SDL_GetTicks() >= replyAt) lessonReply();
        if (botTurn() && dlg == D_NONE) {
            if (!botAt) botAt = SDL_GetTicks() + 350;
            else if (SDL_GetTicks() >= botAt) { botMove(); last = SDL_GetTicks(); }
        } else botAt = 0;
    }
    freePieces();
    TTF_Quit();
    SDL_Quit();
#ifdef __SWITCH__
    romfsExit();
#endif
    return 0;
}
