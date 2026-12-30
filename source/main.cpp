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
    {"Руины", {30, 18, 38, 255}, {50, 32, 60, 255}, {72, 48, 84, 255}, {240, 230, 245, 255}, {175, 150, 190, 255},
     {226, 110, 80, 255}, {206, 180, 205, 255}, {128, 86, 140, 255}, {255, 250, 252, 255}, {45, 20, 55, 255},
     {40, 22, 48, 255}, {220, 195, 225, 255}},
    {"Водопадье", {6, 14, 34, 255}, {14, 28, 56, 255}, {24, 46, 82, 255}, {220, 245, 255, 255}, {120, 165, 195, 255},
     {70, 220, 230, 255}, {150, 205, 220, 255}, {40, 90, 140, 255}, {245, 254, 255, 255}, {8, 30, 55, 255},
     {10, 22, 46, 255}, {150, 220, 235, 255}},
    {"Сноудин", {28, 40, 58, 255}, {44, 60, 82, 255}, {62, 82, 108, 255}, {245, 250, 255, 255}, {170, 190, 210, 255},
     {235, 90, 90, 255}, {232, 240, 248, 255}, {122, 150, 182, 255}, {255, 255, 255, 255}, {30, 45, 70, 255},
     {34, 48, 72, 255}, {210, 225, 240, 255}},
};
static const int NTHEMES = sizeof(THEMES) / sizeof(THEMES[0]);
static int themeIdx = 0;
static bool autoFlip = false;
static int pieceSet = 1;
static bool musicOn = true;
static int track_ = 0;
static const char* const TRACKS[3] = {"UWA!! so temperate", "Fallen down", "Snowy"};
static const char* const TRACK_FILES[3] = {"music.wav", "music2.wav", "music3.wav"};
static const char* const SETS[4] = {"Классические", "Модерн", "Геометрия", "Жетоны"};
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
static SDL_Texture* previewTex[4][2];
static SDL_Texture* makeSetPiece(int set, int type, RGBA fill, RGBA line) {
    if (set == 0) {
        const Uint16 glyph[7] = {0, 0x265F, 0x265E, 0x265D, 0x265C, 0x265B, 0x265A};
        return makePiece(glyph[type], fill, line);
    }
    std::vector<Uint8> raw(96 * 96 * 2);
    FILE* f = fopen((assetDir + "pieces_" + std::to_string(set) + ".bin").c_str(), "rb");
    if (!f) return nullptr;
    fseek(f, (long)((type - 1) * raw.size()), SEEK_SET);
    size_t got = fread(raw.data(), 1, raw.size(), f);
    fclose(f);
    if (got != raw.size()) return nullptr;
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 96, 96, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return nullptr;
    for (int y = 0; y < 96; y++) {
        Uint32* row = (Uint32*)((Uint8*)s->pixels + y * s->pitch);
        for (int x = 0; x < 96; x++) {
            int l = raw[(y * 96 + x) * 2], a = raw[(y * 96 + x) * 2 + 1];
            auto mix = [l](int lo, int hi) { return (Uint32)(lo + (hi - lo) * l / 255); };
            row[x] = ((Uint32)a << 24) | (mix(line.r, fill.r) << 16) | (mix(line.g, fill.g) << 8) | mix(line.b, fill.b);
        }
    }
    SDL_Texture* t = SDL_CreateTextureFromSurface(ren, s);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_FreeSurface(s);
    return t;
}
static void buildPieces() {
    freePieces();
    for (int t = 1; t <= 6; t++) {
        pieceTex[0][t] = makeSetPiece(pieceSet, t, TH().wFill, TH().wLine);
        pieceTex[1][t] = makeSetPiece(pieceSet, t, TH().bFill, TH().bLine);
    }
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 2; k++) {
            if (previewTex[i][k]) SDL_DestroyTexture(previewTex[i][k]);
            previewTex[i][k] = makeSetPiece(i, k ? ch::QUEEN : ch::KNIGHT, TH().wFill, TH().wLine);
        }
}
static void drawPiece(int piece, int cx, int cy, int scalePct = 100, int alpha = 255) {
    if (!piece) return;
    SDL_Texture* t = pieceTex[piece > 0 ? 0 : 1][std::abs(piece)];
    if (!t) return;
    int w = 80, h = 80;
    if (pieceSet == 0) SDL_QueryTexture(t, nullptr, nullptr, &w, &h);
    w = w * scalePct / 100;
    h = h * scalePct / 100;
    SDL_Rect d = {cx - w / 2, cy - h / 2, w, h};
    SDL_SetTextureAlphaMod(t, alpha);
    SDL_RenderCopy(ren, t, nullptr, &d);
    SDL_SetTextureAlphaMod(t, 255);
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
    fprintf(f, "theme=%d\nautoflip=%d\nset=%d\nmusic=%d\ntrack=%d\n", themeIdx, autoFlip ? 1 : 0, pieceSet, musicOn ? 1 : 0, track_);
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
        if (sscanf(line, "set=%d", &v) == 1 && v >= 0 && v < 4) pieceSet = v;
        if (sscanf(line, "music=%d", &v) == 1) musicOn = v != 0;
        if (sscanf(line, "track=%d", &v) == 1 && v >= 0 && v < 3) track_ = v;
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

enum class UiScreen { Main, FriendTime, Themes, Game, BotSetup, Learn, Profile, Lesson, Editor, Review };
enum UiDlg { D_NONE = 0, D_RESIGN, D_DRAW, D_MENU, D_RESULT, D_PROMO };

enum BtnId {
    B_BOT = 1, B_FRIEND, B_LEARN, B_PROFILE, B_THEMES, B_EXIT,
    B_FREE = 100, B_T10, B_T5, B_T1, B_BACK_MAIN,
    B_THEME0 = 200, B_THEME_BACK = 299,
    B_UNDO = 300, B_FLIP, B_DRAWOFFER, B_RESIGN, B_AUTOFLIP, B_TOMENU,
    B_YES = 400, B_NO, B_REMATCH, B_VIEW,
    B_SET0 = 600, B_MUSIC = 610, B_CAT0 = 620, B_CATBACK = 630, B_EDITOR = 650, B_BRUSH0 = 660, B_CLEAR = 680, B_INIT, B_TURN, B_PLAYF, B_PLAYB, B_SIDE, B_PRACTICE, B_REVIEW, B_PREV, B_STEP, B_COLOR = 640, B_TIME, B_START,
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
struct Profile { int rating = 200, best = 200, wins = 0, losses = 0, draws = 0; long long done = 0; int level = 800; };
static Profile prof;
static std::string profilePath() {
    std::string p = settingsPath();
    return p.substr(0, p.size() - std::strlen("settings.ini")) + "profile.ini";
}
static void saveProfile() {
    saveSettings(); // создаёт папку
    FILE* f = fopen(profilePath().c_str(), "w");
    if (!f) return;
    fprintf(f, "%d %d %d %d %d %lld %d 2\n", prof.rating, prof.best, prof.wins, prof.losses, prof.draws, prof.done, prof.level);
    fclose(f);
}
static void loadProfile() {
    FILE* f = fopen(profilePath().c_str(), "r");
    if (!f) return;
    Profile p;
    int ver = 0;
    if (fscanf(f, "%d %d %d %d %d %lld %d", &p.rating, &p.best, &p.wins, &p.losses, &p.draws, &p.done, &p.level) == 7 &&
        p.level >= 0) {
        if (fscanf(f, "%d", &ver) != 1) p.rating = p.best = 200; // старый профиль: рейтинг с 200
        prof = p;
        if (prof.level < bot::ELO_MIN || prof.level > bot::ELO_MAX) prof.level = 800;
    }
    fclose(f);
}

static bool vsBot = false, humanWhite = true, rated = false;
static int colorChoice = 0, timeChoice = 0; // цвет: белые/чёрные/случайно
static const int TIMES[4] = {0, 600, 300, 60};
static std::string note; // сообщение после партии или от бота
static Uint32 botAt = 0;

static int lessonIdx = 0, lessonStep = 0, learnCat = -1;
static const char* const CATS[4] = {"Дебюты", "Гамбиты", "Тактика", "Маты и концовки"};
static int catOf(int i) {
    if (i >= 25) return i >= 39 ? 3 : i >= 35 ? 2 : i >= 31 ? 1 : 0;
    return LESSONS[i].puzzle ? 2 : ((i >= 4 && i < 13) || (i >= 17 && i < 21) ? 1 : 0); }
static Uint32 animAt = 0, overAt = 0, dlgAt = 0, fadeAt = 0;
static size_t seenMoves = 0;
static bool pendingResult = false, dragging = false;
static std::vector<std::string> lineMoves, lineTexts;
static std::string coach;
static ch::Position startPos = ch::Position::start(), edit = ch::Position::start();
static int forcedSide = -1, brush = 1, editSide = 0; // brush: 0 - ластик
static bool panelMode = false;
static Uint32 pokeAt = 0;
static std::string editMsg;
static bool hint = false;
static Uint32 replyAt = 0;

static bool botTurn() {
    return scr == UiScreen::Game && vsBot && !game.over() && game.current().whiteToMove != humanWhite;
}
static void rateGame() {
    if (!rated || !game.over()) return;
    rated = false;
    double s = game.result() == ch::Result::Draw ? 0.5 : ((game.result() == ch::Result::WhiteWins) == humanWhite ? 1.0 : 0.0);
    double e = 1.0 / (1.0 + std::pow(10.0, (prof.level - prof.rating) / 400.0));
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
    if (vsBot && (game.moves().size() < (game.positions()[0].whiteToMove == humanWhite ? 1u : 2u) || (game.over() && note.size()))) return false;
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
            addBtn(338, 405, 145, 64, "Разбор", B_REVIEW);
            addBtn(491, 405, 145, 64, "Реванш", B_REMATCH);
            addBtn(644, 405, 145, 64, "Доска", B_VIEW);
            addBtn(797, 405, 145, 64, "В меню", B_TOMENU);
        } else {
            addBtn(bx + 60, by + 100, 200, 64, "Да", B_YES);
            addBtn(bx + 300, by + 100, 200, 64, "Нет", B_NO);
            focus = 1; // по умолчанию "Нет", чтобы не нажать случайно
        }
        return;
    }
    switch (scr) {
        case UiScreen::Main:
            addBtn(60, 190, 320, 164, "Игра с ботом", B_BOT, true, "200 - 2500 Эло");
            addBtn(400, 190, 320, 164, "С другом", B_FRIEND, true, "на одной консоли");
            addBtn(60, 374, 320, 164, "Обучение", B_LEARN, true, "дебюты и тактика");
            addBtn(400, 374, 320, 164, "Своя игра", B_EDITOR, true, "расставь фигуры");
            addBtn(60, 558, 320, 100, "Профиль", B_PROFILE, true, "рейтинг " + std::to_string(prof.rating));
            addBtn(400, 558, 320, 100, "Оформление", B_THEMES, true, "и звук");
            break;
        case UiScreen::Review:
            addBtn(PX, 590, 254, 54, "◀ Назад", B_PREV);
            addBtn(PX + 266, 590, 254, 54, "Вперёд ▶", B_STEP);
            addBtn(PX, 652, PW, 50, "В меню", B_BACK_MAIN);
            focus = 1;
            break;
        case UiScreen::Editor: {
            for (int i = 0; i <= 12; i++) {
                int col = i == 12 ? 6 : i % 6, row = i == 12 ? 0 : i / 6;
                addBtn(PX + col * 74, 80 + row * 74, 70, 70, i == 12 ? "✕" : "", B_BRUSH0 + i);
                int code = i == 12 ? 0 : (i < 6 ? i + 1 : -(i - 5));
                if (i < 12) btns.back().piece = code;
                btns.back().selected = code == brush;
            }
            addBtn(PX, 250, 254, 52, "Очистить", B_CLEAR);
            addBtn(PX + 266, 250, 254, 52, "Начальная", B_INIT);
            addBtn(PX, 314, 254, 52, std::string("Ходят: ") + (edit.whiteToMove ? "белые" : "чёрные"), B_TURN);
            addBtn(PX + 266, 314, 254, 52, std::string("Против бота за: ") + (editSide ? "чёрных" : "белых"), B_SIDE);
            addBtn(PX, 440, PW, 58, "Играть вдвоём", B_PLAYF);
            addBtn(PX, 510, PW, 58, "Играть с ботом", B_PLAYB);
            addBtn(PX, 600, PW, 52, "В меню", B_BACK_MAIN);
            break;
        }
        case UiScreen::FriendTime:
            addBtn(360, 190, 560, 68, "Играть без часов", B_FREE);
            addBtn(360, 340, 560, 68, "Блиц 10 минут", B_T10);
            addBtn(360, 420, 560, 68, "Блиц 5 минут", B_T5);
            addBtn(360, 500, 560, 68, "Блиц 1 минута", B_T1);
            addBtn(360, 610, 560, 60, "Назад", B_BACK_MAIN);
            break;
        case UiScreen::Themes:
            for (int i = 0; i < NTHEMES; i++) {
                addBtn(200, 140 + i * 62, 430, 54, THEMES[i].name, B_THEME0 + i);
                btns.back().selected = (i == themeIdx);
            }
            for (int i = 0; i < 4; i++) {
                addBtn(650, 150 + i * 80, 430, 68, SETS[i], B_SET0 + i);
                btns.back().selected = (i == pieceSet);
            }
            addBtn(650, 470, 430, 68, std::string("Музыка: ") + (musicOn ? TRACKS[track_] : "выкл"), B_MUSIC);
            addBtn(360, 648, 560, 54, "Назад", B_THEME_BACK);
            focus = themeIdx;
            break;
        case UiScreen::BotSetup: {
            const char* colors[3] = {"белые", "чёрные", "случайно"};
            const char* times[4] = {"без часов", "10 минут", "5 минут", "1 минута"};
            addBtn(360, 370, 275, 60, std::string("Цвет: ") + colors[colorChoice], B_COLOR);
            addBtn(645, 370, 275, 60, times[timeChoice], B_TIME);
            addBtn(360, 450, 560, 68, "Начать партию", B_START);
            addBtn(360, 540, 560, 60, "Назад", B_BACK_MAIN);
            focus = 2;
            break;
        }
        case UiScreen::Learn:
            if (learnCat < 0) {
                const char* subs[4] = {"начала партий", "жертва ради атаки", "удары и ловушки", "как довести до победы"};
                for (int c = 0; c < 4; c++) addBtn(360, 150 + c * 108, 560, 94, CATS[c], B_CAT0 + c, true, subs[c]);
                addBtn(360, 570, 560, 60, "Назад", B_BACK_MAIN);
            } else {
                int n = 0;
                for (int i = 0; i < NLESSONS; i++)
                    if (catOf(i) == learnCat)
                        {
                        addBtn(n < 7 ? 80 : 660, 140 + 68 * (n % 7), 540, 58, std::string(prof.done & (1LL << i) ? "✓ " : "") + LESSONS[i].name, B_LESSON0 + i);
                        n++;
                    }
                addBtn(360, 630, 560, 60, "Назад", B_CATBACK);
            }
            break;
        case UiScreen::Profile:
            addBtn(360, 610, 560, 60, "Назад", B_BACK_MAIN);
            break;
        case UiScreen::Lesson: {
            bool puz = LESSONS[lessonIdx].puzzle, done = lessonStep >= (int)lineMoves.size();
            addBtn(PX, 490, 254, 56, "Подсказка", B_HINT, puz && !done);
            addBtn(PX + 266, 490, 254, 56, "Сначала", B_RESTART);
            addBtn(PX, 556, PW, 56, "Попробовать в игре с ботом", B_PRACTICE, done && !puz);
            addBtn(PX, 622, 254, 56, "Следующий", B_NEXT);
            addBtn(PX + 266, 622, 254, 56, "К списку", B_LESSONS);
            if (done && !puz) focus = 2;
            break;
        }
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
    rated = withBot && forcedSide < 0;
    note.clear();
    botAt = 0;
    seenMoves = 0;
    animAt = 0;
    overAt = 0;
    pendingResult = false;
    if (withBot) humanWhite = forcedSide >= 0 ? forcedSide == 0 : colorChoice == 0 || (colorChoice == 2 && (SDL_GetTicks() & 1));
    game.reset(startPos);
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
    if (game.over()) rateGame();
    rebuild();
}

static void startLesson(int i) {
    lessonIdx = i;
    learnCat = catOf(i);
    seenMoves = 0;
    animAt = 0;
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
    replyAt = L.white ? 0 : SDL_GetTicks() + 4000;
    scr = UiScreen::Lesson;
    rebuild();
}
static bool lessonOver() { return lessonStep >= (int)lineMoves.size(); }
static std::string describe(const std::string& m) { // "Конь g1 → f3"
    const char* names[7] = {"", "Пешка", "Конь", "Слон", "Ладья", "Ферзь", "Король"};
    const ch::Position& p = game.current();
    int from = (m[1] - '1') * 8 + (m[0] - 'a'), to = (m[3] - '1') * 8 + (m[2] - 'a');
    int t = std::abs(p.sq[from]);
    if (t == ch::KING && std::abs((to & 7) - (from & 7)) == 2) return "Рокировка: король " + m.substr(0, 2) + " → " + m.substr(2, 2);
    return std::string(names[t]) + " " + m.substr(0, 2) + " → " + m.substr(2, 2) + (p.sq[to] ? " (взятие)" : "");
}
static void lessonAdvance() {
    lessonStep++;
    selectSquare(-1);
    if (lessonOver()) {
        coach = std::string(LESSONS[lessonIdx].puzzle ? "Решено! " : "Пройдено! ") + LESSONS[lessonIdx].outro;
        prof.done |= 1LL << lessonIdx;
        saveProfile();
    }
    rebuild();
}
static void lessonTry(const ch::Move& m) {
    std::string uci = ch::squareName(m.from) + ch::squareName(m.to);
    ch::Position n = game.current().apply(m);
    std::vector<ch::Move> r;
    n.legalMoves(r);
    bool mate = r.empty() && n.inCheck(); // любой мат засчитывается
    if (uci != lineMoves[lessonStep] && !mate) {
        coach = "Не тот ход. Попробуйте ещё раз.";
        selectSquare(-1);
        return;
    }
    coach = "Верно! " + lineTexts[lessonStep];
    game.play(m);
    hint = false;
    if (mate) lessonStep = (int)lineMoves.size() - 1;
    lessonAdvance();
    if (!lessonOver()) replyAt = SDL_GetTicks() + 1500;
}
static void lessonReply() {
    replyAt = 0;
    if (lessonOver()) return;
    for (auto& m : game.legal())
        if (ch::squareName(m.from) + ch::squareName(m.to) == lineMoves[lessonStep]) {
            coach = "Соперник: " + describe(lineMoves[lessonStep]) + ". " + lineTexts[lessonStep];
            game.play(m);
            lessonAdvance();
            return;
        }
}
static void botMove() {
    botAt = 0;
    int ms = prof.level > 2000 ? 3000 : 2000;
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
        if (cand[0].promo && scr == UiScreen::Lesson) { // в уроке всегда ферзь
            for (auto& c : cand)
                if (c.promo == ch::QUEEN) { lessonTry(c); return; }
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

static void showEdit() {
    edit.castle = 0;
    if (edit.sq[4] == ch::KING) edit.castle |= (edit.sq[7] == ch::ROOK ? 1 : 0) | (edit.sq[0] == ch::ROOK ? 2 : 0);
    if (edit.sq[60] == -ch::KING) edit.castle |= (edit.sq[63] == -ch::ROOK ? 4 : 0) | (edit.sq[56] == -ch::ROOK ? 8 : 0);
    edit.ep = -1;
    game.reset(edit);
    seenMoves = 0;
    animAt = 0;
}
static void place(int s) {
    if (s < 0) return;
    editMsg.clear();
    if (std::abs(brush) == ch::PAWN && (s < 8 || s >= 56)) { editMsg = "Пешку нельзя ставить на крайний ряд"; return; }
    if (edit.sq[s] == brush) edit.sq[s] = 0;
    else {
        if (std::abs(brush) == ch::KING)
            for (int i = 0; i < 64; i++) if (edit.sq[i] == brush) edit.sq[i] = 0; // король только один
        edit.sq[s] = (int8_t)brush;
    }
    showEdit();
}
static void playEdit(bool withBot) {
    int wk = -1, bk = -1;
    for (int i = 0; i < 64; i++) {
        if (edit.sq[i] == ch::KING) wk = i;
        if (edit.sq[i] == -ch::KING) bk = i;
    }
    std::vector<ch::Move> v;
    edit.legalMoves(v);
    if (wk < 0 || bk < 0) editMsg = "Поставьте обоих королей";
    else if (edit.attacked(edit.whiteToMove ? bk : wk, edit.whiteToMove)) editMsg = "Король уже под боем: измените позицию или очередь хода";
    else if (v.empty() || edit.insufficientMaterial()) editMsg = "В этой позиции партия уже окончена";
    else {
        startPos = edit;
        forcedSide = withBot ? editSide : -1;
        startGame(0, withBot);
    }
}

// ---------------------------------------------------------------- разбор партии
struct MoveInfo { int kind; ch::Move best; std::string san, bestSan; };
static const char* const KIND[10] = {"Блестящий", "Лучший", "Отличный", "Хороший", "Теория", "Вынужденный", "Неточность", "Упущение", "Ошибка", "Зевок"};
static const char* const MARK[10] = {"!!", "★", "!", "✓", "≡", "→", "?!", "✕", "?", "??"};
static const RGBA KCOL[10] = {{27, 172, 166, 255}, {129, 182, 76, 255}, {92, 139, 176, 255}, {150, 175, 139, 255}, {168, 136, 101, 255},
                              {120, 120, 130, 255}, {240, 193, 92, 255}, {238, 107, 85, 255}, {230, 145, 44, 255}, {202, 52, 49, 255}};
static ch::Game full;
static std::vector<int> evals;
static std::vector<ch::Move> bests;
static std::vector<MoveInfo> info;
static int ply = 0, cnt[2][10];
static float accuracy[2];

static float winProb(int cp) { return 1.0f / (1.0f + std::exp(-std::max(-3000, std::min(3000, cp)) / 250.0f)); }
static void showPly(int p) {
    p = std::max(0, std::min((int)full.moves().size(), p));
    game = full;
    while ((int)game.moves().size() > p) game.undo();
    if (p != ply + 1) seenMoves = game.moves().size(); // анимация только вперёд
    ply = p;
}
static void startReview() {
    full = game;
    evals.clear();
    bests.clear();
    info.clear();
    dlg = D_NONE;
    pendingResult = false;
    ply = -5;
    flipped = vsBot && !humanWhite;
    showPly(0);
    scr = UiScreen::Review;
    rebuild();
}
static bool inBook(size_t n) { // совпадают ли первые n ходов с каким-то уроком
    if (full.positions()[0].fen() != ch::Position::start().fen()) return false;
    std::string played;
    for (size_t i = 0; i < n; i++) played += ch::squareName(full.moves()[i].from) + ch::squareName(full.moves()[i].to);
    for (int l = 0; l < NLESSONS; l++) {
        if (LESSONS[l].fen) continue;
        std::string line;
        for (const char* c = LESSONS[l].line; *c; c++)
            if (c == LESSONS[l].line || c[-1] == '|') line.append(c, 4);
        if (line.compare(0, played.size(), played) == 0) return true;
    }
    return false;
}
static void finishReview() {
    std::memset(cnt, 0, sizeof cnt);
    float sum[2] = {0, 0};
    int num[2] = {0, 0};
    for (size_t i = 0; i < full.moves().size(); i++) {
        const ch::Position& p = full.positions()[i];
        const ch::Position& q = full.positions()[i + 1];
        ch::Move m = full.moves()[i], b = bests[i];
        float before = winProb(evals[i]), after = winProb(-evals[i + 1]);
        float drop = m == b ? 0 : std::max(0.0f, before - after);
        std::vector<ch::Move> legal, reply;
        p.legalMoves(legal);
        q.legalMoves(reply);
        // жертва: фигуру можно забрать с выгодой для соперника
        const int val[7] = {0, 1, 3, 3, 5, 9, 0};
        int moved = val[std::abs(p.sq[m.from])], got = val[std::abs(p.sq[m.to])];
        bool defended = q.attacked(m.to, p.whiteToMove), sacrifice = false;
        for (auto& r : reply)
            if (r.to == m.to && moved >= 3 && moved - got >= 2 && (!defended || val[std::abs(q.sq[r.from])] < moved)) sacrifice = true;
        int k;
        if (legal.size() == 1) k = 5;
        else if (i < 16 && inBook(i + 1)) k = 4;
        else if (sacrifice && drop < 0.02f && after > 0.45f && before < 0.95f) k = 0;
        else if (drop < 0.01f) k = 1;
        else if (drop < 0.02f) k = 2;
        else if (drop < 0.05f) k = 3;
        else if (i && info[i - 1].kind >= 8 && drop >= 0.1f && after > 0.4f) k = 7;
        else if (drop < 0.10f) k = 6;
        else if (drop < 0.20f) k = 8;
        else k = 9;
        info.push_back({k, b, full.sans()[i], p.san(b)});
        int side = p.whiteToMove ? 0 : 1;
        cnt[side][k]++;
        sum[side] += std::max(0.0f, std::min(100.0f, 103.17f * std::exp(-4.354f * drop) - 3.17f));
        num[side]++;
    }
    for (int c = 0; c < 2; c++) accuracy[c] = num[c] ? sum[c] / num[c] : 0;
}
static void reviewStep() { // одна позиция за кадр, чтобы экран не зависал
    if (scr != UiScreen::Review || evals.size() >= full.positions().size()) return;
    ch::Move best;
    int v = bot::analyse(full.positions()[evals.size()], 200, best);
    evals.push_back(v);
    bests.push_back(best);
    if (evals.size() == full.positions().size()) finishReview();
}
static void loadTrack();
static void activate(int id) {
    if (id >= B_BRUSH0 && id <= B_BRUSH0 + 12) {
        int i = id - B_BRUSH0;
        brush = i == 12 ? 0 : (i < 6 ? i + 1 : -(i - 5));
        int f = focus;
        rebuild();
        focus = f;
        return;
    }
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
    if (id >= B_SET0 && id < B_SET0 + 4) {
        pieceSet = id - B_SET0;
        buildPieces();
        saveSettings();
        int f = focus;
        rebuild();
        focus = f;
        return;
    }
    if (id >= B_CAT0 && id < B_CAT0 + 4) { learnCat = id - B_CAT0; rebuild(); return; }
    if (id >= B_LESSON0 && id < B_LESSON0 + NLESSONS) { startLesson(id - B_LESSON0); return; }
    switch (id) {
        case B_REVIEW: startReview(); break;
        case B_PREV: showPly(ply - 1); break;
        case B_STEP: showPly(ply + 1); break;
        case B_EDITOR: showEdit(); editMsg.clear(); panelMode = false; gotoScreen(UiScreen::Editor); break;
        case B_CLEAR: case B_INIT: case B_TURN: case B_SIDE: {
            if (id == B_CLEAR) for (int i = 0; i < 64; i++) edit.sq[i] = 0;
            if (id == B_INIT) edit = ch::Position::start();
            if (id == B_TURN) edit.whiteToMove = !edit.whiteToMove;
            if (id == B_SIDE) editSide ^= 1;
            editMsg.clear();
            showEdit();
            int f = focus;
            rebuild();
            focus = f;
            break;
        }
        case B_PLAYF: playEdit(false); break;
        case B_PLAYB: playEdit(true); break;
        case B_PRACTICE:
            startPos = game.current();
            forcedSide = LESSONS[lessonIdx].white ? 0 : 1;
            startGame(0, true);
            note = "Тренировка дебюта: без рейтинга";
            break;
        case B_BOT: gotoScreen(UiScreen::BotSetup); break;
        case B_LEARN: learnCat = -1; gotoScreen(UiScreen::Learn); break;
        case B_LESSONS: gotoScreen(UiScreen::Learn); break;
        case B_CATBACK: learnCat = -1; rebuild(); break;
        case B_MUSIC: {
            if (!musicOn) { musicOn = true; track_ = 0; loadTrack(); }
            else if (track_ < 2) { track_++; loadTrack(); }
            else musicOn = false;
            saveSettings();
            int f = focus;
            rebuild();
            focus = f;
            break;
        }
        case B_PROFILE: gotoScreen(UiScreen::Profile); break;
        case B_COLOR: case B_TIME: {
            if (id == B_COLOR) colorChoice = (colorChoice + 1) % 3;
            else timeChoice = (timeChoice + 1) % 4;
            int f = focus;
            rebuild();
            focus = f;
            break;
        }
        case B_START: startPos = ch::Position::start(); forcedSide = -1; startGame(TIMES[timeChoice], true); break;
        case B_HINT: hint = true; break;
        case B_RESTART: startLesson(lessonIdx); break;
        case B_NEXT: startLesson((lessonIdx + 1) % NLESSONS); break;
        case B_FRIEND: gotoScreen(UiScreen::FriendTime); break;
        case B_THEMES: gotoScreen(UiScreen::Themes); break;
        case B_EXIT: running = false; break;
        case B_BACK_MAIN:
        case B_THEME_BACK: gotoScreen(UiScreen::Main); break;
        case B_FREE: startPos = ch::Position::start(); forcedSide = -1; startGame(0); break;
        case B_T10: startPos = ch::Position::start(); forcedSide = -1; startGame(600); break;
        case B_T5: startPos = ch::Position::start(); forcedSide = -1; startGame(300); break;
        case B_T1: startPos = ch::Position::start(); forcedSide = -1; startGame(60); break;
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
            dlg = D_NONE;
            selectSquare(-1);
            rebuild();
            break;
        case B_NO: dlg = D_NONE; rebuild(); break;
        case B_VIEW: dlg = D_NONE; rebuild(); break;
        case B_REMATCH: startGame(timeSec, vsBot); break;
        default: break;
    }
}

static void setElo(int elo) {
    elo = (elo + 25) / 50 * 50;
    prof.level = std::max(bot::ELO_MIN, std::min(bot::ELO_MAX, elo));
}
static void dragSlider(int x) {
    setElo(bot::ELO_MIN + std::max(0, std::min(560, x - 360)) * (bot::ELO_MAX - bot::ELO_MIN) / 560);
}
static void release() {
    if (dragging) saveProfile();
    dragging = false;
}
static void tapAt(int x, int y) {
    padMode = false;
    if (scr == UiScreen::Main && x >= 470 && x <= 720 && y >= 30 && y <= 185) { pokeAt = SDL_GetTicks(); return; }
    if (scr == UiScreen::BotSetup && x >= 330 && x <= 950 && y >= 245 && y <= 325) {
        dragging = true;
        dragSlider(x);
        return;
    }
    for (size_t i = 0; i < btns.size(); i++) {
        const SDL_Rect& r = btns[i].r;
        if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) {
            if (btns[i].enabled) { focus = (int)i; activate(btns[i].id); }
            return;
        }
    }
    if (scr == UiScreen::Editor) place(pointToSq(x, y));
    else if ((scr == UiScreen::Game || scr == UiScreen::Lesson) && dlg == D_NONE) tapSquare(pointToSq(x, y));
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
    if (scr == UiScreen::Main) {
        if (b == P_LEFT) moveFocus(-1);
        if (b == P_RIGHT) moveFocus(1);
        if (b == P_UP) moveFocus(-2);
        if (b == P_DOWN) moveFocus(2);
        if (b != P_A) return;
    }
    if (scr == UiScreen::Review) {
        if (b == P_LEFT) showPly(ply - 1);
        if (b == P_RIGHT || b == P_A) showPly(ply + 1);
        if (b == P_B) gotoScreen(UiScreen::Main);
        return;
    }
    if (scr == UiScreen::Editor) {
        if (b == P_Y) panelMode = !panelMode;
        else if (b == P_B) { if (panelMode) panelMode = false; else gotoScreen(UiScreen::Main); }
        else if (b == P_L || b == P_R) {
            int i = brush > 0 ? brush - 1 : brush < 0 ? 5 - brush : 12;
            activate(B_BRUSH0 + (i + (b == P_R ? 1 : 12)) % 13);
        } else if (panelMode) {
            if (b == P_UP || b == P_LEFT) moveFocus(-1);
            if (b == P_DOWN || b == P_RIGHT) moveFocus(1);
            if (b == P_A) activate(btns[focus].id);
        } else {
            if (b == P_UP) moveCursor(0, -1);
            if (b == P_DOWN) moveCursor(0, 1);
            if (b == P_LEFT) moveCursor(-1, 0);
            if (b == P_RIGHT) moveCursor(1, 0);
            if (b == P_A) place(cursorSq);
            if (b == P_X) { int keep = brush; brush = 0; place(cursorSq); brush = keep; }
        }
        return;
    }
    if (scr == UiScreen::BotSetup) {
        int d = b == P_LEFT ? -50 : b == P_RIGHT ? 50 : b == P_L ? -200 : b == P_R ? 200 : 0;
        if (d) { setElo(prof.level + d); saveProfile(); return; }
    }
    if (scr == UiScreen::Learn && learnCat >= 0 && b == P_B) { learnCat = -1; rebuild(); return; }
    switch (b) {
        case P_UP: boardMode ? moveCursor(0, -1) : moveFocus(-1); break;
        case P_DOWN: boardMode ? moveCursor(0, 1) : moveFocus(1); break;
        case P_LEFT: boardMode ? moveCursor(-1, 0) : (dlg != D_NONE ? moveFocus(-1) : void()); break;
        case P_RIGHT: boardMode ? moveCursor(1, 0) : (dlg != D_NONE ? moveFocus(1) : void()); break;
        case P_A:
            if (lesson && lessonOver() && !LESSONS[lessonIdx].puzzle) activate(B_PRACTICE);
            else if (boardMode) tapSquare(cursorSq);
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
        case P_X: if (boardMode && (!lesson || LESSONS[lessonIdx].puzzle)) activate(lesson ? B_HINT : B_UNDO); break;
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
    if (focused && padMode) {
        // рамка фокуса плавно переезжает между кнопками
        static float f[4];
        const int to[4] = {b.r.x, b.r.y, b.r.w, b.r.h};
        for (int i = 0; i < 4; i++) f[i] += (to[i] - f[i]) * 0.3f;
        fillRR((int)f[0] - 4, (int)f[1] - 4, (int)f[2] + 8, (int)f[3] + 8, 16, withA(t.accent, 200));
    }
    fillRR(b.r.x, b.r.y + 4, b.r.w, b.r.h, 14, {0, 0, 0, 45});
    fillRR(b.r.x, b.r.y, b.r.w, b.r.h, 14, base);
    if (b.selected) fillRR(b.r.x, b.r.y, 8, b.r.h, 4, t.accent);
    RGBA tc = b.enabled ? t.text : withA(t.dim, 170);
    int cx = b.r.x + b.r.w / 2, cy = b.r.y + b.r.h / 2;
    if (b.piece) {
        drawPiece(scr == UiScreen::Editor ? b.piece : game.current().whiteToMove ? b.piece : -b.piece, cx, cy, scr == UiScreen::Editor ? 78 : 110);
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
    drawText(std::string(white ? "Белые" : "Чёрные") + (!vsBot ? "" : white == humanWhite ? " - вы" : std::string(" - ") + bot::levelName(prof.level) + " " + std::to_string(prof.level)), 26, t.text, PX + 68, y + 30);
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
    fillRR(BX - 10, BY - 4, 8 * SQ + 20, 8 * SQ + 20, 14, {0, 0, 0, 70});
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
    Uint32 now = SDL_GetTicks();
    float k = animAt ? std::min(1.0f, (now - animAt) / 230.0f) : 1.0f;
    float e = 1 - (1 - k) * (1 - k) * (1 - k);
    int rookFrom = -1, rookTo = -1;
    bool moving = k < 1 && !game.moves().empty();
    if (moving && std::abs(pos.sq[lastTo]) == ch::KING && std::abs((lastTo & 7) - (lastFrom & 7)) == 2) {
        rookFrom = lastTo > lastFrom ? lastFrom + 3 : lastFrom - 4;
        rookTo = (lastFrom + lastTo) / 2;
    }
    for (int s = 0; s < 64; s++) {
        if (moving && (s == lastTo || s == rookTo)) continue;
        SDL_Rect r = sqRect(s);
        drawPiece(pos.sq[s], r.x + SQ / 2, r.y + SQ / 2 + 2);
    }
    if (moving) {
        const ch::Position& prev = game.positions()[game.positions().size() - 2];
        auto slide = [&](int piece, int from, int to) {
            SDL_Rect a = sqRect(from), z = sqRect(to);
            int lift = (int)(std::sin(k * 3.14159f) * 7);
            drawPiece(piece, a.x + (int)((z.x - a.x) * e) + SQ / 2, a.y + (int)((z.y - a.y) * e) + SQ / 2 + 2, 100 + lift);
        };
        SDL_Rect z = sqRect(lastTo);
        drawPiece(prev.sq[lastTo], z.x + SQ / 2, z.y + SQ / 2 + 2, 100 - (int)(40 * e), (int)(255 * (1 - e)));
        if (rookFrom >= 0) slide(prev.sq[rookFrom], rookFrom, rookTo);
        slide(prev.sq[lastFrom], lastFrom, lastTo);
    }
    // значки мата и ничьей на королях
    if (game.over() && overAt && now - overAt > 250) {
        float p = std::min(1.0f, (now - overAt - 250) / 300.0f);
        int rad = (int)(19 * (p + std::sin(p * 3.14159f) * 0.3f));
        bool draw = game.result() == ch::Result::Draw;
        for (int s = 0; s < 64; s++) {
            if (std::abs(pos.sq[s]) != ch::KING || rad < 2) continue;
            bool win = !draw && (pos.sq[s] > 0) == (game.result() == ch::Result::WhiteWins);
            RGBA c = draw ? RGBA{125, 125, 130, 255} : win ? RGBA{105, 170, 70, 255} : RGBA{215, 60, 55, 255};
            SDL_Rect r = sqRect(s);
            int cx = r.x + SQ - 14, cy = r.y + 14;
            fillCircle(cx, cy, rad + 3, {255, 255, 255, 255});
            fillCircle(cx, cy, rad, c);
            if (p > 0.6f) drawText(draw ? "½" : win ? "♛" : game.reason() == ch::Reason::Checkmate ? "#" : "✕", 24, {255, 255, 255, 255}, cx, cy, 1);
        }
    }
    // подсказки ходов
    for (auto& m : selMoves) {
        SDL_Rect r = sqRect(m.to);
        bool cap = pos.sq[m.to] != 0 || (std::abs(pos.sq[m.from]) == ch::PAWN && (m.from & 7) != (m.to & 7));
        if (cap) ringCircle(r.x + SQ / 2, r.y + SQ / 2, 38, 6, {20, 20, 20, 90});
        else fillCircle(r.x + SQ / 2, r.y + SQ / 2, 13, {20, 20, 20, 80});
    }
    if (scr == UiScreen::Lesson && !replyAt && !lessonOver() && (hint || !LESSONS[lessonIdx].puzzle)) {
        const std::string& h = lineMoves[lessonStep];
        SDL_Rect a = sqRect((h[1] - '1') * 8 + (h[0] - 'a')), z = sqRect((h[3] - '1') * 8 + (h[2] - 'a'));
        float x1 = a.x + 40, y1 = a.y + 40, x2 = z.x + 40, y2 = z.y + 40;
        float len = std::hypot(x2 - x1, y2 - y1), ux = (x2 - x1) / len, uy = (y2 - y1) / len;
        setc({45, 160, 85, 215});
        for (float d = 14; d < len - 6; d += 1) { // древко, затем наконечник
            float half = d < len - 34 ? 7 : (len - 6 - d) * 0.75f;
            SDL_RenderDrawLine(ren, (int)(x1 + ux * d - uy * half), (int)(y1 + uy * d + ux * half),
                               (int)(x1 + ux * d + uy * half), (int)(y1 + uy * d - ux * half));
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
    std::vector<std::string> sans = game.sans();
    if (!sans.empty() && !game.positions()[0].whiteToMove) sans.insert(sans.begin(), "…");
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
    int bx = 360, by = 300, w = 560, h = 190;
    if (dlg == D_RESULT) {
        float k = std::min(1.0f, (SDL_GetTicks() - dlgAt) / 320.0f);
        float e = 1 - (1 - k) * (1 - k) * (1 - k);
        int y = 160 + (int)((1 - e) * 70);
        Uint8 a = (Uint8)(255 * e);
        bool draw = game.result() == ch::Result::Draw;
        bool whiteWon = game.result() == ch::Result::WhiteWins;
        RGBA head = draw ? RGBA{110, 112, 120, 255} : (vsBot && whiteWon != humanWhite) ? RGBA{190, 65, 60, 255} : RGBA{110, 160, 70, 255};
        RGBA white = {255, 255, 255, a};
        fillRR(320, y + 8, 640, 330, 22, {0, 0, 0, (Uint8)(a / 3)});
        fillRR(320, y, 640, 330, 22, withA(t.panel, a));
        fillRR(320, y, 640, 100, 22, withA(head, a));
        std::string title = draw ? "Ничья" : vsBot ? (whiteWon == humanWhite ? "Вы победили!" : "Вы проиграли") : (whiteWon ? "Белые победили!" : "Чёрные победили!");
        drawText(title, 40, white, 640, y + 38, 1);
        drawText(resultText(), 19, white, 640, y + 77, 1);
        drawPiece(ch::KING, 470, y + 160, 100, a);
        drawPiece(-ch::KING, 810, y + 160, 100, a);
        drawText(draw ? "½ : ½" : whiteWon ? "1 : 0" : "0 : 1", 44, withA(t.text, a), 640, y + 160, 1);
        if (vsBot) drawText(note.empty() ? "Без рейтинга" : note, 22, withA(t.accent, a), 640, y + 220, 1);
        return;
    }
    fillRR(bx, by - 40, w, h + 20, 20, t.panel);
    std::string msg;
    if (dlg == D_RESIGN) msg = std::string(game.current().whiteToMove ? "Белые" : "Чёрные") + " сдаются?";
    if (dlg == D_DRAW) msg = "Ничья по согласию игроков?";
    if (dlg == D_MENU) msg = "Выйти в меню? Партия будет потеряна.";
    drawText(msg, 30, t.text, bx + w / 2, by + 10, 1);
    if (dlg == D_MENU && rated) drawText("Будет засчитано поражение", 20, t.dim, bx + w / 2, by + 52, 1);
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
        if (dlg != D_RESULT || SDL_GetTicks() - dlgAt > 320)
            for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], (int)i == focus);
    }
}

static void drawWrapped(const std::string& s, int size, RGBA c, int x, int y, int maxW);
static void drawMain() {
    const UiTheme& t = TH();
    // шахматный узор на фоне
    for (int y = 0; y < 9; y++)
        for (int x = 0; x < 16; x++)
            if ((x + y) % 2) fillRect(x * 80, y * 80, 80, 80, withA(t.text, (Uint8)(x > 8 ? 10 : 5)));
    drawText("♞", 96, t.accent, 60, 96);
    drawText("ШАХМАТЫ", 70, t.text, 160, 88);
    drawText("Думай на ход вперёд", 22, t.dim, 164, 143);
    const char* icons[6] = {"♞", "♟♟", "♝", "♛", "♚", "◧"};
    float age = (SDL_GetTicks() - fadeAt) / 1000.0f;
    for (size_t i = 0; i < btns.size(); i++) {
        float k = std::max(0.0f, std::min(1.0f, (age - i * 0.05f) / 0.3f));
        int off = (int)((1 - k) * (1 - k) * 40); // плитки выезжают по очереди
        SDL_Rect r = btns[i].r;
        r.y += off;
        bool f = padMode && (int)i == focus, big = r.h > 120;
        fillRR(r.x, r.y + 6, r.w, r.h, 20, {0, 0, 0, 60});
        if (f) fillRR(r.x - 4, r.y - 4, r.w + 8, r.h + 8, 23, t.accent);
        fillRR(r.x, r.y, r.w, r.h, 20, t.panel);
        fillRR(r.x + 20, r.y + r.h - 6, r.w - 40, 4, 2, withA(t.accent, 160));
        drawText(icons[i], big ? 62 : 40, t.accent, r.x + 24, r.y + (big ? 52 : 46));
        int tx = big ? r.x + 24 : r.x + 88;
        drawText(btns[i].label, big ? 30 : 26, t.text, tx, r.y + (big ? 112 : 36));
        drawText(btns[i].sub, 17, t.dim, tx, r.y + (big ? 142 : 68));
    }
    fillRR(750, 40, 470, 618, 28, t.panel);
    fillRR(750, 40, 470, 150, 28, withA(t.accent, 45));
    drawAvatar(985, 225, 230);
    drawText("Тренер", 34, t.text, 985, 385, 1);
    static const char* tips[4] = {"Сначала выведите коней и слонов, потом атакуйте.", "Сделайте рокировку пораньше: королю нужен дом.",
                                  "Перед ходом спросите: что хочет соперник?", "Пешки в центре дают фигурам простор."};
    fillRR(780, 425, 410, 130, 18, t.panel2);
    drawWrapped(tips[(SDL_GetTicks() / 8000) % 4], 22, t.text, 804, 462, 362);
    int solved = 0;
    for (int i = 0; i < NLESSONS; i++) solved += (prof.done >> i) & 1;
    drawText("Уроки: " + std::to_string(solved) + " из " + std::to_string(NLESSONS), 20, t.dim, 985, 590, 1);
    fillRR(805, 615, 360, 8, 4, t.panel2);
    if (solved) fillRR(805, 615, 360 * solved / NLESSONS, 8, 4, t.accent);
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
    drawTitleScreen("Оформление и звук", "Цвета доски и набор фигур");
    for (size_t i = 0; i < btns.size(); i++) {
        drawButton(btns[i], (int)i == focus);
        const SDL_Rect& r = btns[i].r;
        int id = btns[i].id;
        if (id >= B_THEME0 && id < B_THEME0 + NTHEMES) {
            const UiTheme& tt = THEMES[id - B_THEME0];
            int x = r.x + r.w - 90, y = r.y + 14;
            for (int k = 0; k < 4; k++) fillRect(x + (k % 2) * 20, y + (k / 2) * 20, 20, 20, ((k % 2) ^ (k / 2)) ? tt.dark : tt.light);
            fillCircle(x + 62, y + 20, 12, tt.accent);
        }
        if (id >= B_SET0 && id < B_SET0 + 4)
            for (int k = 0; k < 2; k++) {
                SDL_Rect d = {r.x + r.w - 110 + k * 50, r.y + 10, 48, 48};
                if (id == B_SET0) d = {d.x + 4, d.y - 2, 40, 52};
                SDL_RenderCopy(ren, previewTex[id - B_SET0][k], nullptr, &d);
            }
    }
}
static void drawBotSetup() {
    const UiTheme& t = TH();
    drawTitleScreen("Игра с ботом", "Проведите по шкале, чтобы выбрать силу");
    static float knob = 0;
    float to = 360 + 560.0f * (prof.level - bot::ELO_MIN) / (bot::ELO_MAX - bot::ELO_MIN);
    knob = knob == 0 ? to : knob + (to - knob) * 0.3f;
    int x = (int)knob;
    drawText(std::to_string(prof.level), 64, t.accent, 640, 180, 1);
    drawText(bot::levelName(prof.level), 24, t.text, 640, 232, 1);
    fillRR(360, 280, 560, 10, 5, t.panel2);
    fillRR(360, 280, std::max(10, x - 360), 10, 5, t.accent);
    fillCircle(x, 287, 22, {0, 0, 0, 60});
    fillCircle(x, 285, dragging ? 23 : 20, t.accent);
    fillCircle(x, 285, 9, t.panel);
    drawText("200", 18, t.dim, 360, 325);
    drawText("2500", 18, t.dim, 920, 325, 2);
    for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], (int)i == focus);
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
    const Lesson& L = LESSONS[lessonIdx];
    drawBoard();
    drawText(L.name, 30, t.accent, PX + PW / 2, 60, 1);
    fillRR(PX, 90, PW, 185, 16, t.panel);
    drawAvatar(PX + 62, 150, 80);
    drawText("Тренер", 18, t.dim, PX + 62, 212, 1);
    drawWrapped(coach, 20, t.text, PX + 122, 116, PW - 140);
    fillRR(PX, 288, PW, 188, 16, t.panel2);
    std::string head = "Урок окончен", body = L.puzzle ? "Откройте следующую задачу." : "Нажмите «Попробовать в игре»: бот продолжит с этой позиции.";
    if (!lessonOver()) {
        bool mine = game.current().whiteToMove == L.white;
        head = !mine ? "Ход соперника..." : L.puzzle && !hint ? "Ваш ход: найдите его сами" : "Ваш ход: " + describe(lineMoves[lessonStep]);
        body = !mine ? "" : L.puzzle && !hint ? L.intro : !L.puzzle ? "Зачем: " + lineTexts[lessonStep] : "Сделайте ход по зелёной стрелке.";
    }
    drawText(head, 24, t.accent, PX + 20, 316);
    if (!body.empty()) drawWrapped(body, 20, t.text, PX + 20, 352, PW - 40);
    for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], lessonOver() && !L.puzzle && i == 2);
}
static void drawEditor() {
    const UiTheme& t = TH();
    drawBoard();
    drawText("Своя игра", 30, t.accent, PX + PW / 2, 44, 1);
    for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], panelMode && (int)i == focus);
    drawText(editMsg.empty() ? "Выберите фигуру и нажмите на клетку" : editMsg, 18, editMsg.empty() ? t.dim : t.accent, PX + PW / 2, 400, 1);
    drawText("Геймпад: Y - поле/панель, L и R - фигура, X - убрать", 16, t.dim, PX + PW / 2, 685, 1);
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

static void drawReview() {
    const UiTheme& t = TH();
    drawBoard();
    drawText("Разбор партии", 30, t.accent, PX + PW / 2, 40, 1);
    if (info.size() < full.moves().size()) {
        int w = (int)(440 * evals.size() / full.positions().size());
        drawText("Тренер изучает ходы...", 24, t.text, PX + PW / 2, 260, 1);
        fillRR(PX + 40, 300, 440, 14, 7, t.panel2);
        fillRR(PX + 40, 300, std::max(14, w), 14, 7, t.accent);
    } else {
        char buf[96];
        snprintf(buf, sizeof buf, "Точность: белые %.1f%%   чёрные %.1f%%", accuracy[0], accuracy[1]);
        drawText(buf, 22, t.text, PX + PW / 2, 80, 1);
        fillRR(PX, 105, PW, 90, 14, t.panel);
        if (ply > 0) {
            const MoveInfo& m = info[ply - 1];
            drawText(std::to_string((ply + 1) / 2) + (ply % 2 ? ". " : "... ") + m.san + " - " + KIND[m.kind], 26, KCOL[m.kind], PX + 20, 132);
            if (m.kind == 1 || m.kind == 0 || m.kind == 5) drawText("Сильнее хода нет", 19, t.dim, PX + 20, 170);
            else drawText("Лучше было: " + m.bestSan + " (" + ch::squareName(m.best.from) + " → " + ch::squareName(m.best.to) + ")", 19, t.dim, PX + 20, 170);
            SDL_Rect r = sqRect(full.moves()[ply - 1].to);
            fillCircle(r.x + SQ - 12, r.y + 12, 19, {255, 255, 255, 255});
            fillCircle(r.x + SQ - 12, r.y + 12, 17, KCOL[m.kind]);
            drawText(MARK[m.kind], 18, {255, 255, 255, 255}, r.x + SQ - 12, r.y + 12, 1);
        } else drawText("Листайте ходы стрелками", 22, t.dim, PX + 20, 150);
        drawText("Белые", 18, t.dim, PX + 90, 212, 1);
        drawText("Чёрные", 18, t.dim, PX + PW - 90, 212, 1);
        for (int k = 0; k < 10; k++) {
            int y = 242 + k * 34;
            drawText(std::to_string(cnt[0][k]), 22, KCOL[k], PX + 90, y, 1);
            drawText(KIND[k], 20, t.text, PX + PW / 2, y, 1);
            drawText(std::to_string(cnt[1][k]), 22, KCOL[k], PX + PW - 90, y, 1);
        }
    }
    for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], padMode && (int)i == focus);
}

// ---------------------------------------------------------------- Степан (вырезан из фото)
static SDL_Texture* stepanTex = nullptr;
static const int STW = 145, STH = 200;
static void loadStepan() {
    std::vector<Uint8> raw(STW * STH * 4);
    FILE* f = fopen((assetDir + "stepan.bin").c_str(), "rb");
    if (!f) return;
    size_t got = fread(raw.data(), 1, raw.size(), f);
    fclose(f);
    SDL_Surface* sf = got == raw.size() ? SDL_CreateRGBSurfaceWithFormat(0, STW, STH, 32, SDL_PIXELFORMAT_ABGR8888) : nullptr;
    if (!sf) return;
    for (int y = 0; y < STH; y++) std::memcpy((Uint8*)sf->pixels + y * sf->pitch, &raw[y * STW * 4], STW * 4);
    stepanTex = SDL_CreateTextureFromSurface(ren, sf);
    SDL_SetTextureBlendMode(stepanTex, SDL_BLENDMODE_BLEND);
    SDL_FreeSurface(sf);
}
static void drawStepan() { // живёт справа от заголовка; каждые 7 секунд новое занятие
    if (!stepanTex) return;
    const UiTheme& t = TH();
    Uint32 now = SDL_GetTicks();
    int act = (now / 7000) % 5; // 0 сидит, 1 гуляет, 2 играет, 3 спит, 4 выглядывает
    float s = (now % 7000) / 7000.0f, w = now / 1000.0f;
    int h = 140, wd = h * STW / STH, x = 560, y = 40;
    double angle = 0;
    if (act == 0) { h += (int)(std::sin(w * 2.5f) * 3); y = 180 - h; }
    if (act == 1) {
        x = 560 + (int)(std::sin(s * 6.283f) * 90);
        y -= (int)(std::fabs(std::sin(w * 7)) * 9);
        angle = std::sin(w * 7) * 7;
    }
    if (act == 3) { angle = -90; y = 70; }
    if (act == 4) { angle = std::sin(s * 6.283f * 2) * 16; x = 600; }
    if (now - pokeAt < 600) y -= (int)(std::sin((now - pokeAt) / 600.0f * 3.14159f) * 35);
    fillRR(x + 8, 176, wd - 16, 10, 5, {0, 0, 0, 70});
    SDL_Rect d = {x, y, wd, h};
    SDL_RenderCopyEx(ren, stepanTex, nullptr, &d, angle, nullptr, SDL_FLIP_NONE);
    if (act == 2) { // белая портативная приставка в руках
        int cx = x + wd / 2, cy = y + h * 62 / 100 + (int)(std::sin(w * 9) * 1.5f);
        fillRR(cx - 46, cy - 18, 92, 38, 14, {238, 238, 240, 255});
        fillRect(cx - 27, cy - 13, 54, 28, {20, 22, 30, 255});
        fillRect(cx - 18 + (int)(std::sin(w * 3) * 14) + 14, cy - 3, 6, 6, t.accent);
        fillCircle(cx - 37, cy - 6, 5, {60, 60, 66, 255});
        fillCircle(cx + 37, cy + 7, 5, {60, 60, 66, 255});
        for (int k = 0; k < 2; k++) fillCircle(cx + 34 + k * 7, cy - 7 + k * 4, 2, {60, 60, 66, 255});
    }
    if (act == 3)
        for (int k = 0; k < 3; k++) {
            float p = std::fmod(w * 0.5f + k / 3.0f, 1.0f);
            drawText("z", 16 + (int)(p * 14), withA(t.text, (Uint8)(255 * (1 - p))), x + wd + (int)(p * 30), 110 - (int)(p * 60), 1);
        }
}

// ---------------------------------------------------------------- отрисовка
// собственные фоны атмосферных тем
static void drawScenery() {
    float t = SDL_GetTicks() / 1000.0f;
    if (themeIdx == 5) { // каменная кладка и падающие листья
        for (int y = 0; y < SH; y += 48)
            for (int x = (y / 48 % 2) * -48; x < SW; x += 96) fillRR(x + 2, y + 2, 92, 44, 6, {140, 90, 160, (Uint8)(14 + (x * 7 + y) % 17)});
        for (int i = 0; i < 24; i++)
            fillRR((i * 173 + (int)(std::sin(t + i) * 30)) % SW, (int)(t * (18 + i % 5 * 6) + i * 97) % SH, 11, 7, 3, {226, 110, 80, 150});
    } else if (themeIdx == 6) { // водопад и светлячки
        fillRect(1225, 0, 55, SH, {70, 160, 220, 60});
        fillRect(0, 0, 30, SH, {70, 160, 220, 45});
        for (int i = 0; i < 40; i++) fillRect(i % 3 ? 1228 + i * 13 % 48 : 4 + i * 7 % 22, (int)(t * 260 + i * 61) % SH, 2, 26, {190, 240, 255, 110});
        for (int i = 0; i < 45; i++)
            fillCircle((i * 211) % SW, (i * 137) % SH + (int)(std::sin(t * 0.8f + i) * 14), 2 + i % 2, {110, 235, 240, (Uint8)(90 + 80 * std::sin(t * 1.5f + i))});
    } else if (themeIdx == 7) { // ели и снег
        for (int i = 0; i < 17; i++) {
            int x = i * 82, h = 90 + i * 37 % 80;
            for (int k = 0; k < h; k += 2) {
                int half = 4 + (k % (h / 3 + 1)) / 2 + k / 8;
                fillRect(x - half, SH - h + k, half * 2, 2, {15, 45, 55, 190});
            }
        }
        for (int i = 0; i < 80; i++)
            fillCircle((i * 191 + (int)(std::sin(t + i) * 18) + SW) % SW, (int)(t * (25 + i % 4 * 12) + i * 83) % SH, 1 + i % 3, {255, 255, 255, 150});
    }
}
static void renderFrame() {
    const UiTheme& t = TH();
    setc(t.bg);
    SDL_RenderClear(ren);
    for (int y = 0; y < SH; y += 8) fillRect(0, y, SW, 8, {0, 0, 0, (Uint8)(y * 60 / SH)}); // мягкий градиент
    drawScenery();
    switch (scr) {
        case UiScreen::Main: drawMain(); drawStepan(); break;
        case UiScreen::FriendTime: drawFriendTime(); break;
        case UiScreen::Themes: drawThemes(); break;
        case UiScreen::Game: drawGame(); break;
        case UiScreen::Lesson: drawLesson(); break;
        case UiScreen::Editor: drawEditor(); break;
        case UiScreen::Review: drawReview(); break;
        case UiScreen::Profile: drawProfile(); break;
        case UiScreen::BotSetup: drawBotSetup(); break;
        case UiScreen::Learn: drawTitleScreen("Обучение", learnCat < 0 ? "Выберите раздел" : CATS[learnCat]); for (size_t i = 0; i < btns.size(); i++) drawButton(btns[i], (int)i == focus); break;
    }
    if (fadeAt && SDL_GetTicks() - fadeAt < 220)
        fillRect(0, 0, SW, SH, withA(t.bg, (Uint8)(255 - (SDL_GetTicks() - fadeAt) * 255 / 220)));
    SDL_RenderPresent(ren);
}

// ---------------------------------------------------------------- анимации и музыка
static void playSound(int k);
static void track() {
    Uint32 now = SDL_GetTicks();
    static UiScreen last = UiScreen::Main;
    if (scr != last) { fadeAt = now; last = scr; }
    size_t n = game.moves().size();
    if (n != seenMoves) {
        animAt = n == seenMoves + 1 ? now : 0;
        if (n == seenMoves + 1) {
            const ch::Move& m = game.moves().back();
            const ch::Position& p = game.positions()[n - 1];
            bool take = p.sq[m.to] || (std::abs(p.sq[m.from]) == ch::PAWN && (m.from & 7) != (m.to & 7));
            playSound(game.over() ? 3 : game.current().inCheck() ? 2 : take ? 1 : 0);
        }
        seenMoves = n;
    }
    if (!game.over()) { overAt = 0; pendingResult = false; }
    else if (!overAt) { overAt = now; pendingResult = true; }
    if (pendingResult && scr == UiScreen::Game && dlg == D_NONE && now - overAt > 1100) {
        pendingResult = false;
        dlg = D_RESULT;
        dlgAt = now;
        rebuild();
    }
}
static SDL_AudioDeviceID audio = 0;
static Uint8* music = nullptr;
static Uint32 musicLen = 0, musicPos = 0;
static bool musicPlay = false;
static std::vector<Sint16> sfx[4], *voice = nullptr; // ход, взятие, шах, конец (моно)
static size_t voicePos = 0;
static void synth() {
    const int ms[4] = {90, 140, 260, 800};
    for (int k = 0; k < 4; k++) {
        int n = 32 * ms[k];
        unsigned seed = 7;
        for (int i = 0; i < n; i++) {
            float t = i / 32000.0f, v = 0;
            seed = seed * 1103515245 + 12345;
            float noise = ((seed >> 16) % 2000) / 1000.0f - 1;
            if (k == 0) v = (std::sin(t * 6.283f * 190) + noise * 0.5f) * std::exp(-t * 60);
            if (k == 1) v = (std::sin(t * 6.283f * 130) + noise) * std::exp(-t * 35);
            if (k == 2) v = std::sin(t * 6.283f * (t < 0.11f ? 660 : 880)) * std::exp(-std::fmod(t, 0.11f) * 14);
            if (k == 3) v = (std::sin(t * 6.283f * 392) + std::sin(t * 6.283f * 494) + std::sin(t * 6.283f * 587)) / 3 * std::exp(-t * 3.5f);
            sfx[k].push_back((Sint16)(std::max(-1.0f, std::min(1.0f, v * 0.7f)) * 16000));
        }
    }
}
static void mix(void*, Uint8* out, int len) {
    Sint16* o = (Sint16*)out;
    for (int i = 0; i < len / 4; i++) {
        int l = 0, r = 0;
        if (musicPlay && musicLen >= 4) {
            const Sint16* m = (const Sint16*)(music + musicPos);
            l = m[0];
            r = m[1];
            musicPos += 4;
            if (musicPos + 4 > musicLen) musicPos = 0;
        }
        if (voice && voicePos < voice->size()) {
            int v = (*voice)[voicePos++];
            l += v;
            r += v;
        }
        o[i * 2] = (Sint16)std::max(-32768, std::min(32767, l));
        o[i * 2 + 1] = (Sint16)std::max(-32768, std::min(32767, r));
    }
}
static void playSound(int k) {
    if (!audio) return;
    SDL_LockAudioDevice(audio);
    voice = &sfx[k];
    voicePos = 0;
    SDL_UnlockAudioDevice(audio);
}
static void loadTrack() {
    Uint8* data = nullptr;
    Uint32 len = 0;
    SDL_AudioSpec spec;
    if (!SDL_LoadWAV((assetDir + TRACK_FILES[track_]).c_str(), &spec, &data, &len)) len = 0;
    if (audio) SDL_LockAudioDevice(audio);
    Uint8* old = music;
    music = data;
    musicLen = len;
    musicPos = 0;
    if (audio) SDL_UnlockAudioDevice(audio);
    if (old) SDL_FreeWAV(old);
}
static void loadMusic() {
    synth();
    loadTrack();
    SDL_AudioSpec want;
    SDL_zero(want);
    want.freq = 32000;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = mix;
    audio = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
    if (audio) SDL_PauseAudioDevice(audio, 0);
}
static void updateMusic() {
    if (!audio) return;
    SDL_LockAudioDevice(audio);
    musicPlay = musicOn && scr != UiScreen::Game && scr != UiScreen::Lesson && scr != UiScreen::Editor && scr != UiScreen::Review;
    SDL_UnlockAudioDevice(audio);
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
static void demo() { // скриншоты для отладки на ПК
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
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_TIMER | SDL_INIT_AUDIO) != 0) return 1;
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
    loadMusic();
    loadStepan();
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
                case SDL_FINGERMOTION: if (dragging) dragSlider((int)(e.tfinger.x * SW)); break;
                case SDL_MOUSEMOTION:
                    if (dragging && e.motion.which != SDL_TOUCH_MOUSEID) {
                        float lx, ly;
                        SDL_RenderWindowToLogical(ren, e.motion.x, e.motion.y, &lx, &ly);
                        dragSlider((int)lx);
                    }
                    break;
                case SDL_FINGERUP: case SDL_MOUSEBUTTONUP: release(); break;
                case SDL_JOYBUTTONDOWN: padPress(e.jbutton.button); break;
                case SDL_JOYDEVICEADDED: SDL_JoystickOpen(e.jdevice.which); break;
                default: break;
            }
        }
        Uint32 now = SDL_GetTicks();
        tickClock((now - last) / 1000.0);
        last = now;
        reviewStep();
        track();
        updateMusic();
        renderFrame();
        // бот и ответы тренера: после кадра, чтобы было видно "Бот думает"
        if (scr == UiScreen::Lesson && replyAt && SDL_GetTicks() >= replyAt) lessonReply();
        if (botTurn() && dlg == D_NONE) {
            if (!botAt) botAt = SDL_GetTicks() + 450;
            else if (SDL_GetTicks() >= botAt) { botMove(); last = SDL_GetTicks(); }
        } else botAt = 0;
    }
    if (audio) SDL_CloseAudioDevice(audio);
    if (music) SDL_FreeWAV(music);
    freePieces();
    TTF_Quit();
    SDL_Quit();
#ifdef __SWITCH__
    romfsExit();
#endif
    return 0;
}
