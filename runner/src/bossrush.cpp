// Modo Boss Rush (8.5). Se desbloquea como los modos extra del juego: al terminar la historia con cualquier personaje
// (global.unlock_char = 1, lore 63; el truco "personajes desbloqueados" tambien lo activa). Aparece como "-Boss Rush-"
// debajo de "-Salir-" en el menu principal.
//
// Fidelidad: justo antes de cada pelea de la historia el juego guarda una copia completa del estado (quick_save_script ->
// boss_save.ini -> vvvd.dat, el archivo de "Reintentar"). El runner copia esa instantanea en save/bossrush/pC_bN.ini
// (C = personaje, N = numero del jefe en global.boss_N) cada vez que se llega a un jefe jugando normal. El Boss Rush
// "fiel" carga cada instantanea con los mismos scripts que "Reintentar": nivel, atributos, armas, hechizos y objetos
// son los que se tenian en ese encuentro. Si un jefe aun no esta grabado, se parte de la partida guardada mas avanzada
// de ese personaje con TODO el equipo (armas, armaduras, accesorios, almas y remates).
// Modo aleatorio: igual, pero el equipo se baraja (lo equipado se conserva para no romper la partida).
//
// Durante el Boss Rush los guardados van a un modo aislado de bgio: el juego cree que guarda, pero nada llega a la
// tarjeta, y al salir se olvida (las partidas del usuario no se tocan).
#include "runtime.h"
#include "bgio.h"
#include "gfx.h"
#include "debugtour.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace vs {
extern std::string gSaveDir;
extern int gRoomLoads;                    // runtime.cpp
bool isMenuRoomPub(const std::string& n);   // debugtour.cpp
void geomTouchObj(int obj); extern uint64_t gGeomEpoch;
extern void (*gRenameHook)(Game&, const std::string&, const std::string&);
extern void (*gViewDrawHook)(Game&);
void overlayBegin(Game& g);
void overlaySize(int& w, int& h);
void overlayRect(float x1, float y1, float x2, float y2, uint32_t bgr, float alpha);
void overlayText(Game& g, double x, double y, const std::string& s, double scale, uint32_t bgr, double alpha);

extern void (*gLogroToast)(const std::string&);   // debugtour.cpp: aviso en pantalla
#ifdef VS_TRUCOS
static const bool kTrucos = true;
#else
static const bool kTrucos = false;
#endif
namespace {
struct BossDef { int n; const char* name; const char* room; const char* obj; const char* pre; char ent = 'O'; };
// ent (solo sin instantanea): 'O' junto al jefe o arriba al centro; 'L' / 'R' puerta izquierda / derecha de la sala;
// 'X' solo con estado grabado (su escena de historia necesita mas que unas banderas: sin grabar se salta).
// Probado en PC (20-11, volviendo al titulo entre jefes): 18 de 20 funcionan sin grabar; Ruckjahl y Dhistahn poseido
// solo con su grabacion.
// Orden aproximado de la historia. pre: banderas para llegar al jefe sin instantanea ("var=valor,...")
const BossDef kBosses[] = {
    {1, "Azudor", "outer_slum_7", "azudor", "boss_10=1"},
    {10, "Yeti", "outer_slum_7", "yeti", "boss_1=0,prison_lost=0"},
    {2, "Tagu", "grave_9", "tagu", ""},
    {3, "Ruckjahl", "grave_18", "ruckjahl_head", "", 'X'},
    {4, "Shu", "garden_7", "shu", "scene_check_32=1"},
    {5, "Dhistahn", "sewer_13", "dhistahn", "", 'R'},
    {18, "Lozzo", "sewer_4", "lozzo", ""},
    {15, "El Cuervo", "lost_4", "raven", "", 'R'},
    {14, "Magus", "west_5", "magus", "boss_8=1"},
    {6, "Jahzracht", "temple_16", "jahzracht", "scene_check_59=1"},
    {7, "Dhistahn poseído", "mines_9", "evil_dhistahn", "", 'X'},
    {8, "Treu e Itahn", "palace_7", "treu", "scene_check_76=1"},
    {16, "El Manawar", "west_5", "manawar", "boss_8=0,boss_14=0"},
    {9, "Gernot", "zigg_8", "gernot", "", 'R'},
    {19, "Abbigail", "hallow_5", "abbigail", "", 'L'},
    {12, "Ojo de Alagath", "hallow_2", "alagath", "", 'L'},
    {11, "Ojo de Myrgato", "pit_3", "myrgato", ""},
    {13, "Anemone", "sanct_6", "anemone", ""},
    {17, "Anemone verdadera", "sanct_12", "true_anemone", "", 'L'},
    {20, "Ragano", "lab_6", "ragano", ""},
};
const int kNumBosses = sizeof(kBosses) / sizeof(kBosses[0]);
const char* kChars[] = {"", "Wyatt", "Reina", "Vladyn", "Gilda"};

// Restart: entre jefes se vuelve al titulo por dentro (game_restart) y se carga desde alli, como "Reintentar":
// cargar en mitad de la escena de victoria del jefe anterior arrastraba estado que la partida no guarda.
enum class St { Off, Menu, Restart, Load, Fight, Won, Dead, Done };
int gTitleAt = -1;
St gSt = St::Off;
// Modos extra dentro de "Nueva partida": en la pagina de dificultad hay una fila "-Modos extra-" encima de "-Game Mode-"
// (arriba desde "-Normal-") que abre una pagina propia. intro_page 2 no existe en el juego: no dibuja ni mueve nada.
bool gOnExtraRow = false;          // cursor en "-Modos extra-" (pagina de dificultad)
int gExtraRow = 0;                 // fila de la pagina de modos extra: 0 Boss Rush, 1 Lvl1, 2 Masterquest, 3 Volver
int gMenuRow = 0, gChar = 1, gModeRandom = 0;
int gIdx = 0, gFightAt = 0, gWonAt = 0, gRepeat = 0; bool gRatingSeen = false; uint32_t gPrev = 0; bool gBlock = false;
bool gPlaced = true;               // sin instantanea: falta poner al jugador en una entrada de la sala
struct Result { int boss; int frames; bool won; bool snap; };
std::vector<Result> gResults;
std::vector<int> gRun;             // indices de kBosses que se juegan
std::vector<bool> gRunSnap;
uint32_t gRnd = 1;
int gTries = 0;
// pendiente del grabador: instantanea recien escrita (se nombra en el frame siguiente, cuando el juego ya puso boss_N=0)
std::string gPendSnap; int gPendFrame = -1;

std::map<std::string, int> gVar;
int var(Game& g, const std::string& n) {
    if (gVar.empty()) for (size_t k = 0; k < g.d.varNames.size(); k++) gVar.emplace(g.d.varNames[k], (int)k);
    auto it = gVar.find(n); return it == gVar.end() ? -1 : it->second;
}
double gnum(Game& g, const std::string& n) { int k = var(g, n); return k >= 0 && g.globals.count(k) ? g.globals[k].num() : 0; }
void gset(Game& g, const std::string& n, double v) { int k = var(g, n); if (k >= 0) g.globals[k] = Value(v); }
int objIdx(Game& g, const char* n) { auto it = g.d.objByName.find(n); return it == g.d.objByName.end() ? -1 : it->second; }
int roomIdx(Game& g, const char* n) { auto it = g.d.roomByName.find(n); return it == g.d.roomByName.end() ? -1 : it->second; }
Instance* gc(Game& g) { int o = objIdx(g, "general_control"); return o >= 0 ? g.firstOf(o) : nullptr; }
double ivar(Game& g, Instance* i, const char* n) { int k = var(g, n); const Value* v = (i && k >= 0) ? i->vars.get(k) : nullptr; return v ? v->num() : 0; }
void iset(Game& g, Instance* i, const char* n, double v) { int k = var(g, n); if (i && k >= 0) i->vars[k] = Value(v); }
const std::string& roomName(Game& g) { static std::string none; return g.room >= 0 ? g.d.rooms[g.room].name : none; }
char entMode(int bi) { if (const char* e = std::getenv("VS_BRENT")) return e[0]; return kBosses[bi].ent; }
uint32_t rnd() { gRnd = gRnd * 1103515245u + 12345u; return gRnd >> 16; }

bool callFn(Game& g, const char* fn, std::vector<Value> args) {
    auto& reg = builtinRegistry(); auto it = reg.find(fn); if (it == reg.end()) return false;
    Instance* self = gc(g); Ctx c; c.self = self; c.other = self;
    it->second(g, c, args.data(), (int)args.size()); return true;
}
bool runScript(Game& g, const char* name) {
    auto it = g.d.scriptByName.find(name); if (it == g.d.scriptByName.end()) { logf("[bossrush] falta el script %s\n", name); return false; }
    Instance* self = gc(g); Ctx c; c.self = self; c.other = self;
    g.runScript(it->second, c, nullptr, 0); return true;
}

// ---- archivos
std::string snapDir() { return gSaveDir + "/bossrush"; }
std::string snapPath(int ch, int n) { return snapDir() + "/p" + std::to_string(ch) + "_b" + std::to_string(n) + ".ini"; }
bool readFile(const std::string& p, std::string& out) {
    FILE* f = std::fopen(p.c_str(), "rb"); if (!f) return false;
    std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    out.resize(n > 0 ? (size_t)n : 0); size_t rd = n > 0 ? std::fread(&out[0], 1, (size_t)n, f) : 0; std::fclose(f);
    out.resize(rd); return true;
}
bool fileThere(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0; }
void makeDir(const std::string& p) {
#ifdef _WIN32
    mkdir(p.c_str());
#else
    mkdir(p.c_str(), 0777);
#endif
}
// valor de una clave del ini guardado (global.xxx="1.000000"), sin importar la seccion
bool iniVal(const std::string& text, const std::string& key, double& out) {
    std::string pat = "\n" + key + "=\"";
    size_t p = text.find(pat);
    if (p == std::string::npos) { if (text.compare(0, key.size() + 2, key + "=\"") != 0) return false; p = 0; } else p += 1;
    p += key.size() + 2; out = std::atof(text.c_str() + p); return true;
}

// ---- grabador (partida normal)
void onRename(Game& g, const std::string& from, const std::string& to) {
    if (std::getenv("VS_BRDEBUG")) logf("[brdbg] rename %s -> %s (aislado %d, estado %d)\n", from.c_str(), to.c_str(), (int)bgio::sandbox(), (int)gSt);
    if (bgio::sandbox() || gSt != St::Off) return;
    if (from != "boss_save.ini") return;
    std::string data; if (!bgio::read(g.savePath(to), data)) return;
    gPendSnap = std::move(data); gPendFrame = g.frame;
}
void recorderStep(Game& g) {
    if (gPendFrame < 0 || g.frame == gPendFrame) return;
    std::string data; data.swap(gPendSnap); gPendFrame = -1;
    double ch = 0; if (!iniVal(data, "global.player_current", ch)) { logf("[bossrush] instantanea sin player_current (%d bytes)\n", (int)data.size()); return; }
    if (std::getenv("VS_BRDEBUG")) { double b1 = -1; iniVal(data, "global.boss_1", b1); logf("[brdbg] instantanea: personaje %.0f, boss_1 guardado %.0f ahora %.0f, sala %s\n", ch, b1, gnum(g, "boss_1"), roomName(g).c_str()); }
    for (auto& b : kBosses) {   // el jefe de esta instantanea: boss_N estaba a 1 al guardar y el juego lo acaba de poner a 0
        double was = 0;
        if (!iniVal(data, "global.boss_" + std::to_string(b.n), was) || was <= 0) continue;
        if (gnum(g, "boss_" + std::to_string(b.n)) != 0) continue;
        if (roomName(g) != b.room) continue;
        makeDir(snapDir());
        std::string p = snapPath((int)ch, b.n);
        if (FILE* f = std::fopen(p.c_str(), "wb")) { std::fwrite(data.data(), 1, data.size(), f); std::fclose(f); }
        logf("[bossrush] grabado el estado antes de %s (%s): %s\n", b.name, kChars[(int)ch >= 1 && ch <= 4 ? (int)ch : 0], p.c_str());
        return;
    }
}

// ---- carga de un jefe
bool unlocked(Game& g) { return gnum(g, "unlock_char") == 1; }
bool charAvailable(Game& g, int c) { return c <= 2 || unlocked(g); }

// partida guardada mas avanzada de un personaje (o de cualquiera si no tiene): base para los jefes sin grabar
bool bestSlot(Game& g, int ch, std::string& out) {
    int best = -1; std::string bestData; bool bestSame = false;
    for (int s = 1; s <= 16; s++) {
        int k = var(g, "savename"); if (k < 0) break;
        // global.savename[s]: arreglo de cadenas; se lee con el nombre de archivo conocido del juego
        static const char* names[17] = {"", "vvvo.dat", "vvvr.dat", "vvva.dat", "vvvz.dat", "vvvx.dat", "vvvc.dat", "vvvv.dat", "vvvf.dat",
                                        "vvvg.dat", "vvvh.dat", "vvvj.dat", "vvvn.dat", "vvvm.dat", "vvvk.dat", "vvvw.dat", "vvve.dat"};
        std::string data; if (!bgio::read(g.savePath(names[s]), data)) continue;
        double pc = 0; if (!iniVal(data, "global.player_current", pc)) continue;
        int dead = 0; for (auto& b : kBosses) { double v = 1; if (iniVal(data, "global.boss_" + std::to_string(b.n), v) && v == 0) dead++; }
        bool same = (int)pc == ch;
        int score = dead + (same ? 1000 : 0);
        if (score > best) { best = score; bestData.swap(data); bestSame = same; }
    }
    (void)bestSame;
    if (best < 0) return false;
    out.swap(bestData); return true;
}

void giveAll(Game& g) {
    for (int k = 1; k <= 16; k++) { gset(g, "wep_" + std::to_string(k), 1); gset(g, "armor_" + std::to_string(k), 1); gset(g, "acc_" + std::to_string(k), 1); }
    for (const char* s : {"soul_angel", "soul_demon", "soul_frost", "soul_burn", "soul_shock", "soul_void"}) gset(g, s, 1);
    for (const char* f : {"fin_ally", "fin_cleave", "fin_divide", "fin_hound", "fin_hurricane", "fin_life", "fin_lion", "fin_luck", "fin_phantom", "fin_shadow", "fin_wolf"}) gset(g, f, 1);
}
void randomize(Game& g) {
    int eqA = (int)gnum(g, "eqp_armor"), eqC = (int)gnum(g, "eqp_accessory");
    for (int k = 1; k <= 16; k++) {
        if (rnd() % 2) gset(g, "wep_" + std::to_string(k), 1);   // las armas solo se suman: la equipada no se conoce por nombre
        if (k != eqA) gset(g, "armor_" + std::to_string(k), rnd() % 2);
        if (k != eqC) gset(g, "acc_" + std::to_string(k), rnd() % 2);
    }
    for (const char* s : {"soul_angel", "soul_demon", "soul_frost", "soul_burn", "soul_shock", "soul_void"}) gset(g, s, rnd() % 2);
    for (const char* f : {"fin_ally", "fin_cleave", "fin_divide", "fin_hound", "fin_hurricane", "fin_life", "fin_lion", "fin_luck", "fin_phantom", "fin_shadow", "fin_wolf"}) gset(g, f, rnd() % 2);
}

bool loadBoss(Game& g, int bi) {
    const BossDef& b = kBosses[bi];
    std::string data; bool snap = readFile(snapPath(gChar, b.n), data);
    if (!snap && b.ent == 'X' && !std::getenv("VS_BRNOX")) { logf("[bossrush] %s: sin estado grabado (se salta)\n", b.name); return false; }
    if (!snap && !bestSlot(g, gChar, data)) { logf("[bossrush] sin partida base para %s\n", b.name); return false; }
    int r = roomIdx(g, b.room); if (r < 0) return false;
    runScript(g, "retry_script");
    bgio::write(g.savePath("vsbr_tmp.ini"), data);   // modo aislado: solo en memoria
    callFn(g, "ini_open", {Value::str("vsbr_tmp.ini")});
    runScript(g, "load_player_script"); runScript(g, "load_map_script"); runScript(g, "load_item_script"); runScript(g, "load_scene_script");
    callFn(g, "ini_close", {});
    if (!snap) {   // sin instantanea: llevar al jugador a la sala del jefe con todo el equipo
        gset(g, "player_current", gChar);
        gset(g, "boss_" + std::to_string(b.n), 1);
        std::string pre = b.pre;
        for (size_t p = 0; p < pre.size();) {
            size_t e = pre.find(',', p); std::string kv = pre.substr(p, e == std::string::npos ? std::string::npos : e - p);
            size_t q = kv.find('='); if (q != std::string::npos) gset(g, kv.substr(0, q), std::atof(kv.c_str() + q + 1));
            if (e == std::string::npos) break; p = e + 1;
        }
        gset(g, "room_loc", r);
        double lx = g.d.rooms[r].w * 0.5, ly = 64;
        int o = objIdx(g, b.obj);   // junto al jefe si esta colocado en la sala
        for (auto& in : g.d.rooms[r].insts) if (in.obj == o) { lx = in.x + (in.x > g.d.rooms[r].w * 0.5 ? -260 : 260); ly = in.y - 48; break; }
        gset(g, "load_x", lx); gset(g, "load_y", ly);
        giveAll(g);
    }
    if (gModeRandom) randomize(g);
    gset(g, "goibniu_mode", 0); gset(g, "arena_mode", 0);
    if (std::getenv("VS_BRDEBUG")) logf("[brdbg] antes de load_finish: room_loc %.0f (sala %d) load %.0f,%.0f pending %d\n", gnum(g, "room_loc"), r, gnum(g, "load_x"), gnum(g, "load_y"), g.pendingRoom);
    runScript(g, "load_finish_script");
    if (std::getenv("VS_BRDEBUG")) logf("[brdbg] despues: pending %d\n", g.pendingRoom);
    gRunSnap[gIdx] = snap;
    logf("[bossrush] %d/%d %s (%s, %s)\n", gIdx + 1, (int)gRun.size(), b.name, snap ? "estado grabado" : "todo el equipo", gModeRandom ? "aleatorio" : "fiel");
    return true;
}

void finish(Game& g, bool toTitle) {
    gSt = St::Off; gOnExtraRow = false;
    bgio::setSandbox(false);
    if (toTitle) g.restartRequested = true;
}
void startRun(Game& g) {
    gRun.clear(); gResults.clear();
    const char* only = std::getenv("VS_BRONLY");   // pruebas: numeros de jefe separados por comas
    std::string onlyFile;                           // en la Vita: save/bossrush_only.txt con los mismos numeros
    if (!only && readFile(gSaveDir + "/bossrush_only.txt", onlyFile)) {
        while (!onlyFile.empty() && (onlyFile.back() == '\n' || onlyFile.back() == '\r' || onlyFile.back() == ' ')) onlyFile.pop_back();
        if (!onlyFile.empty()) { only = onlyFile.c_str(); logf("[bossrush] solo los jefes %s (save/bossrush_only.txt)\n", only); }
    }
    for (int k = 0; k < kNumBosses; k++) {
        if (only) { std::string o = std::string(",") + only + ","; if (o.find("," + std::to_string(kBosses[k].n) + ",") == std::string::npos) continue; }
        gRun.push_back(k);
    }
    gRunSnap.assign(gRun.size(), false);
    gRnd = (uint32_t)std::time(nullptr) | 1; gIdx = 0; gTries = 0;
    bgio::setSandbox(true);
    gSt = St::Load;
    logf("[bossrush] empieza: %s, modo %s\n", kChars[gChar], gModeRandom ? "aleatorio" : "fiel");
}
int fmtTime(int frames, char* b, size_t n) { int s = frames / 60; return std::snprintf(b, n, "%d:%02d", s / 60, s % 60); }

// ---- modos extra en las paginas de "Nueva partida" (el menu principal queda como el del juego)
bool onTitleMenu(Game& g) {
    Instance* c = gc(g);
    return c && roomName(g) == "start_game" && ivar(g, c, "intro_menu") == 1;
}
// una fila con el mismo fondo y letra que las del juego; y = altura del texto
void titleRow(Game& g, Instance* c, int y, int frame, const char* t, bool sel, uint32_t selColor) {
    double mx = ivar(g, c, "menu_x"), my = ivar(g, c, "menu_y"), sx = ivar(g, c, "splash_x"), vert = ivar(g, c, "vert");
    double tr = ivar(g, c, "intro_trans_5"), fade = ivar(g, c, "intro_menu_fade");
    auto sit = g.d.spriteByName.find("ui_start");
    if (sit != g.d.spriteByName.end()) g.drawSpriteFrame(sit->second, frame, sx + 92 + tr, vert + y - 22, 1, 1, 0, 0xFFFFFF, fade);
    int ha = g.drawHalign; g.drawHalign = 1;
    if (sel) g.drawText(mx + 200 + tr, my + y, t, 0.75, 0.75, 0, selColor, selColor, 0x00CCFF, 0x00CCFF, fade, -1, -1);
    else g.drawText(mx + 200 + tr, my + y, t, 0.75, 0.75, 0, 0, 0, 0x404040, 0x404040, fade, -1, -1);
    g.drawHalign = ha;
}
const char* pendingModeLabel();
void viewDraw(Game& g) {
    if (gSt != St::Off || !onTitleMenu(g) || !unlocked(g)) return;
    Instance* c = gc(g);
    int page = (int)ivar(g, c, "intro_page");
    bool es = gMods.lang == 1;
    if (page == 1) {
        const char* p = pendingModeLabel();   // modo ya elegido: solo falta la dificultad
        titleRow(g, c, 206, 2, p ? p : es ? "-Modos extra-" : "-Extra Modes-", p || gOnExtraRow, 0x5FB1FF);
    } else if (page == 2) {
        titleRow(g, c, 252, 2, es ? "-Modos extra-" : "-Extra Modes-", true, 0x5FB1FF);
        titleRow(g, c, 294, 1, "-Boss Rush-", gExtraRow == 0, 0xFFB15F);
        titleRow(g, c, 334, 2, es ? "-Modo Lvl1-" : "-Lvl1 Mode-", gExtraRow == 1, 0x5FB1FF);
        titleRow(g, c, 374, 1, "-Masterquest-", gExtraRow == 2, 0x5F5FFF);
        titleRow(g, c, 414, 2, "-Dark Souls-", gExtraRow == 3, 0x3030FF);
        titleRow(g, c, 454, 1, es ? "-Volver-" : "-Back-", gExtraRow == 4, 0x00CCFF);
    }
}

int countSnaps(int ch) { int n = 0; for (auto& b : kBosses) if (fileThere(snapPath(ch, b.n))) n++; return n; }

// ---- Modo Nivel 1 (9.11, pedido del usuario): "-Modo Lvl1-" en la pagina de modos extra, desbloqueado igual (al terminar
// el juego). Empieza una partida nueva normal (dificultad, ranura, personaje) en la que nunca se sube de nivel (la
// experiencia se queda en 0, asi no hay puntos de atributo ni de talento), pero se tienen las armas 1-5 con su hechizo
// base (Purgatorio, Cuervo, Serafico, Caparazon; lo mismo que el bloque de trucos del propio juego) y el doble salto. Las
// mejoras de hechizos se siguen comprando. Las ranuras en este modo se anotan en save/nivel1.txt: al cargarlas sigue
// activo; una partida nueva normal en esa ranura lo quita.
bool gLv1Pending = false, gLv1Active = false, gLv1NewGame = false, gLv1Decided = false;
std::string lv1Path() { return gSaveDir + "/nivel1.txt"; }
std::vector<int> lv1Slots() {
    std::vector<int> v; std::string t;
    if (bgio::read(lv1Path(), t)) { size_t p = 0; while (p < t.size()) { int s = std::atoi(t.c_str() + p); if (s > 0) v.push_back(s); size_t e = t.find('\n', p); if (e == std::string::npos) break; p = e + 1; } }
    return v;
}
void lv1Write(const std::vector<int>& v) {
    std::string o = "; Ranuras de partida en modo Nivel 1 (9.11)\n";
    for (int s : v) o += std::to_string(s) + "\n";
    bgio::write(lv1Path(), o);
}
// ---- Modo Masterquest (8.2, pedido del usuario): en la pagina de modos extra, desbloqueado igual que Boss
// Rush y Lvl1 (al terminar el juego). Es una partida nueva normal en la que cada sala, al cargarse, multiplica sus
// enemigos normales (x1 a x3) y suma enemigos extra al azar. Las salas con jefe no se tocan. Las ranuras se anotan en
// save/masterquest.txt ("ranura multiplicador extras todos").
const char* kMqEnemies[] = {"archer", "archer_fire", "archer_poison", "archon", "assassin", "assassin_fire", "assassin_poison",
    "bat_fire", "bat_poison", "hermit", "hermit_ice", "hermit_void", "mistress", "mistress_poison", "ogre", "puffer", "ranger",
    "reaper", "risen", "shepherd", "siren_ice", "siren_poison", "soldier", "templar", "warlock", "warlock_void", "widow",
    "zealot", "zealot_thunder"};
const char* kMqBossExtra[] = {"itahn", "shin_azudor", "true_arm", "ruckjahl_core", "ruckjahl_chest", "ruckjahl_back", "ruckjahl_shoulder"};
struct MqCfg { int mult = 2, extra = 2, any = 0, cap99 = 0; };   // cap99: se puede subir hasta el nivel 99 (el juego: 20)
bool gMqMenu = false, gMqPending = false, gMqActive = false;
int gMqRow = 0, gMqLoadSeen = -1;
MqCfg gMqSet, gMqRun;
uint32_t gMqRnd = 1;
std::map<int, MqCfg> mqSlots() {
    std::map<int, MqCfg> m; std::string t;
    if (!bgio::read(gSaveDir + "/masterquest.txt", t)) return m;
    for (size_t p = 0; p < t.size();) {
        int s = 0; MqCfg c;
        std::string line = t.substr(p, t.find('\n', p) - p);   // linea a linea: las antiguas no traen nivel99
        if (std::sscanf(line.c_str(), "%d %d %d %d %d", &s, &c.mult, &c.extra, &c.any, &c.cap99) >= 4 && s > 0) { c.cap99 = c.cap99 == 1; m[s] = c; }
        size_t e = t.find('\n', p); if (e == std::string::npos) break; p = e + 1;
    }
    return m;
}
void mqWrite(const std::map<int, MqCfg>& m) {
    std::string o = "; Ranuras en modo Masterquest: ranura multiplicador extras todos nivel99\n";
    for (auto& [s, c] : m) o += std::to_string(s) + " " + std::to_string(c.mult) + " " + std::to_string(c.extra) + " " + std::to_string(c.any) + " " + std::to_string(c.cap99) + "\n";
    bgio::write(gSaveDir + "/masterquest.txt", o);
}
void mqClamp(MqCfg& c) { c.mult = std::max(1, std::min(3, c.mult)); c.extra = std::max(0, std::min(6, c.extra)); c.any = c.any ? 1 : 0; c.cap99 = c.cap99 ? 1 : 0; }

// Multiplica la sala recien cargada
void mqPopulate(Game& g) {
    const Room& rm = g.d.rooms[g.room];
    for (auto& b : kBosses) { int o = objIdx(g, b.obj); if (o >= 0 && g.firstOf(o)) return; }
    for (const char* n : kMqBossExtra) { int o = objIdx(g, n); if (o >= 0 && g.firstOf(o)) return; }
    std::vector<int> types; for (const char* n : kMqEnemies) { int o = objIdx(g, n); if (o >= 0) types.push_back(o); }
    auto isEnemy = [&](int o) { return std::find(types.begin(), types.end(), o) != types.end(); };
    // solo los colocados en la sala que siguen vivos (el juego quita en Create los que no tocan)
    std::vector<size_t> base;
    for (size_t k = 0; k < rm.insts.size(); k++)
        if (isEnemy(rm.insts[k].obj) && g.findInstance((int)rm.insts[k].id)) base.push_back(k);
    if (base.empty()) return;
    auto spawn = [&](const auto& ri, int obj, bool sameType) {
        Instance* i = g.createInstance(ri.x, ri.y, obj, false);
        if (!i) return;
        i->xscale = ri.sx; i->yscale = ri.sy; i->angle = ri.rot; i->blend = ri.color & 0xFFFFFF; geomTouchObj(i->obj);
        g.fireEvent(i, EV_CREATE, 0);
        if (sameType && ri.code >= 0 && i->alive) { Ctx c{i, i}; g.call(ri.code, c, nullptr, 0); }
        if (i->alive) g.fireEvent(i, EV_OTHER, OTHER_ROOMSTART);
        // los extra no tienen el codigo de creacion que el editor pone a cada enemigo colocado: valores que faltan
        auto fill = [&](const char* n, double v) { int k = var(g, n); if (k >= 0 && i->alive && !i->vars.get(k)) i->vars[k] = Value(v); };
        if (!sameType) {
            fill("patrol_range", 300);
            if (g.d.objects[obj].name.compare(0, 7, "warlock") == 0) {   // destinos de teletransporte: puntos de otros enemigos
                const auto& a = rm.insts[base[(size_t)obj % base.size()]];
                const auto& b = rm.insts[base[(size_t)(obj + 1) % base.size()]];
                fill("tele_x_2", a.x); fill("tele_y_2", a.y); fill("tele_x_3", b.x); fill("tele_y_3", b.y);
            }
        }
    };
    int copies = 0, extras = 0;
    for (int m = 1; m < gMqRun.mult; m++)
        for (size_t k : base) { spawn(rm.insts[k], rm.insts[k].obj, true); copies++; }
    // extras: en puntos donde la sala ya tiene un enemigo (suelo valido); tipos de la zona (mismo prefijo de sala) o todos
    std::vector<int> pool;
    if (gMqRun.any) pool = types;
    else {
        std::string zone = rm.name.substr(0, rm.name.rfind('_'));
        for (auto& other : g.d.rooms) {
            if (other.name.substr(0, other.name.rfind('_')) != zone) continue;
            for (auto& ri : other.insts) if (isEnemy(ri.obj) && std::find(pool.begin(), pool.end(), ri.obj) == pool.end()) pool.push_back(ri.obj);
        }
    }
    auto next = [&]() { gMqRnd = gMqRnd * 1103515245u + 12345u; return gMqRnd >> 16; };
    for (int e = 0; e < gMqRun.extra && !pool.empty(); e++) {
        size_t at = base[next() % base.size()];
        spawn(rm.insts[at], pool[next() % pool.size()], false); extras++;
    }
    logf("[masterquest] %s: %d enemigos de la sala, +%d copias (x%d), +%d extra\n", rm.name.c_str(), (int)base.size(), copies, gMqRun.mult, extras);
}

// Cada paso: decide si la partida que empieza es Masterquest y puebla cada sala recien cargada
void mqStep(Game& g) {
    static int envState = -1; static MqCfg envCfg;   // pruebas: VS_MQ="mult,extras,todos" (PC) o save/mq_auto (Vita)
    if (envState < 0) {
        envState = 0;
        if (const char* e = std::getenv("VS_MQ")) if (std::sscanf(e, "%d,%d,%d,%d", &envCfg.mult, &envCfg.extra, &envCfg.any, &envCfg.cap99) >= 3) envState = 1;
        std::string t;
        if (!envState && kTrucos && readFile(gSaveDir + "/mq_auto", t) && std::sscanf(t.c_str(), "%d %d %d", &envCfg.mult, &envCfg.extra, &envCfg.any) == 3) envState = 1;
        if (envState) { mqClamp(envCfg); logf("[masterquest] forzado para pruebas: x%d, %d extra, todos %d\n", envCfg.mult, envCfg.extra, envCfg.any); }
    }
    if (gSt != St::Off) { gMqActive = false; return; }
    const std::string& rn = roomName(g);
    static bool decided = false, newGame = false;
    if (rn == "start_game") { gMqActive = false; decided = false; if (!gMqPending) newGame = false; return; }
    if (rn == "char_room") newGame = true;
    if (isMenuRoomPub(rn)) return;
    int po = objIdx(g, "player_wyatt");
    if (po < 0 || !g.firstOf(po)) return;
    if (!decided) {
        decided = true;
        int slot = (int)gnum(g, "save_current");
        std::map<int, MqCfg> m = mqSlots();
        if (newGame) {
            bool had = m.count(slot) != 0;
            if (gMqPending) { m[slot] = gMqSet; mqWrite(m); }
            else if (had) { m.erase(slot); mqWrite(m); }
            gMqActive = gMqPending; gMqRun = gMqSet;
        } else { gMqActive = m.count(slot) != 0; if (gMqActive) gMqRun = m[slot]; }
        gMqPending = false; newGame = false;
        if (envState) { gMqActive = true; gMqRun = envCfg; }
        mqClamp(gMqRun);
        gMqRnd = (uint32_t)std::time(nullptr) | 1;
        if (gMqActive) logf("[masterquest] activo en la ranura %d: x%d, %d extra por sala, %s\n", slot, gMqRun.mult, gMqRun.extra, gMqRun.any ? "cualquier enemigo" : "de la zona");
    }
    if (gMqActive) {   // pruebas en PC: VS_MQXP=N suma N de experiencia en cada paso
        static double test = std::getenv("VS_MQXP") ? std::atof(std::getenv("VS_MQXP")) : 0;
        if (test > 0) gset(g, "xp", gnum(g, "xp") + test);
    }
    if (!gMqActive || g.pendingRoom >= 0 || gMqLoadSeen == gRoomLoads) return;
    gMqLoadSeen = gRoomLoads;
    mqPopulate(g);
}

// ---- Modo Dark Souls, fase 1 (pedido del usuario, 8-12): New Game+ que conserva el personaje de una partida y cada vuelta
// tiene enemigos mas fuertes (+50 % de vida y +25 % de dano por vuelta, sobre los valores base). Se entra por Nueva partida ->
// Modos extra -> Dark Souls, se elige la partida de origen y despues dificultad, ranura y el MISMO personaje. save/darksouls.txt:
// "ranura vuelta vencida"; la vuelta solo sube si la anterior se vencio (aparece ending_control).
struct DsSlot { int loop = 0, beaten = 0; };
struct DsSource { int slot = 0, ch = 1, lv = 1, loop = 1; std::vector<std::pair<std::string, double>> vals; };
bool gDsMenu = false, gDsPending = false, gDsActive = false;
int gDsRow = 0, gDsPick = 0, gDsLoop = 0, gDsSlotNow = 0;
std::vector<DsSource> gDsList;
DsSource gDsSrc;
std::map<int, DsSlot> dsSlots() {
    std::map<int, DsSlot> m; std::string t;
    if (!bgio::read(gSaveDir + "/darksouls.txt", t)) return m;
    for (size_t p = 0; p < t.size();) {
        int s = 0; DsSlot d;
        std::string line = t.substr(p, t.find('\n', p) - p);
        if (std::sscanf(line.c_str(), "%d %d %d", &s, &d.loop, &d.beaten) == 3 && s > 0 && d.loop > 0) m[s] = d;
        size_t e = t.find('\n', p); if (e == std::string::npos) break; p = e + 1;
    }
    return m;
}
void dsWrite(const std::map<int, DsSlot>& m) {
    std::string o = "; Ranuras en modo Dark Souls: ranura vuelta vencida\n";
    for (auto& [s, d] : m) o += std::to_string(s) + " " + std::to_string(d.loop) + " " + std::to_string(d.beaten) + "\n";
    bgio::write(gSaveDir + "/darksouls.txt", o);
}
// Que se hereda: el personaje (nivel, atributos, habilidades, armas, hechizos, equipo, almas). La historia empieza de cero.
bool dsCarries(const std::string& n) {
    static const char* exact[] = {"wyatt_lv", "reina_lv", "vladyn_lv", "gilda_lv", "point_stat", "point_skill", "xp", "xp_max",
        "str", "int", "agi", "luck", "pot_hp", "pot_hp_max", "pot_mp", "pot_mp_max", "hat", "hat_hp", "charms", "limit",
        "limit_learned", "skill_jump", "skill_combo", "skill_mental", "skill_cutter", "purgatory_lv", "razor_blade", "rune_blade",
        "wanderer_blade", "warrior_blade", "sacred_blade", "sacrificial_blade", "assassin_blade", "commander_blade", "king_blade",
        "mage_blade", "judgment_blade", "warlock_blade", "heratic_blade", "raven_lv", "nail", "call", "claw", "shriek", "talon",
        "howl", "seraphic_lv", "feathers", "wings", "ascent", "hooks", "sickles", "scyths", "shell_lv"};
    for (const char* e : exact) if (n == e) return true;
    for (const char* pre : {"wep_", "armor_", "acc_", "soul_", "fin_", "eqp_"}) if (n.rfind(pre, 0) == 0) return true;
    return n.size() > 3 && n.compare(n.size() - 3, 3, "_on") == 0;
}
void dsScan(Game& g) {
    static const char* names[17] = {"", "vvvo.dat", "vvvr.dat", "vvva.dat", "vvvz.dat", "vvvx.dat", "vvvc.dat", "vvvv.dat", "vvvf.dat",
                                    "vvvg.dat", "vvvh.dat", "vvvj.dat", "vvvn.dat", "vvvm.dat", "vvvk.dat", "vvvw.dat", "vvve.dat"};
    gDsList.clear();
    std::map<int, DsSlot> m = dsSlots();
    for (int s = 1; s <= 16; s++) {
        std::string data; if (!bgio::read(g.savePath(names[s]), data)) continue;
        double pc = 0, lv = 0; if (!iniVal(data, "global.player_current", pc) || !iniVal(data, "global.wyatt_lv", lv)) continue;
        DsSource d; d.slot = s; d.ch = (int)pc; d.lv = (int)lv;
        if (m.count(s)) d.loop = m[s].loop + (m[s].beaten ? 1 : 0);
        for (size_t p = 0; p < data.size();) {
            size_t e = data.find('\n', p); if (e == std::string::npos) e = data.size();
            std::string line = data.substr(p, e - p); p = e + 1;
            if (line.rfind("global.", 0) != 0) continue;
            size_t eq = line.find('='); if (eq == std::string::npos) continue;
            std::string key = line.substr(7, eq - 7);
            while (!key.empty() && key.back() == ' ') key.pop_back();
            if (!dsCarries(key)) continue;
            size_t v = eq + 1; while (v < line.size() && (line[v] == ' ' || line[v] == '"')) v++;
            d.vals.push_back({key, std::atof(line.c_str() + v)});
        }
        gDsList.push_back(std::move(d));
    }
    if (gDsPick >= (int)gDsList.size()) gDsPick = 0;
}
// ---- Dark Souls, fase 3: puntos repetibles. Con la habilidad ya aprendida, gastar otro punto sube su efecto segun una curva
// base (hasta 99 veces). Solo las 26 cuyo efecto es un numero en el calculo de atributos: alli el juego multiplica por
// global.X_on, que durante ese calculo vale 1 + 0.05 x extras y despues vuelve a 1 (el resto del juego sigue viendo 1).
const char* const kDsSkills[] = {"affliction", "attuned", "carapace", "command", "cunning", "efficiency", "exploit", "fate", "grip",
    "heart", "iron", "juggernaut", "l_shield", "leech", "muscle", "razor", "recovery", "regenerate", "ruin", "sage", "spirit",
    "stab", "steal", "tough", "warlord", "wisdom"};
const int kDsExtraMax = 99; const double kDsExtraTope = 2.75, kDsExtraSuave = 40.0;
// Bono (sobre el efecto base) con n puntos extra: curva que se aplana; vale kDsExtraTope con kDsExtraMax puntos.
double dsBono(int n) { return kDsExtraTope * (1 - std::exp(-n / kDsExtraSuave)) / (1 - std::exp(-kDsExtraMax / kDsExtraSuave)); }
int dsBonoPct(int n) { return int(dsBono(n) * 100 + 0.5); }
std::string dsPaso(int n) { char b[16]; std::snprintf(b, sizeof b, "%.1f", (dsBono(n + 1) - dsBono(n)) * 100); return b; }
// Posicion en el arbol (skill_learn_*_script): personaje, columna (menu_level), fila (menu_row)
struct DsPos { int ch, col, row; const char* skill; int x, y; };   // x, y: icono respecto a menu_x, menu_y (X_skill_ui_script)
const DsPos kDsPos[] = {
    {1, 2, 1, "grip", 68, 188}, {1, 2, 3, "cunning", 220, 188}, {1, 2, 4, "tough", 327, 188}, {1, 2, 5, "muscle", 403, 188}, {1, 2, 6, "iron", 479, 188}, {1, 2, 7, "spirit", 586, 188}, {1, 2, 8, "wisdom", 662, 188}, {1, 2, 9, "heart", 738, 188}, {1, 3, 3, "razor", 144, 275}, {1, 3, 8, "regenerate", 403, 275}, {1, 3, 9, "l_shield", 453, 275}, {1, 3, 12, "efficiency", 612, 275}, {1, 3, 13, "attuned", 662, 275}, {1, 3, 14, "affliction", 712, 275}, {1, 4, 7, "recovery", 433, 356}, {1, 4, 9, "steal", 572, 356}, {1, 4, 11, "ruin", 692, 356}, {1, 4, 12, "leech", 752, 356}, {1, 5, 2, "warlord", 144, 445}, {1, 5, 5, "juggernaut", 403, 445}, {1, 5, 8, "sage", 662, 445},
    {2, 2, 2, "grip", 144, 188}, {2, 2, 4, "tough", 327, 188}, {2, 2, 5, "muscle", 403, 188}, {2, 2, 6, "iron", 479, 188}, {2, 2, 8, "wisdom", 662, 188}, {2, 3, 8, "regenerate", 403, 275}, {2, 3, 9, "l_shield", 453, 275}, {2, 3, 12, "efficiency", 612, 275}, {2, 3, 13, "attuned", 662, 275}, {2, 4, 1, "exploit", 54, 356}, {2, 4, 11, "fate", 692, 356}, {2, 5, 8, "sage", 662, 445},
    {3, 2, 3, "cunning", 220, 188}, {3, 2, 4, "tough", 327, 188}, {3, 2, 6, "iron", 479, 188}, {3, 2, 7, "carapace", 586, 188}, {3, 2, 8, "wisdom", 662, 188}, {3, 3, 12, "razor", 612, 275}, {3, 3, 13, "attuned", 662, 275}, {3, 3, 14, "command", 712, 275}, {3, 4, 9, "stab", 572, 356}, {3, 4, 11, "fate", 692, 356}, {3, 5, 8, "sage", 662, 445},
    {4, 2, 4, "tough", 327, 188}, {4, 2, 5, "muscle", 403, 188}, {4, 2, 6, "iron", 479, 188}, {4, 2, 8, "wisdom", 662, 188}, {4, 2, 9, "heart", 738, 188}, {4, 3, 8, "regenerate", 403, 275}, {4, 3, 14, "affliction", 712, 275}, {4, 4, 7, "recovery", 433, 356}, {4, 4, 11, "ruin", 692, 356}, {4, 4, 12, "leech", 752, 356}, {4, 5, 5, "juggernaut", 403, 445},
    // de combate
    {1, 2, 2, "tenacity", 144, 188}, {1, 4, 2, "shatter", 114, 356},
    {2, 3, 15, "empower", 762, 275}, {2, 4, 4, "finisher", 234, 356}, {2, 4, 12, "greater", 752, 356}, {2, 5, 3, "monk", 200, 445},
    {3, 2, 9, "lord", 738, 188}, {3, 3, 11, "void", 562, 275},
    {4, 3, 6, "flinch", 303, 275}, {4, 3, 10, "ind", 503, 275},
};
std::map<std::string, int> gDsExtra;   // extras de la partida activa
std::map<int, std::map<std::string, int>> dsExtraFile() {
    std::map<int, std::map<std::string, int>> m;
    if (FILE* f = std::fopen((gSaveDir + "/darksouls_skills.txt").c_str(), "r")) {
        int slot, n; char name[40];
        while (std::fscanf(f, "%d %39s %d", &slot, name, &n) == 3) m[slot][name] = std::max(0, std::min(kDsExtraMax, n));
        std::fclose(f);
    }
    return m;
}
// Se escribe cuando el juego guarda la partida: si se sale sin guardar, vuelven los puntos y no quedan los extras
void dsExtraWrite(int slot) {
    auto m = dsExtraFile(); m[slot] = gDsExtra;
    if (FILE* f = std::fopen((gSaveDir + "/darksouls_skills.txt").c_str(), "w")) {
        for (auto& [s, sk] : m) for (auto& [name, n] : sk) if (n > 0) std::fprintf(f, "%d %s %d\n", s, name.c_str(), n);
        std::fclose(f);
    }
}
const char* dsCharName(int ch) { return ch >= 1 && ch <= 4 ? kChars[ch] : "?"; }
void dsApply(Game& g, Instance* p) {
    for (auto& [k, v] : gDsSrc.vals) gset(g, k, v);
    if (gnum(g, "wyatt_lv") >= 20) gset(g, "xp_max", 12600);
    auto it = g.d.scriptByName.find("player_stat_adjust_script");
    if (p && it != g.d.scriptByName.end()) { Ctx c; c.self = p; c.other = p; g.runScript(it->second, c, nullptr, 0); }
    iset(g, p, "hp", gnum(g, "set_hp")); iset(g, p, "mp", gnum(g, "set_mp"));
}
void dsStep(Game& g) {
    if (gSt != St::Off) { gDsActive = false; return; }
    const std::string& rn = roomName(g);
    static bool decided = false, newGame = false;
    if (rn == "start_game") { gDsActive = false; decided = false; if (!gDsPending) newGame = false; return; }
    if (rn == "char_room") newGame = true;
    int ec = objIdx(g, "ending_control");
    if (gDsActive && ec >= 0 && g.firstOf(ec)) {
        std::map<int, DsSlot> m = dsSlots();
        if (m.count(gDsSlotNow) && !m[gDsSlotNow].beaten) { m[gDsSlotNow].beaten = 1; dsWrite(m); logf("[darksouls] vuelta NG+%d vencida\n", gDsLoop); }
    }
    if (isMenuRoomPub(rn)) return;
    int po = objIdx(g, "player_wyatt");
    Instance* p = po >= 0 ? g.firstOf(po) : nullptr;
    if (!p || decided) return;
    decided = true;
    int slot = (int)gnum(g, "save_current");
    std::map<int, DsSlot> m = dsSlots();
    gDsSlotNow = slot;
    if (newGame) {
        bool ok = gDsPending && (int)gnum(g, "player_current") == gDsSrc.ch;
        if (ok) {
            m[slot] = DsSlot{gDsSrc.loop, 0}; dsWrite(m);
            { auto ex = dsExtraFile(); gDsExtra = ex[gDsSrc.slot]; dsExtraWrite(slot); }   // los extras tambien se heredan
            gDsActive = true; gDsLoop = gDsSrc.loop; dsApply(g, p);
            if (gLogroToast) gLogroToast("Dark Souls NG+" + std::to_string(gDsLoop));
        } else {
            if (m.count(slot)) { m.erase(slot); dsWrite(m); }
            gDsActive = false;
            if (gDsPending && gLogroToast) gLogroToast(std::string(gMods.lang == 1 ? "Dark Souls NO activado: había que elegir a " : "Dark Souls NOT active: you had to pick ") + dsCharName(gDsSrc.ch));
        }
    } else {
        gDsActive = m.count(slot) != 0;
        if (gDsActive) {
            gDsLoop = m[slot].loop;
            gDsExtra = dsExtraFile()[slot];
            auto it = g.d.scriptByName.find("player_stat_adjust_script");   // los atributos se calcularon sin limites
            if (it != g.d.scriptByName.end()) { Ctx c; c.self = p; c.other = p; g.runScript(it->second, c, nullptr, 0); }
        }
    }
    gDsPending = false; newGame = false;
    if (gDsActive) logf("[darksouls] activo en la ranura %d: NG+%d, nivel %d\n", slot, gDsLoop, (int)gnum(g, "wyatt_lv"));
}

const char* pendingModeLabel() {
    if (gDsPending) return "-Dark Souls-";
    if (gLv1Pending) return gMods.lang == 1 ? "-Modo Lvl1-" : "-Lvl1 Mode-";
    return gMqPending ? "-Masterquest-" : nullptr;
}
} // namespace

bool isMenuRoomPub(const std::string& n);   // debugtour.cpp
// ---- Masterquest con nivel maximo 99. El juego corta en el 20 dentro del Step del jugador (no sube y deja la barra llena);
// vm.cpp guarda la experiencia antes de ese Step y aqui, despues, se deshace el corte y se sube igual que lo hace el juego.
// Dark Souls: la experiencia se duplica en cada vuelta (NG+1 x2, NG+2 x4, NG+3 x8...)
double dsXpMult() { return gDsActive && gDsLoop > 0 ? std::ldexp(1.0, std::min(gDsLoop, 20)) : 1.0; }
bool mqCap99Active() { return (gMqActive && gMqRun.cap99) || gDsActive; }
static double nivelTope() { return gDsActive ? 999 : 99; }   // Dark Souls llega a 999; Masterquest se queda en 99
// Dark Souls, limites elegidos por el usuario (8-12): sin ellos, con atributos altos el juego da inmunidad y velocidad sin fin.
// Las bonificaciones del alma (soul_boost_script) crecen con el nivel; aqui se recorta lo que cada una puede sumar o restar.
// Fase 3 (vm.cpp): X_on = 1 + extras mientras se calculan los atributos
void dsSkillScale(Game& g, bool on) {
    if (!gDsActive) return;
    for (auto& [name, n] : gDsExtra) {
        std::string v = name + "_on";
        double x = gnum(g, v);
        if (on && x == 1) gset(g, v, 1 + dsBono(n));
        else if (!on && x > 1) gset(g, v, 1);
    }
}
static const char* dsSkillAt(Game& g, Instance* m) {
    int vc = var(g, "menu_level"), vr = var(g, "menu_row");
    const Value* c = vc >= 0 && m ? m->vars.get(vc) : nullptr; const Value* r = vr >= 0 && m ? m->vars.get(vr) : nullptr;
    if (!c || !r) return nullptr;
    int ch = (int)gnum(g, "player_current");
    for (const DsPos& p : kDsPos) if (p.ch == ch && p.col == (int)c->num() && p.row == (int)r->num()) return p.skill;
    return nullptr;
}
// Al entrar en learn_skill_script: si la habilidad ya estaba aprendida (el juego no hace nada), el punto va a mejorarla
void dsSkillBuy(Game& g, Instance* menu) {
    if (!gDsActive) return;
    const char* s = dsSkillAt(g, menu);
    if (!s || gnum(g, std::string(s) + "_on") != 1 || gnum(g, "point_skill") <= 0) return;
    int& n = gDsExtra[s];
    if (n >= kDsExtraMax) return;
    n++; gset(g, "point_skill", gnum(g, "point_skill") - 1);
    auto it = g.d.scriptByName.find("player_stat_adjust_script");
    if (it != g.d.scriptByName.end()) { Ctx c; c.self = menu; c.other = menu; g.runScript(it->second, c, nullptr, 0); }
    logf("[darksouls] habilidad %s: +%d %%\n", s, dsBonoPct(n));
    if (gLogroToast) gLogroToast("+" + std::to_string(dsBonoPct(n)) + " %  (" + std::to_string(n) + "/" + std::to_string(kDsExtraMax) + ")");
}
void dsSkillSaved(Game& g) { if (gDsActive) dsExtraWrite((int)gnum(g, "save_current")); }
static std::string gDsSkillInfo; static int gDsSkillInfoFrames = 0;
void dsSkillDraw(Game& g, Instance* menu) {   // texto de la pantalla de habilidades
    if (!gDsActive) return;
    const char* s = dsSkillAt(g, menu);
    int vc = var(g, "menu_level"); const Value* c = vc >= 0 && menu ? menu->vars.get(vc) : nullptr;
    if (!c || c->num() < 2) return;
    bool es = gMods.lang == 1;
    if (!s) gDsSkillInfo = es ? "Dark Souls: esta habilidad no admite puntos extra" : "Dark Souls: this skill takes no extra points";
    else if (gnum(g, std::string(s) + "_on") == 0) gDsSkillInfo = es ? "Dark Souls: al aprenderla podrás mejorarla" : "Dark Souls: learn it first to upgrade it";
    else {
        int n = gDsExtra.count(s) ? gDsExtra[s] : 0;
        gDsSkillInfo = "Dark Souls: +" + std::to_string(dsBonoPct(n)) + " % (" + std::to_string(n) + "/" + std::to_string(kDsExtraMax) + ")"
            + (n < kDsExtraMax ? (es ? "  -  \x11 gasta 1 punto: +" + dsPaso(n) + " %" : "  -  \x11 spend 1 point: +" + dsPaso(n) + " %") : (es ? "  -  máximo" : "  -  max"));
    }
    gDsSkillInfoFrames = 3;
}
// Contador junto a cada icono. Se dibuja al terminar draw_skill_menu_script, en las coordenadas del menu del juego.
void dsSkillCounts(Game& g, Instance* menu) {
    if (!gDsActive || !menu) return;
    int vx = var(g, "menu_x"), vy = var(g, "menu_y");
    const Value* mx = vx >= 0 ? menu->vars.get(vx) : nullptr; const Value* my = vy >= 0 ? menu->vars.get(vy) : nullptr;
    if (!mx || !my) return;
    int ch = (int)gnum(g, "player_current");
    for (const DsPos& p : kDsPos) {
        auto it = p.ch == ch ? gDsExtra.find(p.skill) : gDsExtra.end();
        if (it == gDsExtra.end() || it->second <= 0) continue;
        std::string t = std::to_string(it->second);
        double x = mx->num() + p.x + 6, y = my->num() + p.y + 6;
        overlayRect((float)x - 2, (float)y, (float)x + 10 * t.size() + 2, (float)y + 17, 0, 0.85f);
        overlayText(g, x, y, t, 0.4, 0x00E0FF, 1);
    }
}
void dsSkillOverlay(Game& g) {
    if (gDsSkillInfoFrames <= 0) return;
    gDsSkillInfoFrames--;
    overlayBegin(g);
    int W, H; overlaySize(W, H);
    overlayRect(W * 0.5f - 300, 2, W * 0.5f + 300, 28, 0, 0.8f);
    overlayText(g, W * 0.5f - 290, 5, gDsSkillInfo, 0.4, 0x00E0FF, 1);
}
// Habilidades de combate: su numero se usa dentro de scripts concretos (no en los atributos). X_on solo se escala mientras
// corre uno de esos codigos, y vuelve a 1 en cualquier otro que se llame desde dentro (muchos preguntan "== 1").
// El orden de los bits es el de la tabla de vm.cpp.
static const char* const kDsCombat[] = {"empower", "finisher", "flinch", "greater", "ind", "lord", "monk", "shatter", "tenacity", "void"};
static uint32_t gDsCombatCur = 0;
bool dsCombatActive() { return gDsCombatCur != 0 || (gDsActive && !gDsExtra.empty()); }
uint32_t dsCombatSet(Game& g, uint32_t mask) {
    uint32_t prev = gDsCombatCur;
    if (mask == prev) return prev;
    for (int i = 0; i < 10; i++) {
        uint32_t bit = 1u << i;
        if ((mask & bit) == (prev & bit)) continue;
        auto it = gDsExtra.find(kDsCombat[i]);
        if (it == gDsExtra.end() || it->second <= 0) continue;
        std::string v = std::string(kDsCombat[i]) + "_on";
        double x = gnum(g, v);
        if ((mask & bit) && x == 1) gset(g, v, 1 + dsBono(it->second));
        else if (!(mask & bit) && x > 1) gset(g, v, 1);
    }
    gDsCombatCur = mask;
    return prev;
}
bool dsSoulBefore(Game& g, double v[5]) {
    if (!gDsActive) return false;
    const char* n[5] = {"move_speed", "attack_speed", "life_leech_add", "spell_leech_add", "def_add"};
    for (int i = 0; i < 5; i++) v[i] = gnum(g, n[i]);
    return true;
}
void dsSoulAfter(Game& g, const double v[5]) {
    const char* n[4] = {"move_speed", "attack_speed", "life_leech_add", "spell_leech_add"};
    const double max[4] = {0.5, 0.5, 0.2, 0.2};
    for (int i = 0; i < 4; i++) if (gnum(g, n[i]) > v[i] + max[i]) gset(g, n[i], v[i] + max[i]);
}
// Reduccion de dano (fisico y magico) y de coste de mana como mucho del 80 %: el multiplicador no baja de 0.2
void dsFloor(Game& g) {
    if (!gDsActive) return;
    for (const char* n : {"def_add", "res_add", "mana_cost_mult"}) if (gnum(g, n) < 0.2) gset(g, n, 0.2);
}
// Dark Souls: se llama al terminar nme_difficulty_script (self = el enemigo recien creado)
void dsScaleEnemy(Game& g, Instance* e) {
    if (!gDsActive || gDsLoop <= 0 || !e) return;
    double hp = 1 + 0.5 * gDsLoop, atk = 1 + 0.25 * gDsLoop;
    auto mul = [&](const char* n, double k) { int v = var(g, n); const Value* x = v >= 0 ? e->vars.get(v) : nullptr; if (x) iset(g, e, n, std::round(x->num() * k)); };
    int v = var(g, "hp"); double antes = v >= 0 && e->vars.get(v) ? e->vars.get(v)->num() : 0;
    mul("hp", hp); if (v >= 0 && e->vars.get(v)) iset(g, e, "hp_max", e->vars.get(v)->num());
    static int avisos = 0; if (avisos < 8 && v >= 0 && e->vars.get(v)) { avisos++; logf("[darksouls] %s: vida %.0f -> %.0f\n", g.d.objects[e->obj].name.c_str(), antes, e->vars.get(v)->num()); }
    for (const char* n : {"set_atk_str", "set_mag_str", "atk_str", "mag_str"}) mul(n, atk);
}
// Experiencia para subir del nivel lv con el tope en 99. Hasta el 19, la del juego (35 x nivel^2); desde el 20, curva plana
// elegida por el usuario (7-12): 12600 por nivel, unos 996 mil del 20 al 99.
double mqXpNeed(double lv) { return lv < 20 ? 35 * lv * lv : 12600; }
bool mqCapBefore(Game& g, double& xp, double& lv) {
    if (!mqCap99Active()) return false;
    xp = gnum(g, "xp"); lv = gnum(g, "wyatt_lv");
    return lv >= 19;
}
void mqCapAfter(Game& g, Instance* p, double xp, double lv) {
    double now = gnum(g, "wyatt_lv");
    if (now < 20 || lv >= nivelTope()) return;   // en el tope se queda el comportamiento del juego (barra llena)
    double need = mqXpNeed(lv);
    gset(g, "xp_max", mqXpNeed(now));   // el Step del juego lo acaba de poner con su formula
    if (now > lv) { gset(g, "xp", xp - need); return; }   // subio el propio juego (19 -> 20): se conserva lo que sobra
    if (xp < need) { gset(g, "xp", xp); return; }
    gset(g, "xp", xp - need);
    gset(g, "wyatt_lv", lv + 1);
    gset(g, "point_stat", gnum(g, "point_stat") + 1);
    gset(g, "point_skill", gnum(g, "point_skill") + 1);
    gset(g, "xp_max", mqXpNeed(lv + 1));
    auto it = g.d.scriptByName.find("player_stat_adjust_script");
    if (p && it != g.d.scriptByName.end()) { Ctx c; c.self = p; c.other = p; g.runScript(it->second, c, nullptr, 0); }
    iset(g, p, "hp", gnum(g, "set_hp"));
    iset(g, p, "mp", gnum(g, "set_mp"));
    if (Instance* c = gc(g)) {   // el mismo anuncio de subida de nivel
        iset(g, c, "lv_slide", 1); iset(g, c, "lv_delay", 60);
        if (p) { iset(g, c, "lv_x", p->x); iset(g, c, "lv_y", p->y - 192); }
    }
    logf("[nivel] %.0f (tope %.0f)\n", lv + 1, nivelTope());
}
// Pantalla de Estado: a partir del 20 el juego escribe "MAX"; con el tope en 99 se muestra la experiencia
std::string mqXpText(Game& g) {
    if (!mqCap99Active() || gnum(g, "wyatt_lv") >= nivelTope()) return "";
    return std::to_string((long long)gnum(g, "xp")) + "/" + std::to_string((long long)gnum(g, "xp_max"));
}
bool lv1Active() { return gLv1Active; }   // vm.cpp: experiencia congelada en modo Nivel 1
// Cada paso: decide si la partida que empieza es de Nivel 1 y aplica sus reglas
static void lv1Step(Game& g) {
    if (gSt != St::Off) { gLv1Active = false; return; }   // el Boss Rush carga sus propios estados
    const std::string& rn = roomName(g);
    if (rn == "start_game") { gLv1Active = false; gLv1Decided = false; if (!gLv1Pending) gLv1NewGame = false; return; }
    if (rn == "char_room") gLv1NewGame = true;   // seleccion de personaje: es una partida nueva (Continuar no pasa por aqui)
    if (isMenuRoomPub(rn)) return;
    int po = objIdx(g, "player_wyatt");
    if (po < 0 || !g.firstOf(po)) return;
    if (!gLv1Decided) {
        gLv1Decided = true;
        int slot = (int)gnum(g, "save_current");
        std::vector<int> v = lv1Slots();
        bool had = std::find(v.begin(), v.end(), slot) != v.end();
        if (gLv1NewGame) {
            if (gLv1Pending && !had) v.push_back(slot);
            if (!gLv1Pending && had) v.erase(std::remove(v.begin(), v.end(), slot), v.end());
            if (gLv1Pending != had) lv1Write(v);
            gLv1Active = gLv1Pending;
        } else gLv1Active = had;
        if (gLv1Active) logf("[nivel1] modo Nivel 1 activo en la ranura %d (%s)\n", slot, gLv1NewGame ? "partida nueva" : "partida cargada");
        gLv1Pending = false; gLv1NewGame = false;
    }
    if (!gLv1Active) return;
    if (gnum(g, "xp") != 0) gset(g, "xp", 0);   // nunca se llena la barra: siempre nivel 1
    for (const char* w : {"wep_1", "wep_2", "wep_3", "wep_4", "wep_5"}) if (gnum(g, w) < 1) gset(g, w, 1);
    for (const char* s : {"purgatory_lv", "raven_lv", "seraphic_lv", "shell_lv"}) if (gnum(g, s) < 1) gset(g, s, 1);
    if (gnum(g, "skill_jump") < 1) gset(g, "skill_jump", 1);
    // todas las armaduras: nivel base (se pueden seguir mejorando); la 15 solo existe a nivel 3 (como la da el juego)
    for (int k = 1; k <= 16; k++) {
        std::string a = "armor_" + std::to_string(k);
        if (gnum(g, a) < 1) gset(g, a, k == 15 ? 3 : 1);
    }
    // 3 Master Scroll (objeto 64, +1 Skill Cancel cada uno); sheath_max los suma igual que los scripts del juego
    double scrolls = gnum(g, "item_64");
    if (scrolls < 3) { gset(g, "item_64", 3); gset(g, "sheath_max", gnum(g, "sheath_max") + (3 - scrolls)); }
    static bool logged = false;
    if (!logged) {
        logged = true;
        int n = 0; for (int k = 1; k <= 16; k++) if (gnum(g, "armor_" + std::to_string(k)) >= 1) n++;
        logf("[nivel1] armaduras %d de 16, Master Scroll %.0f, sheath_max %.0f\n", n, gnum(g, "item_64"), gnum(g, "sheath_max"));
    }
}

void bossRushModeInit(Game& g) {
    gRenameHook = onRename;
    gViewDrawHook = viewDraw;
    (void)g;
}

// Entrada del mando (antes del paso del juego). Devuelve true si el juego queda en pausa este frame.
bool bossRushModeInput(Game& g, uint32_t b, bool menuOpen) {
    uint32_t pr = b & ~gPrev; gPrev = b;
    auto clearPad = [&]() { for (bool& x : g.in.gpBtn) x = false; for (float& a : g.in.gpAxis) a = 0; };
    if (gBlock) { if (b == 0) gBlock = false; else { clearPad(); return gMqMenu || gSt == St::Menu || gSt == St::Dead || gSt == St::Done; } }
    if (menuOpen) return false;
    if (gSt == St::Off) {
        if (!onTitleMenu(g) || !unlocked(g)) { gOnExtraRow = false; gMqMenu = false; return false; }
        Instance* c = gc(g);
        int page = (int)ivar(g, c, "intro_page");
        auto cursorSound = [&]() {
            callFn(g, "audio_play_sound", {Value((double)(g.d.soundByName.count("sfx_cursor") ? g.d.soundByName["sfx_cursor"] : -1)), Value(1.0), Value(0.0)});
        };
        auto toPage = [&](int p) {   // como el juego al cambiar de pagina: el menu vuelve a entrar deslizandose
            iset(g, c, "intro_page", p); iset(g, c, "intro_menu_fade", 0);
            iset(g, c, "menu_level", p == 2 ? 0 : 1); iset(g, c, "cursor_y", 318); iset(g, c, "menu_delay", 10);
        };
        if (page == 0) { gOnExtraRow = false; gMqMenu = gDsMenu = false; gLv1Pending = gMqPending = gDsPending = false; return false; }   // menu principal: sin cambios
        if (gDsMenu) {   // submenu de Dark Souls
            clearPad();
            iset(g, c, "menu_level", 0); iset(g, c, "cursor_y", 410);
            int n = (int)gDsList.size();
            if (pr & 1) gDsRow = (gDsRow + 2) % 3;
            if (pr & 2) gDsRow = (gDsRow + 1) % 3;
            if (n && gDsRow == 0 && (pr & (4 | 8))) gDsPick = (gDsPick + ((pr & 4) ? n - 1 : 1)) % n;
            if ((pr & 16) && gDsRow == 1 && n) {
                gDsSrc = gDsList[gDsPick]; gDsMenu = false; gDsPending = true; gLv1Pending = gMqPending = false; toPage(1); gBlock = true;
                logf("[darksouls] partida nueva desde la ranura %d: NG+%d, personaje %d, %d datos\n", gDsSrc.slot, gDsSrc.loop, gDsSrc.ch, (int)gDsSrc.vals.size());
            } else if (((pr & 16) && gDsRow == 2) || (pr & 32)) { gDsMenu = false; gBlock = true; }
            return true;
        }
        if (gMqMenu) {   // submenu de Masterquest
            clearPad();
            iset(g, c, "menu_level", 0); iset(g, c, "cursor_y", 410);
            uint32_t act = pr, dirs = b & 15;
            if (dirs) { if (++gRepeat > 24 && gRepeat % 4 == 0) act |= dirs; } else gRepeat = 0;
            if (act & 1) gMqRow = (gMqRow + 5) % 6;
            if (act & 2) gMqRow = (gMqRow + 1) % 6;
            int dir = (act & 4) ? -1 : (act & 8) ? 1 : 0;
            if (dir && gMqRow == 0) gMqSet.mult = (gMqSet.mult - 1 + 3 + dir) % 3 + 1;
            if (dir && gMqRow == 1) gMqSet.extra = (gMqSet.extra + 7 + dir) % 7;
            if (dir && gMqRow == 2) gMqSet.any = !gMqSet.any;
            if (dir && gMqRow == 3) gMqSet.cap99 = !gMqSet.cap99;
            if ((pr & 16) && gMqRow == 4) {   // continuar: se elige la dificultad y la partida queda marcada como Masterquest
                gMqMenu = false; gMqPending = true; gLv1Pending = gDsPending = false; toPage(1); gBlock = true;
                logf("[masterquest] partida nueva: x%d, %d extra, %s\n", gMqSet.mult, gMqSet.extra, gMqSet.any ? "cualquier enemigo" : "de la zona");
            } else if (((pr & 16) && gMqRow == 5) || (pr & 32)) { gMqMenu = false; gBlock = true; }
            return true;
        }
        if (page == 2) {   // pagina de modos extra
            clearPad();
            iset(g, c, "menu_level", 0); iset(g, c, "cursor_x", 320); iset(g, c, "cursor_y", 314 + 40 * gExtraRow);
            if (pr & (1 | 2)) { gExtraRow = (gExtraRow + ((pr & 1) ? 4 : 1)) % 5; cursorSound(); }
            else if (pr & 32) { toPage(1); gBlock = true; }
            else if ((pr & 16) && ivar(g, c, "menu_delay") <= 0) {
                gBlock = true;
                if (gExtraRow == 0) { gSt = St::Menu; gMenuRow = 0; if (!charAvailable(g, gChar)) gChar = 1; }
                else if (gExtraRow == 1) { gLv1Pending = true; gLv1NewGame = false; gMqPending = gDsPending = false; toPage(1); logf("[nivel1] partida nueva en modo Nivel 1\n"); }
                else if (gExtraRow == 2) { gMqMenu = true; gMqRow = 0; }
                else if (gExtraRow == 3) { dsScan(g); gDsMenu = true; gDsRow = 0; }
                else toPage(1);
            }
            return false;   // sin pausa: la pagina tiene que entrar deslizandose y descontar menu_delay
        }
        if (page != 1) return false;
        int level = (int)ivar(g, c, "menu_level");
        if (gLv1Pending || gMqPending || gDsPending) {   // modo elegido: solo las cuatro dificultades (Goibniu y Arena son otros modos)
            if ((pr & 1) && level == 1) { clearPad(); iset(g, c, "menu_level", 4); cursorSound(); gBlock = true; return true; }
            if ((pr & 2) && level >= 4) { clearPad(); iset(g, c, "menu_level", 1); cursorSound(); gBlock = true; return true; }
            return false;
        }
        if (gOnExtraRow) {
            clearPad();
            iset(g, c, "menu_level", 0); iset(g, c, "cursor_y", 226);
            if (pr & 1) { gOnExtraRow = false; iset(g, c, "menu_level", ivar(g, c, "menu_level_max")); cursorSound(); gBlock = true; }
            else if (pr & 2) { gOnExtraRow = false; iset(g, c, "menu_level", 1); cursorSound(); gBlock = true; }
            else if (pr & 16) { gOnExtraRow = false; gExtraRow = 0; toPage(2); gBlock = true; }
            else if (pr & 32) { gOnExtraRow = false; toPage(0); gBlock = true; }
            return true;
        }
        if ((pr & 1) && level == 1 && ivar(g, c, "menu_delay") <= 0) {
            gOnExtraRow = true; iset(g, c, "menu_level", 0); iset(g, c, "cursor_y", 226); cursorSound(); clearPad(); gBlock = true;
            return true;
        }
        return false;
    }
    if (gSt == St::Menu) {
        clearPad();
        uint32_t act = pr, dirs = b & 15;
        if (dirs) { if (++gRepeat > 24 && gRepeat % 4 == 0) act |= dirs; } else gRepeat = 0;
        if (act & 1) gMenuRow = (gMenuRow + 3) % 4;
        if (act & 2) gMenuRow = (gMenuRow + 1) % 4;
        int dir = (act & 4) ? -1 : (act & 8) ? 1 : 0;
        if (dir && gMenuRow == 0) { int c = gChar; do { c = (c + 3 + dir) % 4 + 1; } while (!charAvailable(g, c)); gChar = c; }
        if (dir && gMenuRow == 1) gModeRandom = !gModeRandom;
        if (pr & 16) {
            if (gMenuRow == 2) { if (Instance* c = gc(g)) { iset(g, c, "intro_page", 0); iset(g, c, "menu_level", 1); } startRun(g); gBlock = true; return false; }
            if (gMenuRow == 3) { gSt = St::Off; gBlock = true; }
        }
        if (pr & 32) { gSt = St::Off; gBlock = true; }
        return true;
    }
    if (gSt == St::Dead) {
        clearPad();
        if (pr & (1 | 2)) gMenuRow = 1 - gMenuRow;
        if (pr & 16) {
            if (gMenuRow == 0) { gTries++; gSt = St::Restart; gTitleAt = -1; g.restartRequested = true; gBlock = true; return false; }
            gSt = St::Done; gBlock = true;
        }
        return true;
    }
    if (gSt == St::Done) {
        clearPad();
        if (pr & (16 | 32)) { finish(g, true); gBlock = true; return false; }
        return true;
    }
    return false;
}

// Cada paso de la logica (antes del paso del juego)
bool testFileExists(const std::string& saveDir, const std::string& base);   // debugtour.cpp
void bossRushModeStep(Game& g) {
    recorderStep(g);
    lv1Step(g);
    mqStep(g);
    dsStep(g);
    {   // pruebas en la Vita: save/bossrush_auto arranca el Boss Rush solo en el titulo (Wyatt, modo fiel)
        static int autoState = -1;
        if (autoState < 0) autoState = testFileExists(gSaveDir, "bossrush_auto") ? 1 : 0;
        if (autoState == 1 && gSt == St::Off && roomName(g) == "start_game" && gc(g) && g.frame > 300) {
            autoState = 2; gChar = 1; gModeRandom = 0; logf("[bossrush] arranque automatico (save/bossrush_auto)\n"); startRun(g);
        }
    }
    if (gSt == St::Off || gSt == St::Menu || gSt == St::Done) return;
    const std::string& rn = roomName(g);
    if (gSt == St::Restart) {
        if (rn != "start_game" || g.pendingRoom >= 0) return;
        if (gTitleAt < 0) gTitleAt = g.frame;
        if (g.frame - gTitleAt >= 30) gSt = St::Load;
        return;
    }
    if (gSt != St::Load && rn == "start_game") { logf("[bossrush] vuelta al titulo: se abandona\n"); finish(g, false); return; }
    if (gSt == St::Load) {
        if (g.pendingRoom >= 0) return;
        while (gIdx < (int)gRun.size() && !loadBoss(g, gRun[gIdx])) { gResults.push_back({gRun[gIdx], 0, false, false}); gIdx++; }
        if (gIdx >= (int)gRun.size()) { gSt = St::Done; return; }
        gSt = St::Fight; gFightAt = g.frame; gRatingSeen = false; gPlaced = gRunSnap[gIdx] || entMode(gRun[gIdx]) == 'O';
        return;
    }
    int rating = objIdx(g, "boss_rating");
    static int killAfter = std::getenv("VS_BRKILL") ? std::atoi(std::getenv("VS_BRKILL")) : -1;   // pruebas: el jefe cae a los N frames
    if (killAfter > 0 && gSt == St::Fight && g.frame - gFightAt == killAfter) {
        std::vector<std::string> objs = {kBosses[gRun[gIdx]].obj};
        if (kBosses[gRun[gIdx]].n == 3) objs = {"ruckjahl_head", "ruckjahl_core", "ruckjahl_chest", "ruckjahl_back", "ruckjahl_shoulder"};
        if (kBosses[gRun[gIdx]].n == 7) objs = {"evil_dhistahn", "shin_azudor"};
        for (auto& on : objs) { int o = objIdx(g, on.c_str()); if (o >= 0) for (Instance* i : g.instancesOf(o)) iset(g, i, "hp", 0); }
        logf("[bossrush] prueba: vida de %s a 0\n", kBosses[gRun[gIdx]].name);
    }
    if (gSt == St::Fight && !gPlaced && rn == kBosses[gRun[gIdx]].room) {
        // como al cruzar una puerta (player_wyatt Step, trans 2 / 1): entrada izquierda o derecha que define la sala
        int po = objIdx(g, "player_wyatt");
        Instance* p = po >= 0 ? g.firstOf(po) : nullptr;
        if (p) {
            double yl = gnum(g, "start_left_top"), yr = gnum(g, "start_right_top");
            bool right = entMode(gRun[gIdx]) == 'R' ? yr > 0 : yl <= 0;
            if (right) { p->x = g.roomW - 80; p->y = yr; } else { p->x = 80; p->y = yl; }
            iset(g, p, "safe_x", p->x); iset(g, p, "safe_y", p->y);
            p->hspeed = 0; p->vspeed = 0; geomTouchObj(p->obj); gGeomEpoch++;
            gPlaced = true;
            logf("[bossrush] entrada en %s: %.0f, %.0f\n", rn.c_str(), p->x, p->y);
        }
    }
    if (gSt == St::Fight) {
        if (rn == "ending_room" && !gRatingSeen) {   // Anemone verdadera: al caer empieza el final del juego
            gRatingSeen = true; gResults.push_back({gRun[gIdx], g.frame - gFightAt, true, (bool)gRunSnap[gIdx]});
            logf("[bossrush] victoria contra %s (final del juego)\n", kBosses[gRun[gIdx]].name); gSt = St::Won; gWonAt = g.frame; return;
        }
        if (rn == "death_room") { gSt = St::Dead; gMenuRow = 0; logf("[bossrush] derrota contra %s\n", kBosses[gRun[gIdx]].name); return; }
        bool r = rating >= 0 && !g.instancesOf(rating).empty();
        if (r && !gRatingSeen) {
            gRatingSeen = true;
            gResults.push_back({gRun[gIdx], g.frame - gFightAt, true, (bool)gRunSnap[gIdx]});
            logf("[bossrush] victoria contra %s en %d s\n", kBosses[gRun[gIdx]].name, (g.frame - gFightAt) / 60);
        }
        if (gRatingSeen && !r) { gSt = St::Won; gWonAt = g.frame; }
        static int skipAfter = std::getenv("VS_BRSKIP") ? std::atoi(std::getenv("VS_BRSKIP")) : -1;   // pruebas: limite por jefe
        if (skipAfter > 0 && !gRatingSeen && g.frame - gFightAt > skipAfter) {
            logf("[bossrush] prueba: %s no termina en %d frames (sala %s)\n", kBosses[gRun[gIdx]].name, skipAfter, rn.c_str());
            gResults.push_back({gRun[gIdx], 0, false, (bool)gRunSnap[gIdx]}); gSt = St::Won; gWonAt = g.frame;
        }
        return;
    }
    if (gSt == St::Won && g.frame - gWonAt > 90) {
        gIdx++; gTries = 0;
        if (gIdx >= (int)gRun.size()) { gSt = St::Done; logf("[bossrush] completado\n"); }
        else { gSt = St::Restart; gTitleAt = -1; g.restartRequested = true; }
    }
}

// Capa del runner (pantalla): submenu, marcador y resultados. Devuelve true si dibujo algo.
bool bossRushModeOverlay(Game& g) {
    dsSkillOverlay(g);
    if (gSt == St::Off && gDsMenu) {
        overlayBegin(g);
        int W, H; overlaySize(W, H);
        float x0 = W * 0.5f - 320, y0 = H * 0.5f - 150, x1 = W * 0.5f + 320, y1 = H * 0.5f + 150;
        overlayRect(0, 0, (float)W, (float)H, 0, 0.5f);
        overlayRect(x0, y0, x1, y1, 0x201010, 0.94f);
        overlayRect(x0, y0, x1, y0 + 3, 0x00CCFF, 1);
        overlayText(g, x0 + 20, y0 + 12, "DARK SOULS", 0.6, 0x00CCFF, 1);
        bool es = gMods.lang == 1;
        std::string src = es ? "No hay partidas guardadas" : "No saved games", note;
        if (!gDsList.empty()) {
            const DsSource& d = gDsList[gDsPick];
            src = std::string(es ? "Origen: < Ranura " : "Source: < Slot ") + std::to_string(d.slot) + ", " + dsCharName(d.ch) + (es ? ", nivel " : ", level ") + std::to_string(d.lv) + " >";
            note = "NG+" + std::to_string(d.loop) + (es ? ": enemigos con vida +" : ": enemy health +") + std::to_string(50 * d.loop) + (es ? " % y daño +" : " % and damage +") + std::to_string(25 * d.loop) + " %";
            note += (es ? ", experiencia x" : ", experience x") + std::to_string(1L << std::min(d.loop, 20));
            note += std::string("|") + (es ? "En la selección de personaje, elige a " : "At character select, pick ") + dsCharName(d.ch) + ".";
        }
        std::string rows[3] = {src, es ? "Elegir dificultad y empezar" : "Choose difficulty and start", es ? "Volver" : "Back"};
        for (int k = 0; k < 3; k++) {
            float y = y0 + 64 + k * 38;
            if (k == gDsRow) overlayRect(x0 + 10, y - 4, x1 - 10, y + 28, 0x604020, 0.95f);
            overlayText(g, x0 + 24, y, rows[k], 0.45, k == gDsRow ? 0x00E0FF : 0xFFFFFF, 1);
        }
        size_t bar = note.find('|');
        if (bar != std::string::npos) {
            overlayText(g, x0 + 20, y0 + 190, note.substr(0, bar), 0.36, 0xD0D0D0, 1);
            overlayText(g, x0 + 20, y0 + 216, note.substr(bar + 1), 0.36, 0xD0D0D0, 1);
        }
        overlayText(g, x0 + 20, y1 - 32, es ? "\x11 elegir - Izq/Der cambiar - \x12 volver. La partida de origen solo se lee." : "\x11 select - Left/Right change - \x12 back. The source save is only read.", 0.35, 0xB0B0B0, 1);
        return true;
    }
    if (gSt == St::Off && gMqMenu) {
        overlayBegin(g);
        int W, H; overlaySize(W, H);
        float x0 = W * 0.5f - 320, y0 = H * 0.5f - 190, x1 = W * 0.5f + 320, y1 = H * 0.5f + 210;
        overlayRect(0, 0, (float)W, (float)H, 0, 0.5f);
        overlayRect(x0, y0, x1, y1, 0x201010, 0.94f);
        overlayRect(x0, y0, x1, y0 + 3, 0x00CCFF, 1);
        overlayText(g, x0 + 20, y0 + 12, "MASTERQUEST", 0.6, 0x00CCFF, 1);
        bool es = gMods.lang == 1;
        std::string rows[6] = {std::string(es ? "Multiplicador de enemigos" : "Enemy multiplier") + ": < x" + std::to_string(gMqSet.mult) + " >",
                               std::string(es ? "Enemigos extra al azar por sala" : "Random extra enemies per room") + ": < " + std::to_string(gMqSet.extra) + " >",
                               std::string(es ? "Tipos de los extra" : "Extra enemy types") + ": < " + (gMqSet.any ? (es ? "Cualquiera" : "Any") : (es ? "De la zona" : "From the area")) + " >",
                               std::string(es ? "Nivel máximo" : "Level cap") + ": < " + (gMqSet.cap99 ? "99" : es ? "20 (como el juego)" : "20 (as in the game)") + " >",
                               es ? "Elegir dificultad y empezar" : "Choose difficulty and start", es ? "Volver" : "Back"};
        for (int k = 0; k < 6; k++) {
            float y = y0 + 64 + k * 38;
            if (k == gMqRow) overlayRect(x0 + 10, y - 4, x1 - 10, y + 28, 0x604020, 0.95f);
            overlayText(g, x0 + 24, y, rows[k], 0.45, k == gMqRow ? 0x00E0FF : 0xFFFFFF, 1);
        }
        overlayText(g, x0 + 20, y0 + 300, es ? "Las salas con jefe no cambian. Con muchos enemigos bajan los fps." : "Boss rooms do not change. Many enemies lower the frame rate.", 0.36, 0xD0D0D0, 1);
        overlayText(g, x0 + 20, y1 - 32, es ? "\x11 elegir - Izq/Der cambiar - \x12 volver." : "\x11 select - Left/Right change - \x12 back.", 0.35, 0xB0B0B0, 1);
        return true;
    }
    if (gSt == St::Off) return false;
    overlayBegin(g);
    int W, H; overlaySize(W, H);
    char b[160];
    if (gSt == St::Menu) {
        float x0 = W * 0.5f - 320, y0 = H * 0.5f - 190, x1 = W * 0.5f + 320, y1 = H * 0.5f + 190;
        overlayRect(0, 0, (float)W, (float)H, 0, 0.5f);
        overlayRect(x0, y0, x1, y1, 0x201010, 0.94f);
        overlayRect(x0, y0, x1, y0 + 3, 0x00CCFF, 1);
        overlayText(g, x0 + 20, y0 + 12, "BOSS RUSH", 0.6, 0x00CCFF, 1);
        std::string rows[4] = {std::string("Personaje: < ") + kChars[gChar] + " >",
                               std::string("Modo: < ") + (gModeRandom ? "Aleatorio" : "Fiel a cada encuentro") + " >",
                               "Empezar", "Volver"};
        for (int k = 0; k < 4; k++) {
            float y = y0 + 64 + k * 38;
            if (k == gMenuRow) overlayRect(x0 + 10, y - 4, x1 - 10, y + 28, 0x604020, 0.95f);
            overlayText(g, x0 + 24, y, rows[k], 0.45, k == gMenuRow ? 0x00E0FF : 0xFFFFFF, 1);
        }
        int n = countSnaps(gChar);
        std::snprintf(b, sizeof b, "%d jefes seguidos. Con el estado grabado de tu partida: %d de %d.", kNumBosses, n, kNumBosses);
        overlayText(g, x0 + 20, y0 + 230, b, 0.36, 0xD0D0D0, 1);
        overlayText(g, x0 + 20, y0 + 256, "Los demás: tu partida más avanzada, con todo el equipo.", 0.36, 0xD0D0D0, 1);
        overlayText(g, x0 + 20, y0 + 282, gModeRandom ? "Aleatorio: armaduras, accesorios, almas y remates al azar (lo equipado se queda)."
                                                      : "Cada jefe se graba solo al llegar a él jugando la historia.", 0.36, 0xD0D0D0, 1);
        overlayText(g, x0 + 20, y1 - 32, "\x11 elegir - Izq/Der cambiar - \x12 volver. Los guardados no se tocan.", 0.35, 0xB0B0B0, 1);
        return true;
    }
    if (gSt == St::Fight || gSt == St::Won || gSt == St::Load || gSt == St::Restart) {
        if (gIdx < (int)gRun.size()) {
            char t[16]; fmtTime(gSt == St::Fight ? g.frame - gFightAt : 0, t, sizeof t);
            std::snprintf(b, sizeof b, "BOSS RUSH %d/%d  %s  %s", gIdx + 1, (int)gRun.size(), kBosses[gRun[gIdx]].name, t);
            overlayRect(W * 0.5f - 230, H - 30.f, W * 0.5f + 230, H - 6.f, 0, 0.55f);
            overlayText(g, W * 0.5 - 220, H - 28.0, b, 0.38, 0x00CCFF, 1);
        }
        return true;
    }
    if (gSt == St::Dead) {
        float x0 = W * 0.5f - 260, y0 = H * 0.5f - 90, x1 = W * 0.5f + 260, y1 = H * 0.5f + 90;
        overlayRect(x0, y0, x1, y1, 0x101020, 0.94f);
        std::snprintf(b, sizeof b, "Derrota contra %s", kBosses[gRun[gIdx]].name);
        overlayText(g, x0 + 20, y0 + 14, b, 0.5, 0x4060FF, 1);
        const char* rows[2] = {"Reintentar este jefe", "Terminar el Boss Rush"};
        for (int k = 0; k < 2; k++) {
            float y = y0 + 70 + k * 38;
            if (k == gMenuRow) overlayRect(x0 + 10, y - 4, x1 - 10, y + 28, 0x604020, 0.95f);
            overlayText(g, x0 + 24, y, rows[k], 0.45, k == gMenuRow ? 0x00E0FF : 0xFFFFFF, 1);
        }
        return true;
    }
    if (gSt == St::Done) {
        float x0 = W * 0.5f - 330, y0 = 20, x1 = W * 0.5f + 330, y1 = H - 20.f;
        overlayRect(0, 0, (float)W, (float)H, 0, 0.6f);
        overlayRect(x0, y0, x1, y1, 0x201010, 0.95f);
        int won = 0, total = 0; for (auto& r : gResults) if (r.won) { won++; total += r.frames; }
        char t[16]; fmtTime(total, t, sizeof t);
        std::snprintf(b, sizeof b, "BOSS RUSH - %s: %d de %d jefes, %s", kChars[gChar], won, (int)gRun.size(), t);
        overlayText(g, x0 + 16, y0 + 10, b, 0.48, 0x00CCFF, 1);
        float y = y0 + 50;
        for (auto& r : gResults) {
            fmtTime(r.frames, t, sizeof t);
            std::snprintf(b, sizeof b, "%-20s %s %s", kBosses[r.boss].name, r.won ? t : "-", r.won ? (r.snap ? "" : "(todo el equipo)") : (kBosses[r.boss].ent == 'X' ? "(sin grabar: llega a él en la historia)" : "(no terminado)"));
            overlayText(g, x0 + 24, y, b, 0.34, r.won ? 0xFFFFFF : 0x9090A0, 1);
            y += 22; if (y > y1 - 50) break;
        }
        overlayText(g, x0 + 16, y1 - 30, "\x11 volver al título", 0.36, 0xB0B0B0, 1);
        return true;
    }
    return false;
}

} // namespace vs
