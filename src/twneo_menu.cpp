// twneo - in-game options menu (Portuguese).
//
// Opens with F1 on the keyboard or L3 + R3 on the controller. While it is open the game
// receives a neutral controller, and the menu is driven with the D-pad / stick, A, B
// (or arrows, Enter, Esc on the keyboard, or the mouse).

#include "twneo_menu.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#include <cstdlib>

#include <imgui.h>

#include <rex/app/app.h>
#include <rex/hid/input_system.h>
#include <rex/hid/pad.h>
#include <rex/input_keys.h>
#include <rex/path_settings.h>
#include <rex/platform/process.h>
#include <rex/ppc/hook.h>
#include <rex/setting.h>
#include <rex/settings_registry.h>
#include <rex/ui/ui_system.h>
#include <rex/kernel/thread_state.h>
#include <rex/kernel/title_runtime.h>
#include <rex/kernel/object/notification_broadcaster.h>
#include <rex/xam/achievement_manager.h>

namespace {

rex::hid::IInputSystem* g_input = nullptr;
rex::ui::IUISystem* g_ui = nullptr;

// Last time the menu drew a frame. The menu counts as open while it keeps drawing.
std::atomic<int64_t> g_last_draw_ms{0};
std::atomic<bool> g_toggle_pending{false};
// Latest controller state of user 0, written by the game's input poll. The menu reads this
// instead of calling the input system from the UI thread (that deadlocks with the poll).
std::atomic<u64> g_pad_raw{0};
u64 PackPad(const rex::hid::PadState& s) {
  return u64(s.buttons) | (u64(u16(s.thumb_lx)) << 16) | (u64(u16(s.thumb_ly)) << 32);
}

int64_t NowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

bool MenuOpen() { return NowMs() - g_last_draw_ms.load() < 150; }

// ---- Menu preferences (language, show at startup), kept in twneo_menu.txt ----
// Language of this menu: 0 English, 1 Portuguese, 2 Japanese, 3 French (the game's own
// languages plus Portuguese).
int g_lang = 0;
constexpr const char* kLangCodes[] = {"en", "pt", "ja", "fr"};
bool g_launcher_at_start = true;
bool g_kb_player2 = false;  // keyboard as Player 2 (else it is merged with Player 1's controller)
bool g_skip_intro = true;  // press START through the logos and the title screen
bool g_cheat_unlock = false;      // cheats (off by default; not kept in the save)
bool g_cheat_invincible = false;
bool g_cheat_lives = false;
int g_cheat_money = 0;   // 0 normal, 1 x2, 2 x5, 3 x10, 4 always full
int g_cheat_score = 0;   // 0 normal, 1 x2, 2 x5, 3 x10
std::string g_textmod;
std::string g_texpack;      // folder under game\\mods of the active texture pack, or empty
bool g_texpack_set = false; // the prefs name a texture pack (or "none")
bool g_show_fps = false;    // FPS counter in the corner

std::filesystem::path PrefsFile() {
  return std::filesystem::path(REX_PATHS().config_file.Get()).parent_path() / "twneo_menu.txt";
}
// The computer's language, as a menu language: first-run default for the menu and the game text.
int HostLanguage() {
#if defined(_WIN32)
  switch (GetUserDefaultUILanguage() & 0x3FF) {
    case 0x16: return 1;  // LANG_PORTUGUESE
    case 0x11: return 2;  // LANG_JAPANESE
    case 0x0C: return 3;  // LANG_FRENCH
    default: return 0;
  }
#else
  const char* l = std::getenv("LANG");
  if (!l) return 0;
  for (int i = 1; i < 4; ++i)
    if (std::strncmp(l, kLangCodes[i], 2) == 0) return i;
  return 0;
#endif
}

void LoadPrefs() {
  std::ifstream f(PrefsFile());
  if (!f) {  // first run: follow the computer's language, with the bundled translation
    g_lang = HostLanguage();
    std::error_code ec;
    auto root_s = REX_SETTINGS().Find("title.game_root");
    const std::filesystem::path root = root_s ? std::filesystem::path((*root_s)->GetText()) : "game";
    if (g_lang == 1 && std::filesystem::exists(root / "mods" / "pt-br" / "mod.ini", ec)) {
      g_textmod = "pt-br";
      REX_SETTINGS().SetText("kernel.user_language", "1");
    }
    (void)REX_SETTINGS().SetText("hid.mnk_mode", "false");
    return;
  }
  // The keyboard is read by this file (KeyboardPad) and merged into a controller port; the
  // SDK's own keyboard device would take a port of its own and fight the controller for it.
  (void)REX_SETTINGS().SetText("hid.mnk_mode", "false");
  std::string line;
  while (std::getline(f, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const size_t sp = line.find(' ');
    if (sp == std::string::npos) continue;
    const std::string k = line.substr(0, sp), v = line.substr(sp + 1);
    if (k == "language")
      for (int i = 0; i < 4; ++i)
        if (v == kLangCodes[i]) g_lang = i;
    if (k == "launcher") g_launcher_at_start = (v != "off");
    if (k == "skipintro") g_skip_intro = (v != "off");
    if (k == "unlockall") g_cheat_unlock = (v == "on");
    if (k == "invincible") g_cheat_invincible = (v == "on");
    if (k == "infinitelives") g_cheat_lives = (v == "on");
    if (k == "money") g_cheat_money = std::clamp(std::atoi(v.c_str()), 0, 4);
    if (k == "score") g_cheat_score = std::clamp(std::atoi(v.c_str()), 0, 3);
    if (k == "keyboard") g_kb_player2 = (v == "p2");
    if (k == "textmod") g_textmod = (v == "none") ? std::string() : v;
    if (k == "texpack") { g_texpack = (v == "none") ? std::string() : v; g_texpack_set = true; }
    if (k == "showfps") g_show_fps = (v == "on");
  }
}
void SavePrefs() {
  std::ofstream f(PrefsFile(), std::ios::trunc);
  f << "language " << kLangCodes[g_lang] << "\n";
  f << "launcher " << (g_launcher_at_start ? "on" : "off") << "\n";
  f << "skipintro " << (g_skip_intro ? "on" : "off") << "\n";
  f << "unlockall " << (g_cheat_unlock ? "on" : "off") << "\n";
  f << "invincible " << (g_cheat_invincible ? "on" : "off") << "\n";
  f << "infinitelives " << (g_cheat_lives ? "on" : "off") << "\n";
  f << "money " << g_cheat_money << "\n";
  f << "score " << g_cheat_score << "\n";
  f << "keyboard " << (g_kb_player2 ? "p2" : "p1") << "\n";
  f << "textmod " << (g_textmod.empty() ? std::string("none") : g_textmod) << "\n";
  f << "texpack " << (g_texpack.empty() ? std::string("none") : g_texpack) << "\n";
  f << "showfps " << (g_show_fps ? "on" : "off") << "\n";
}

// True while the menu is shown as the launcher, before the game starts.
std::atomic<bool> g_launcher_mode{false};

// Set for the new process when PLAY restarts the program to apply settings: it skips the launcher.
// The restarted process inherits the environment on Windows and Linux.
constexpr const char* kSkipLauncherEnv = "TWNEO_SKIP_LAUNCHER";
void SetSkipLauncherOnce() {
#if defined(_WIN32)
  _putenv_s(kSkipLauncherEnv, "1");
#else
  setenv(kSkipLauncherEnv, "1", 1);
#endif
}

}  // namespace
// Japanese and French text of the menu, by its English text (twneo_menu_lang.cpp).
const char* TranslateMenuText(const char* en, int lang);
namespace {

struct Txt {
  const char* en;
  const char* pt;
  const char* get() const {
    if (g_lang == 1) return pt;
    if (g_lang >= 2) return TranslateMenuText(en, g_lang);
    return en;
  }
};

// The registry saves resolved absolute paths (app.root, title.game_root). In the portable
// game folder those would break when the folder is moved, so keep them relative.
void KeepPortable(const std::filesystem::path& cfg) {
  std::error_code ec;
  const bool portable = std::filesystem::is_directory("game", ec);
  std::ifstream in(cfg);
  if (!in) return;
  std::string out, line;
  while (std::getline(in, line)) {
    const auto first = line.find_first_not_of(" \t");
    const std::string t = first == std::string::npos ? std::string() : line.substr(first);
    if (t.rfind("root =", 0) == 0 || t.rfind("root=", 0) == 0) continue;
    if (portable && (t.rfind("game_root", 0) == 0)) line = "game_root = 'game'";
    out += line + "\n";
  }
  in.close();
  std::ofstream(cfg, std::ios::trunc) << out;
}

std::string GetText(const char* name) {
  auto s = REX_SETTINGS().Find(name);
  return s ? (*s)->GetText() : std::string();
}

bool SetText(const char* name, const std::string& value) {
  return static_cast<bool>(REX_SETTINGS().SetText(name, value));
}

struct Choice {
  Txt label;
  // Setting name/value pairs applied together. Up to two.
  const char* name1;
  const char* value1;
  const char* name2;
  const char* value2;
  const char* textmod = nullptr;  // translation mod folder chosen with this choice
};

struct Option {
  Txt title;
  Txt help;
  bool needs_restart;
  std::vector<Choice> choices;
  bool cheat = false;  // shown on the Cheats page
};

// Translation mods: folders in game\mods with a mod.ini ("name=..." and "language=<XLanguage>").
struct TextMod { std::string folder, name, language; };

// Texture packs: the other folders in game\\mods (no "language=" in a mod.ini).
std::vector<std::string>& TexturePacks() {
  static std::vector<std::string> packs = [] {
    std::vector<std::string> out;
    auto root_s = REX_SETTINGS().Find("title.game_root");
    const std::filesystem::path root = std::filesystem::path(root_s ? (*root_s)->GetText() : "game") / "mods";
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(root, ec)) {
      if (!e.is_directory(ec)) continue;
      std::ifstream ini(e.path() / "mod.ini");
      std::string line;
      bool language = false;
      while (std::getline(ini, line)) language |= line.rfind("language=", 0) == 0;
      if (!language) out.push_back(e.path().filename().string());
    }
    std::sort(out.begin(), out.end());
    return out;
  }();
  return packs;
}

std::vector<Choice> TexturePackChoices() {
  std::vector<Choice> c = {{{"Off", "Desligadas"}, nullptr, "texpack", nullptr, nullptr, ""}};
  for (const std::string& p : TexturePacks()) c.push_back({{p.c_str(), p.c_str()}, nullptr, "texpack", nullptr, nullptr, p.c_str()});
  return c;
}
std::vector<TextMod>& TextMods() {
  static std::vector<TextMod> mods = [] {
    std::vector<TextMod> out;
    auto root_s = REX_SETTINGS().Find("title.game_root");
    const std::filesystem::path root = std::filesystem::path(root_s ? (*root_s)->GetText() : "game") / "mods";
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(root, ec)) {
      std::ifstream ini(e.path() / "mod.ini");
      if (!ini) continue;
      TextMod m{e.path().filename().string(), e.path().filename().string(), "1"};
      std::string line;
      while (std::getline(ini, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind("name=", 0) == 0) m.name = line.substr(5);
        if (line.rfind("language=", 0) == 0) m.language = line.substr(9);
      }
      out.push_back(m);
    }
    std::sort(out.begin(), out.end(), [](const TextMod& a, const TextMod& b) { return a.folder < b.folder; });
    return out;
  }();
  return mods;
}

std::vector<Choice> LanguageChoices() {
  std::vector<Choice> c = {{{"English", "Inglês"}, "kernel.user_language", "1", nullptr, nullptr},
                           {{"Japanese", "Japonês"}, "kernel.user_language", "2", nullptr, nullptr},
                           {{"French", "Francês"}, "kernel.user_language", "4", nullptr, nullptr}};
  for (const TextMod& m : TextMods()) {
    c.push_back({{m.name.c_str(), m.name.c_str()}, "kernel.user_language", m.language.c_str(), nullptr, nullptr,
                 m.folder.c_str()});
  }
  return c;
}

std::vector<Option> BuildOptions() {
  return {
      {{"Language", "Idioma"},
       {"Language of this menu.", "Idioma deste menu."},
       false,
       {{{"English", "English"}, nullptr, "lang", nullptr, nullptr},
        {{"Português (Brasil)", "Português (Brasil)"}, nullptr, "lang", nullptr, nullptr},
        {{"日本語", "日本語"}, nullptr, "lang", nullptr, nullptr},
        {{"Français", "Français"}, nullptr, "lang", nullptr, nullptr}}},
      {{"Show this menu at startup", "Mostrar este menu ao iniciar"},
       {"Opens this menu before the game starts. In the game, F1 or L3 + R3 always opens it.",
        "Abre este menu antes de o jogo começar. Dentro do jogo, F1 ou L3 + R3 sempre abre."},
       false,
       {{{"Yes", "Sim"}, nullptr, "launcher", nullptr, nullptr},
        {{"No", "Não"}, nullptr, "launcher", nullptr, nullptr}}},
      {{"Skip logos", "Pular logotipos"},
       {"Skips the logos at startup: the game opens on the \"PRESS START\" screen.",
        "Pula os logotipos ao iniciar: o jogo abre na tela \"PRESS START\"."},
       false,
       {{{"Yes", "Sim"}, nullptr, "skipintro", nullptr, nullptr},
        {{"No", "Não"}, nullptr, "skipintro", nullptr, nullptr}}},
      {{"Unlock everything", "Desbloquear tudo"},
       {"Opens the two secret witches and the secret difficulty in both modes, without playing for "
        "them. Your save is not changed: Off locks them again.",
        "Libera as duas bruxas secretas e a dificuldade secreta nos dois modos, sem precisar "
        "conquistar. Seu save não é alterado: Desligado bloqueia de novo."},
       false,
       {{{"Off", "Desligado"}, nullptr, "unlockall", nullptr, nullptr},
        {{"On", "Ligado"}, nullptr, "unlockall", nullptr, nullptr}}},
      {{"Cheat: invincible", "Trapaça: invencível"},
       {"Your witch takes no damage. Uses the game's own developer switch.",
        "Sua bruxa não leva dano. Usa a chave de desenvolvedor do próprio jogo."},
       false,
       {{{"Off", "Desligado"}, nullptr, "invincible", nullptr, nullptr},
        {{"On", "Ligado"}, nullptr, "invincible", nullptr, nullptr}}},
      {{"Cheat: infinite lives", "Trapaça: vidas infinitas"},
       {"A heart you lose comes right back, so the game never ends.",
        "O coração perdido volta na hora, então o jogo nunca acaba."},
       false,
       {{{"Off", "Desligado"}, nullptr, "infinitelives", nullptr, nullptr},
        {{"On", "Ligado"}, nullptr, "infinitelives", nullptr, nullptr}}},
      {{"Cheat: money", "Trapaça: dinheiro"},
       {"Multiplies the gold you pick up, or keeps it always full (999999).",
        "Multiplica o ouro que você pega, ou deixa sempre cheio (999999)."},
       false,
       {{{"Off", "Desligado"}, nullptr, "money", nullptr, nullptr},
        {{"x2", "x2"}, nullptr, "money", nullptr, nullptr},
        {{"x5", "x5"}, nullptr, "money", nullptr, nullptr},
        {{"x10", "x10"}, nullptr, "money", nullptr, nullptr},
        {{"Infinite", "Infinito"}, nullptr, "money", nullptr, nullptr}}},
      {{"Cheat: score", "Trapaça: pontos"},
       {"Multiplies the points you earn.",
        "Multiplica os pontos que você ganha."},
       false,
       {{{"Off", "Desligado"}, nullptr, "score", nullptr, nullptr},
        {{"x2", "x2"}, nullptr, "score", nullptr, nullptr},
        {{"x5", "x5"}, nullptr, "score", nullptr, nullptr},
        {{"x10", "x10"}, nullptr, "score", nullptr, nullptr}}},
      {{"Game language", "Idioma do jogo"},
       {"Language of the game's text and story. Translation mods installed in game\\mods also show up here.",
        "Idioma dos textos e da história do jogo. Traduções instaladas em game\\mods também aparecem aqui."},
       true,
       LanguageChoices()},
      {{"Keyboard plays as", "Teclado joga como"},
       {"For local co-op: Player 1 uses the first controller; Player 2 uses the second controller or, "
        "if set here, the keyboard. With Player 1, keyboard and first controller both control Player 1.",
        "Para o co-op local: o Jogador 1 usa o primeiro controle; o Jogador 2 usa o segundo controle ou, "
        "se escolhido aqui, o teclado. Em Jogador 1, teclado e primeiro controle controlam o Jogador 1."},
       false,
       {{{"Player 1", "Jogador 1"}, nullptr, "kbplayer", nullptr, nullptr},
        {{"Player 2", "Jogador 2"}, nullptr, "kbplayer", nullptr, nullptr}}},
      {{"HD textures", "Texturas HD"},
       {"Texture pack from game\\mods (for example upscaled textures); it may crash the game. Off shows the original textures. The HD pack is a separate download: github.com/Danidark12/TroubleWitchesNeoRecomp/releases",
        "Pacote de texturas da pasta game\\mods (por exemplo, texturas aumentadas); pode travar o jogo. Desligadas mostra as originais. O pacote HD é baixado à parte: github.com/Danidark12/TroubleWitchesNeoRecomp/releases"},
       true,
       TexturePackChoices()},
      {{"Internal resolution", "Resolução interna"},
       {"Renders the game at a higher resolution, then fits it to your screen. On a 1080p screen, "
        "2x looks sharper than native 1080p. 3x is for 4K screens and strong GPUs.",
        "Desenha o jogo em resolução maior e ajusta a sua tela. Numa tela 1080p, o 2x fica mais "
        "nítido que 1080p puro. 3x é para telas 4K e placas fortes."},
       true,
       {{{"720p  (1x, original)", "720p  (1x, original)"}, "gpu.resolution_scale_x", "1", "gpu.resolution_scale_y", "1"},
        {{"1440p / 2K  (2x)", "1440p / 2K  (2x)"}, "gpu.resolution_scale_x", "2", "gpu.resolution_scale_y", "2"},
        {{"2160p / 4K  (3x)", "2160p / 4K  (3x)"}, "gpu.resolution_scale_x", "3", "gpu.resolution_scale_y", "3"}}},
      {{"Anti-aliasing", "Suavização de bordas"},
       {"Smooths jagged edges (FXAA). For the smoothest image, also raise the internal resolution: "
        "2x or 3x is supersampling, the strongest anti-aliasing.",
        "Remove o serrilhado das bordas (FXAA). Para a imagem mais lisa, aumente também a resolução interna: "
        "2x ou 3x é supersampling, a suavização mais forte."},
       true,
       {{{"Off", "Desligada"}, "gpu.xenos.swap_post_effect", "none", nullptr, nullptr},
        {{"FXAA", "FXAA"}, "gpu.xenos.swap_post_effect", "fxaa", nullptr, nullptr},
        {{"FXAA (strong)", "FXAA forte"}, "gpu.xenos.swap_post_effect", "fxaa_extreme", nullptr, nullptr}}},
      {{"Texture filtering", "Filtro de texturas"},
       {"Makes textures sharper at oblique angles (anisotropic filtering).",
        "Deixa as texturas mais nitidas quando vistas de lado (filtro anisotropico)."},
       false,
       {{{"Game default", "Original do jogo"}, "gpu.anisotropic_override", "-1", nullptr, nullptr},
        {{"Off", "Desligado"}, "gpu.anisotropic_override", "0", nullptr, nullptr},
        {{"2x", "2x"}, "gpu.anisotropic_override", "2", nullptr, nullptr},
        {{"4x", "4x"}, "gpu.anisotropic_override", "3", nullptr, nullptr},
        {{"8x", "8x"}, "gpu.anisotropic_override", "4", nullptr, nullptr},
        {{"16x", "16x"}, "gpu.anisotropic_override", "5", nullptr, nullptr}}},
      {{"Low-latency mode", "Modo de baixo atraso"},
       {"Turns V-Sync off so controls respond faster; the game still runs at 60 FPS. Slight screen tearing may appear.",
        "Desliga o V-Sync para os comandos responderem mais rápido; o jogo continua a 60 quadros. Pode aparecer um leve rasgo na imagem."},
       false,
       {{{"Off (V-Sync)", "Desligado (V-Sync)"}, "gpu.vsync", "true", "gpu.frame_limit", "0"},
        {{"On", "Ligado"}, "gpu.vsync", "false", "gpu.frame_limit", "60"}}},
      {{"Show FPS", "Mostrar FPS"},
       {"Shows in a corner how many frames per second the game draws. At its normal speed it is 60.",
        "Mostra num canto quantos quadros por segundo o jogo desenha. Na velocidade normal são 60."},
       false,
       {{{"Off", "Desligado"}, nullptr, "showfps", nullptr, nullptr},
        {{"On", "Ligado"}, nullptr, "showfps", nullptr, nullptr}}},
      {{"Fullscreen", "Tela cheia"},
       {"Play in fullscreen or in a window.", "Jogar em tela cheia ou em janela."},
       false,
       {{{"On", "Ligada"}, "ui.fullscreen", "true", nullptr, nullptr},
        {{"Off (windowed)", "Desligada (janela)"}, "ui.fullscreen", "false", nullptr, nullptr}}},
  };
}

// Finds the choice that matches the current settings, or 0.
int CurrentChoice(const Option& o) {
  if (!o.choices.empty() && o.choices[0].name1 == nullptr) {  // menu preference
    if (std::strcmp(o.choices[0].value1, "lang") == 0) return g_lang;
    if (std::strcmp(o.choices[0].value1, "skipintro") == 0) return g_skip_intro ? 0 : 1;
    if (std::strcmp(o.choices[0].value1, "unlockall") == 0) return g_cheat_unlock ? 1 : 0;
    if (std::strcmp(o.choices[0].value1, "invincible") == 0) return g_cheat_invincible ? 1 : 0;
    if (std::strcmp(o.choices[0].value1, "infinitelives") == 0) return g_cheat_lives ? 1 : 0;
    if (std::strcmp(o.choices[0].value1, "money") == 0) return g_cheat_money;
    if (std::strcmp(o.choices[0].value1, "score") == 0) return g_cheat_score;
    if (std::strcmp(o.choices[0].value1, "kbplayer") == 0) return g_kb_player2 ? 1 : 0;
    if (std::strcmp(o.choices[0].value1, "showfps") == 0) return g_show_fps ? 1 : 0;
    if (std::strcmp(o.choices[0].value1, "texpack") == 0) {
      for (size_t i = 1; i < o.choices.size(); ++i)
        if (g_texpack == o.choices[i].textmod) return int(i);
      return 0;
    }
    return g_launcher_at_start ? 0 : 1;
  }
  for (size_t i = 0; i < o.choices.size(); ++i) {
    const Choice& c = o.choices[i];
    if (std::strcmp(c.name1, "kernel.user_language") == 0 &&
        (c.textmod ? g_textmod != c.textmod : !g_textmod.empty()))
      continue;
    if (GetText(c.name1) != c.value1) continue;
    if (c.name2 && GetText(c.name2) != c.value2) continue;
    return static_cast<int>(i);
  }
  return 0;
}

// A rounded font with accents (shipped as fonts\\menu.ttf, else the system's), and colours that
// match the game's purple and gold windows.
ImFont* MenuFont() {
  static bool tried = false;
  static ImFont* font = nullptr;
  if (tried) return font;
  tried = true;
  const char* candidates[] = {"fonts/menu.ttf", "C:\\Windows\\Fonts\\segoeui.ttf",
                              "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"};
  std::error_code ec;
  for (const char* path : candidates) {
    if (!std::filesystem::exists(path, ec)) continue;
    ImFontConfig cfg;
    cfg.OversampleH = cfg.OversampleV = 2;
    font = ImGui::GetIO().Fonts->AddFontFromFileTTF(path, 0.0f, &cfg);
    if (font) break;
  }
  return font;
}

constexpr int kStyleColors = 14;
void PushMenuStyle(float ui) {
  const ImVec4 gold(0.96f, 0.78f, 0.30f, 1.0f);
  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.10f, 0.06f, 0.20f, 0.96f));
  ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.32f, 0.12f, 0.42f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.42f, 0.16f, 0.52f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_Border, gold);
  ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(0.96f, 0.78f, 0.30f, 0.45f));
  ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.55f, 0.25f, 0.62f, 0.85f));
  ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.62f, 0.32f, 0.70f, 0.85f));
  ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0.70f, 0.40f, 0.78f, 0.95f));
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.97f, 0.95f, 1.0f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_TextDisabled, ImVec4(0.72f, 0.66f, 0.80f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.20f, 0.10f, 0.30f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.40f, 0.18f, 0.50f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.55f, 0.25f, 0.62f, 1.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.70f, 0.40f, 0.78f, 1.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 14.0f * ui);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f * ui);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22.0f * ui, 16.0f * ui));
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f * ui);
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f * ui, 6.0f * ui));
}
void PopMenuStyle() {
  ImGui::PopStyleVar(5);
  ImGui::PopStyleColor(kStyleColors);
}

// ---- FPS counter (Show FPS) ----

constexpr const char* kFpsName = "twneo_fps";

// A corner label with the game's frames per second. It takes no input and does not count as the
// menu being open.
class FpsOverlay final : public rex::ui::DialogBase {
 public:
  bool Draw(ImGuiIO& io) override {
    const float ui = io.DisplaySize.y / 720.0f;
    const int fps = TwneoGameFps();
    ImFont* font = MenuFont();
    if (font) ImGui::PushFont(font, 18.0f * ui);
    else ImGui::PushFont(nullptr, 13.0f * ui * 1.4f);
    ImGui::SetNextWindowPos(ImVec2(10.0f * ui, 8.0f * ui), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.55f);
    ImGui::Begin("###twneo_fps", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_AlwaysAutoResize);
    // Green at the game's speed, orange when it runs fast, grey when slow.
    const ImVec4 color = fps > 64 ? ImVec4(1.0f, 0.6f, 0.3f, 1.0f)
                         : fps >= 57 ? ImVec4(0.55f, 1.0f, 0.55f, 1.0f)
                                     : ImVec4(0.85f, 0.85f, 0.85f, 1.0f);
    if (fps > 0) ImGui::TextColored(color, "%d FPS%s", fps, TwneoSpeedLockActive() ? "  (60 lock)" : "");
    else ImGui::TextColored(color, "-- FPS");
    ImGui::End();
    ImGui::PopFont();
    return true;
  }
};

std::unique_ptr<rex::ui::IDialog> MakeFps(rex::ui::IUISystem&) { return std::make_unique<FpsOverlay>(); }

void ShowFps(bool on) {
  if (g_ui) {
    auto* ui = g_ui;
    ui->PostTask([ui, on] { ui->ShowOverlay(kFpsName, on); });
  }
}

class OptionsMenu final : public rex::ui::DialogBase {
 public:
  OptionsMenu() : options_(BuildOptions()) {
    for (Option& o : options_) {
      if (o.choices.empty() || o.choices[0].name1 != nullptr) continue;
      for (const char* k : {"unlockall", "invincible", "infinitelives", "money", "score"})
        if (std::strcmp(o.choices[0].value1, k) == 0) o.cheat = true;
    }
    SetPage(false);
    Reload();
  }

  void OnShow() override {
    Reload();
    SetPage(false);
    cursor_ = g_launcher_mode ? NumOptions() + 1 : 0;
    message_.clear();
    prev_buttons_ = 0xFFFF;  // ignore buttons held while opening
    prev_keys_ = 0xFFFFFFFFu;
  }

  bool Draw(ImGuiIO& io) override {
    g_last_draw_ms.store(NowMs());
    HandlePad();
    HandleKeyboard();

    const float ui = io.DisplaySize.y / 720.0f;  // 1.0 at 720p
    const float w = 940.0f * ui;
    ImFont* font = MenuFont();
    if (font) ImGui::PushFont(font, 21.0f * ui);
    else ImGui::PushFont(nullptr, 13.0f * ui * 1.6f);
    PushMenuStyle(ui);
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.94f);
    ImGui::Begin(g_launcher_mode ? "Trouble Witches Neo!###twneo_menu" : (std::string(Txt{"Options", "Opções"}.get()) + " - Trouble Witches Neo!###twneo_menu").c_str(), nullptr,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

    const int rows = NumRows();
    if (cheats_page_)
      ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "%s",
                         Txt{"Cheats", "Trapaças"}.get());
    for (int r = 0; r < NumOptions(); ++r) {
      const int i = visible_[r];
      const Option& o = options_[i];
      const bool sel = cursor_ == r;
      std::string line = std::string(o.title.get()) + (o.needs_restart && !g_launcher_mode ? " *" : "");
      ImGui::PushID(i);
      if (ImGui::Selectable(line.c_str(), sel, 0, ImVec2(w * 0.45f, 0))) {
        cursor_ = r;
        Change(r, +1);
      }
      ImGui::SameLine(w * 0.5f);
      ImGui::TextUnformatted("<");
      ImGui::SameLine();
      ImGui::TextColored(sel ? ImVec4(1.0f, 0.85f, 0.3f, 1.0f) : ImVec4(1, 1, 1, 1), "%s",
                         o.choices[selected_[i]].label.get());
      ImGui::SameLine();
      ImGui::TextUnformatted(">");
      ImGui::PopID();
    }

    {
      const int row = NumOptions();
      const Txt link = cheats_page_ ? Txt{"< Back", "< Voltar"} : Txt{"Cheats >", "Trapaças >"};
      if (ImGui::Selectable(link.get(), cursor_ == row)) {
        cursor_ = row;
        Activate(row);
      }
    }
    ImGui::Separator();
    const Txt game_actions[kActionCount] = {{"Save and close", "Salvar e fechar"},
                                            {"Save and restart the game", "Salvar e reiniciar o jogo"},
                                            {"Extract textures (for mods)", "Extrair texturas (para mods)"},
                                            {"Close", "Fechar"}};
    const Txt launcher_actions[kActionCount] = {{"PLAY", "JOGAR"},
                                                {"Exit", "Sair"},
                                                {"", ""},
                                                {"", ""}};
    const Txt* actions_t = g_launcher_mode ? launcher_actions : game_actions;
    const int action_count = cheats_page_ ? 0 : (g_launcher_mode ? 2 : kActionCount);
    for (int a = 0; a < action_count; ++a) {
      const int row = NumOptions() + 1 + a;
      if (ImGui::Selectable(actions_t[a].get(), cursor_ == row)) {
        cursor_ = row;
        Activate(row);
      }
    }

    ImGui::Separator();
    if (cursor_ < NumOptions()) {
      ImGui::TextWrapped("%s", options_[visible_[cursor_]].help.get());
    } else if (cursor_ == NumOptions() && !cheats_page_) {
      ImGui::TextWrapped("%s", Txt{"Unlock everything, invincibility, infinite lives, money and score.",
                                   "Desbloquear tudo, invencibilidade, vidas infinitas, dinheiro e pontos."}.get());
    }
    if (pending_restart_) {
      ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.4f, 1.0f),
                         "%s", Txt{"* This change takes effect after restarting the game.",
                                   "* Esta mudança só vale depois de reiniciar o jogo."}.get());
    }
    if (!message_.empty()) {
      ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.5f, 1.0f), "%s", message_.c_str());
    }
    {
      int done = 0, total = 0, failed = 0; bool running = false;
      TwneoDumpStatus(done, total, failed, running);
      if (running) {
        ImGui::TextColored(ImVec4(0.6f, 0.8f, 1.0f, 1.0f), "%s %d / %d",
                           Txt{"Extracting textures to texture_dump...", "Extraindo texturas para texture_dump..."}.get(),
                           done, total);
      } else if (total > 0) {
        ImGui::TextColored(ImVec4(0.6f, 0.8f, 1.0f, 1.0f), "%s %d (%d %s)",
                           Txt{"Textures extracted to the texture_dump folder:", "Texturas extraídas na pasta texture_dump:"}.get(),
                           done - failed, failed, Txt{"failed", "falharam"}.get());
      }
    }
    if (!g_launcher_mode && !cheats_page_ && cursor_ == NumOptions() + 1 + 2) {
      ImGui::TextWrapped("%s", Txt{"Saves every game texture as PNG (original names) to texture_dump. Upscale or edit any of them "
                                   "(Gigapixel etc.) and put the result in game\\Data with the same folder and name; PNG or "
                                   "JPG work, and names with an upscaler suffix are fine. The game converts it by itself.",
                                   "Salva todas as texturas do jogo em PNG (nomes originais) em texture_dump. Aumente ou edite "
                                   "qualquer uma (Gigapixel etc.) e coloque o resultado em game\\Data na mesma pasta e com o mesmo "
                                   "nome; PNG ou JPG servem, e nomes com sufixo do upscaler também. O jogo converte sozinho."}.get());
    }

    ImGui::Separator();
    if (ImGui::CollapsingHeader((std::string(Txt{"Keyboard keys", "Teclas do teclado"}.get()) + "###keys").c_str())) {
      ImGui::TextUnformatted(Txt{
          "Move: W A S D            Menus: Shift + arrows\n"
          "A (shoot/confirm): Space    B (back): Backspace\n"
          "X: L    Y: P    LB: 1    RB: 3    Start: Enter    Back: Tab\n"
          "Advanced key settings: F4 (ReXGlue settings)",
          "Mover: W A S D            Menus: Shift + setas\n"
          "A (atirar/confirmar): Espaço    B (voltar): Backspace\n"
          "X: L    Y: P    LB: 1    RB: 3    Start: Enter    Back: Tab\n"
          "Configuração avançada de teclas: F4 (menu do ReXGlue)"}.get());
    }
    if (g_launcher_mode) {
      ImGui::TextDisabled("%s", Txt{"Controller: D-pad changes, A selects.  Keyboard: arrows, Enter.  Mouse: click.",
                                    "Controle: direcional muda, A confirma.  Teclado: setas, Enter.  Mouse: clique."}.get());
    } else {
      ImGui::TextDisabled("%s", Txt{"Controller: D-pad changes, A selects, B closes.  Keyboard: arrows, Enter, Esc.",
                                    "Controle: direcional muda, A confirma, B fecha.  Teclado: setas, Enter, Esc."}.get());
    }
    ImGui::TextDisabled("%s", Txt{"Open/close this menu: F1 or L3 + R3", "Abrir/fechar este menu: F1 ou L3 + R3"}.get());
    ImGui::End();
    PopMenuStyle();
    ImGui::PopFont();
    (void)rows;
    return true;
  }

 private:
  static constexpr int kActionCount = 4;

  // Pages: the main options (with a "Cheats" row) or the cheats (with a "Back" row).
  void SetPage(bool cheats) {
    cheats_page_ = cheats;
    visible_.clear();
    for (int i = 0; i < static_cast<int>(options_.size()); ++i)
      if (options_[i].cheat == cheats) visible_.push_back(i);
  }
  int NumOptions() const { return static_cast<int>(visible_.size()); }
  int NumRows() const {
    return NumOptions() + 1 + (cheats_page_ ? 0 : (g_launcher_mode ? 2 : kActionCount));
  }

  void Reload() {
    selected_.assign(options_.size(), 0);
    for (size_t i = 0; i < options_.size(); ++i) {
      selected_[i] = CurrentChoice(options_[i]);
    }
    start_selected_ = selected_;
    pending_restart_ = false;
  }

  void Change(int row, int dir) {
    if (row < 0 || row >= NumOptions()) return;
    const int i = visible_[row];
    Option& o = options_[i];
    const int n = static_cast<int>(o.choices.size());
    selected_[i] = (selected_[i] + dir + n) % n;
    const Choice& c = o.choices[selected_[i]];
    if (c.name1 == nullptr) {  // menu preference
      if (std::strcmp(c.value1, "lang") == 0) g_lang = selected_[i];
      else if (std::strcmp(c.value1, "skipintro") == 0) g_skip_intro = selected_[i] == 0;
      else if (std::strcmp(c.value1, "unlockall") == 0) g_cheat_unlock = selected_[i] == 1;
      else if (std::strcmp(c.value1, "invincible") == 0) g_cheat_invincible = selected_[i] == 1;
      else if (std::strcmp(c.value1, "infinitelives") == 0) g_cheat_lives = selected_[i] == 1;
      else if (std::strcmp(c.value1, "money") == 0) g_cheat_money = selected_[i];
      else if (std::strcmp(c.value1, "score") == 0) g_cheat_score = selected_[i];
      else if (std::strcmp(c.value1, "kbplayer") == 0) g_kb_player2 = selected_[i] == 1;
      else if (std::strcmp(c.value1, "showfps") == 0) ShowFps(g_show_fps = selected_[i] == 1);
      else if (std::strcmp(c.value1, "texpack") == 0) { g_texpack = c.textmod ? c.textmod : ""; g_texpack_set = true; }
      else g_launcher_at_start = selected_[i] == 0;
      SavePrefs();
      message_.clear();
      return;
    }
    if (std::strcmp(c.name1, "kernel.user_language") == 0) {
      g_textmod = c.textmod ? c.textmod : "";
      SavePrefs();
    }
    bool ok = SetText(c.name1, c.value1);
    if (c.name2) ok = SetText(c.name2, c.value2) && ok;
    message_ = ok ? "" : Txt{"This option cannot be changed right now.", "Não foi possível mudar esta opção agora."}.get();
    pending_restart_ = false;
    for (size_t k = 0; k < options_.size(); ++k) {
      if (!g_launcher_mode && options_[k].needs_restart && selected_[k] != start_selected_[k]) pending_restart_ = true;
    }
  }

  bool Save() {
    const std::filesystem::path cfg = REX_PATHS().config_file.Get();
    auto r = REX_SETTINGS().Save(cfg);
    if (r) KeepPortable(cfg);
    message_ = r ? Txt{"Settings saved.", "Configurações salvas."}.get() : Txt{"Could not save the settings.", "Erro ao salvar as configurações."}.get();
    return static_cast<bool>(r);
  }

  void Close() {
    if (g_launcher_mode) return;
    if (g_ui) {
      auto* ui = g_ui;
      ui->PostTask([ui] { ui->ShowOverlay(kTwneoMenuName, false); });
    }
  }

  void Activate(int row) {
    if (row < NumOptions()) {
      Change(row, +1);
      return;
    }
    if (row == NumOptions()) {  // Cheats / Back
      const bool to_cheats = !cheats_page_;
      SetPage(to_cheats);
      cursor_ = to_cheats ? 0 : NumOptions();
      return;
    }
    const int a = row - NumOptions() - 1;
    if (g_launcher_mode) {
      if (a == 0) {
        Save();
        // Resolution and anti-aliasing (marked * in the game) only take effect when the program
        // starts, and the launcher runs after it has started. So when one changed, start again
        // straight into the game, which then uses them. Not possible under gamescope (Steam Deck
        // game mode), where the program cannot restart itself: there they apply next time.
        if (!REX_SETTINGS().GetRestartPending().empty() && rex::platform::CanRelaunch()) {
          SetSkipLauncherOnce();
          message_ = Txt{"Applying the settings...", "Aplicando as configurações..."}.get();
          rex::app::RequestRestart();
          return;
        }
        g_launcher_mode = false;
        Close();
      } else if (a == 1) {
        rex::app::RequestShutdown(0);
      }
      return;
    }
    if (a == 0) {
      if (Save()) Close();
    } else if (a == 1) {
      if (Save()) rex::app::RequestRestart();
    } else if (a == 2) {
      TwneoDumpStart();
    } else {
      Close();
    }
  }

  void Move(int dir) {
    const int rows = NumRows();
    cursor_ = (cursor_ + dir + rows) % rows;
  }
  // B / Esc: back from the cheats page, otherwise close.
  void Back() {
    if (cheats_page_) {
      SetPage(false);
      cursor_ = NumOptions();
      return;
    }
    Close();
  }

  void HandlePad() {
    u64 raw = g_pad_raw.load();
    if (g_launcher_mode && g_input) {
      auto r = g_input->GetState(0);
      raw = r ? PackPad(r->state) : 0;
    }
    u16 b = u16(raw);
    const i16 lx = i16(u16(raw >> 16));
    const i16 ly = i16(u16(raw >> 32));
    // Treat the left stick as a D-pad.
    if (ly > 16000) b |= rex::hid::kPadDPadUp;
    if (ly < -16000) b |= rex::hid::kPadDPadDown;
    if (lx < -16000) b |= rex::hid::kPadDPadLeft;
    if (lx > 16000) b |= rex::hid::kPadDPadRight;
    if (prev_buttons_ == 0xFFFF) {  // first frame after opening
      prev_buttons_ = b;
      return;
    }
    const u16 down = static_cast<u16>(b & ~prev_buttons_);
    prev_buttons_ = b;
    if (down & rex::hid::kPadDPadUp) Move(-1);
    if (down & rex::hid::kPadDPadDown) Move(+1);
    if (down & rex::hid::kPadDPadLeft) Change(cursor_, -1);
    if (down & rex::hid::kPadDPadRight) Change(cursor_, +1);
    if (down & rex::hid::kPadA) Activate(cursor_);
    if (down & rex::hid::kPadB) Back();
  }

  void HandleKeyboard() {
    const ImGuiKey ikeys[] = {ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow,
                              ImGuiKey_RightArrow, ImGuiKey_Enter, ImGuiKey_Escape};
    u32 now = 0;
    for (int i = 0; i < 6; ++i) {
      if (ImGui::IsKeyDown(ikeys[i])) now |= 1u << i;
    }
    if (ImGui::IsKeyDown(ImGuiKey_KeypadEnter)) now |= 16;
    if (prev_keys_ == 0xFFFFFFFFu) {  // first frame after opening
      prev_keys_ = now;
      return;
    }
    const u32 down = now & ~prev_keys_;
    prev_keys_ = now;
    if (down & 1) Move(-1);
    if (down & 2) Move(+1);
    if (down & 4) Change(cursor_, -1);
    if (down & 8) Change(cursor_, +1);
    if (down & 16) Activate(cursor_);
    if (down & 32) Back();
  }

  std::vector<Option> options_;
  std::vector<int> visible_;  // the options on this page (indexes into options_)
  bool cheats_page_ = false;
  std::vector<int> selected_;
  std::vector<int> start_selected_;
  int cursor_ = 0;
  u16 prev_buttons_ = 0xFFFF;
  u32 prev_keys_ = 0xFFFFFFFFu;
  bool pending_restart_ = false;
  std::string message_;
};

std::unique_ptr<rex::ui::IDialog> MakeMenu(rex::ui::IUISystem&) {
  return std::make_unique<OptionsMenu>();
}

// ---- Achievements window (the game's ACHIEVEMENTS menu, and "Achievements" in this menu) ----

struct AchText { u32 id; Txt label; Txt desc; };
const AchText kAchTexts[] = {
    {2, {"Cleared all characters!", "Zerou com todas!"},
     {"Clear the game with every character in ARRANGE 360 MODE single play or story mode. Continues allowed.",
      "Zere o jogo com todas as personagens no ARRANGE 360 MODE (um jogador ou modo história). Pode usar continue."}},
    {3, {"Cleared no continues!", "Zerou sem continue!"},
     {"Clear ARRANGE 360 MODE single play or story mode without continues, with any character.",
      "Zere o ARRANGE 360 MODE (um jogador ou modo história) sem usar continue, com qualquer personagem."}},
    {4, {"It's so mind blowing!", "De explodir a cabeça!"},
     {"Clear MIND BLOWING difficulty in ARRANGE 360 MODE single play or story mode. Continues allowed.",
      "Zere a dificuldade MIND BLOWING no ARRANGE 360 MODE (um jogador ou modo história). Pode usar continue."}},
    {5, {"Oh, cherry blossoms!", "Ah, flores de cerejeira!"},
     {"Clear the game with Sakurako in ARRANGE 360 MODE single play or story mode. Continues allowed.",
      "Zere o jogo com a Sakurako no ARRANGE 360 MODE (um jogador ou modo história). Pode usar continue."}},
    {7, {"You're really into it, eh?", "Está viciada, hein?"},
     {"Clear NO PROBLEM, HEART POUNDING and HIGH ANXIETY in ARRANGE 360 MODE single play. Continues allowed.",
      "Zere NO PROBLEM, HEART POUNDING e HIGH ANXIETY no ARRANGE 360 MODE um jogador. Pode usar continue."}},
    {8, {"Star Coins MAX to the MAX power!", "Moedas Estrela no MÁXIMO!"},
     {"Max out the Star Coins in ARRANGE 360 MODE single play, and in Score attack and Boss attack of CHALLENGE MODE.",
      "Chegue ao máximo de Moedas Estrela no ARRANGE 360 MODE um jogador e no Score attack e Boss attack do CHALLENGE MODE."}},
    {9, {"You're a card master, too!", "Mestre das cartas!"},
     {"Use every kind of magic card (ARRANGE 360 MODE single play and story mode add up).",
      "Use todos os tipos de carta mágica (ARRANGE 360 MODE um jogador e modo história somam)."}},
    {10, {"Hearts are a good thing!", "Coração nunca é demais!"},
     {"Buy ten 1UP hearts (ARRANGE 360 MODE single play and story mode add up).",
      "Compre dez corações 1UP (ARRANGE 360 MODE um jogador e modo história somam)."}},
    {11, {"Don't go touch crazy!", "Sem passar a mão!"},
     {"Get kicked out of the shop 13 times (ARRANGE 360 MODE single play and story mode add up).",
      "Seja expulsa da loja 13 vezes (ARRANGE 360 MODE um jogador e modo história somam)."}},
    {12, {"A challenger!", "Um desafiante!"},
     {"Play Score attack and Boss attack in CHALLENGE MODE.",
      "Jogue o Score attack e o Boss attack do CHALLENGE MODE."}},
    {13, {"Master alchemist!", "Mestre alquimista!"},
     {"Turn enemy bullets into a total of 1,000,000 G (ARRANGE MODE single play and story mode add up).",
      "Transforme tiros inimigos em 1.000.000 G no total (ARRANGE MODE um jogador e modo história somam)."}},
    {15, {"How far will you make it?!", "Até onde você vai?!"},
     {"Beat the 20th round's Draupnir in Boss attack of CHALLENGE MODE.",
      "Derrote o Draupnir da 20ª rodada no Boss attack do CHALLENGE MODE."}},
};

constexpr const char* kAchName = "conquistas";
std::atomic<rex::kernel::INotificationBroadcaster*> g_ach_notify{nullptr};  // set while the game waits
std::atomic<int64_t> g_ach_last_draw_ms{0};  // last frame the achievements window drew

// Tells the game the achievements screen (a "system UI" for the game) is closed. The SDK calls
// OnClose only when Draw returns false, not when the overlay is hidden (B / Esc, F6), so this also
// runs from the controller poll once the window has stopped drawing. Without it the game keeps
// waiting for the system UI to close: its menus stop answering and "quit to title" does nothing.
void EndAchievementsUI() {
  if (auto* n = g_ach_notify.exchange(nullptr)) n->BroadcastNotification(0x9, 0);  // XN_SYS_UI closed
}

class AchievementsWindow final : public rex::ui::DialogBase {
 public:
  void OnShow() override { prev_ = 0xFFFF; prev_keys_ = 0xFF; confirm_reset_ = false; }
  bool Draw(ImGuiIO& io) override {
    g_last_draw_ms.store(NowMs());
    g_ach_last_draw_ms.store(NowMs());
    const float ui = io.DisplaySize.y / 720.0f;
    ImFont* font = MenuFont();
    if (font) ImGui::PushFont(font, 19.0f * ui); else ImGui::PushFont(nullptr, 13.0f * ui * 1.5f);
    PushMenuStyle(ui);
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(900.0f * ui, 600.0f * ui), ImGuiCond_Always);
    ImGui::Begin((std::string(Txt{"Achievements", "Conquistas"}.get()) + "###twneo_ach").c_str(), nullptr,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings);
    std::vector<rex::Achievement> list;
    if (auto* rt = REX_RUNTIME()) {
      auto& manager = rt->GetAchievementManager();
      list = manager.ListAchievements();
      for (auto& a : list) a.unlocked = manager.IsUnlocked(a.id);
    }
    int got = 0, gs = 0, gs_total = 0;
    for (const auto& a : list) { gs_total += int(a.gamerscore); if (a.unlocked) { ++got; gs += int(a.gamerscore); } }
    ImGui::TextColored(ImVec4(0.96f, 0.78f, 0.30f, 1.0f), "%s %d / %d    %dG / %dG", Txt{"Unlocked:", "Desbloqueadas:"}.get(),
                       got, int(list.size()), gs, gs_total);
    ImGui::Separator();
    ImGui::BeginChild("list", ImVec2(0, -ImGui::GetTextLineHeightWithSpacing() * 1.6f));
    HandleScroll();
    for (const auto& a : list) {
      const AchText* t = nullptr;
      for (const auto& e : kAchTexts) if (e.id == a.id) t = &e;
      const std::string label = t ? t->label.get() : a.label;
      const std::string desc = t ? t->desc.get() : a.GetDescription();
      ImGui::PushStyleColor(ImGuiCol_Text, a.unlocked ? ImVec4(0.96f, 0.78f, 0.30f, 1.0f) : ImVec4(0.75f, 0.70f, 0.82f, 1.0f));
      ImGui::Text("%s  %s   (%uG)", a.unlocked ? "\xE2\x98\x85" : "\xE2\x98\x86", label.c_str(), a.gamerscore);
      ImGui::PopStyleColor();
      ImGui::Indent(28.0f * ui);
      ImGui::TextWrapped("%s", desc.c_str());
      ImGui::Unindent(28.0f * ui);
      ImGui::Spacing();
    }
    ImGui::EndChild();
    ImGui::Separator();
    if (confirm_reset_)
      ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.40f, 1.0f), "%s",
                         Txt{"Press Y / R again to reset all achievements. B / Esc: cancel",
                             "Aperte Y / R de novo para zerar todas as conquistas. B / Esc: cancelar"}.get());
    else
      ImGui::TextDisabled("%s", Txt{"B / Esc: close    Y / R: reset achievements",
                                    "B / Esc: fechar    Y / R: zerar conquistas"}.get());
    ImGui::End();
    PopMenuStyle();
    ImGui::PopFont();
    return true;
  }
  void OnClose() override { EndAchievementsUI(); }

 private:
  void HandleScroll() {
    u16 b = u16(g_pad_raw.load());
    const i16 ly = i16(u16(g_pad_raw.load() >> 32));
    if (ly > 16000) b |= rex::hid::kPadDPadUp;
    if (ly < -16000) b |= rex::hid::kPadDPadDown;
    if (prev_ == 0xFFFF) { prev_ = b; }
    const u16 down = u16(b & ~prev_);
    prev_ = b;
    const float step = ImGui::GetTextLineHeightWithSpacing() * 3.0f;
    if (b & rex::hid::kPadDPadUp) ImGui::SetScrollY(ImGui::GetScrollY() - step * 0.25f);
    if (b & rex::hid::kPadDPadDown) ImGui::SetScrollY(ImGui::GetScrollY() + step * 0.25f);
    u8 keys = (ImGui::IsKeyDown(ImGuiKey_Escape) ? 1 : 0) | (ImGui::IsKeyDown(ImGuiKey_R) ? 2 : 0);
    const u8 kdown = u8(keys & ~prev_keys_);
    prev_keys_ = keys;
    if ((down & rex::hid::kPadY) || (kdown & 2)) {
      if (confirm_reset_) {
        ResetAchievements();
        confirm_reset_ = false;
      } else {
        confirm_reset_ = true;
      }
      return;
    }
    if (confirm_reset_ && ((down & rex::hid::kPadB) || (kdown & 1))) {
      confirm_reset_ = false;
      return;
    }
    if ((down & rex::hid::kPadB) || (kdown & 1)) {
      if (g_ui) { auto* ui = g_ui; ui->PostTask([ui] { ui->ShowOverlay(kAchName, false); }); }
    }
  }
  // Locks every achievement again: the runtime's list of unlocks, and the game's own record of
  // what it has awarded (in its save), so playing can award them again.
  static void ResetAchievements() {
    TwneoClearGameAchievements();
    auto* rt = REX_RUNTIME();
    if (!rt) return;
    const std::filesystem::path root = REX_PATHS().user_root.Get();
    if (root.empty()) return;
    std::error_code ec;
    const std::filesystem::path dir = root / "achievements";
    for (auto it = std::filesystem::directory_iterator(dir, ec); !ec && it != std::filesystem::directory_iterator();
         it.increment(ec)) {
      std::string name = it->path().filename().string();
      for (char& c : name) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
      if (name == "584109B8.TOML") std::filesystem::remove(it->path(), ec);
    }
    rt->GetAchievementManager().LoadUnlockStateFrom(root, 0x584109B8);
  }
  bool confirm_reset_ = false;
  u16 prev_ = 0xFFFF;
  u8 prev_keys_ = 0xFF;
};

std::unique_ptr<rex::ui::IDialog> MakeAchievements(rex::ui::IUISystem&) {
  return std::make_unique<AchievementsWindow>();
}

void ShowAchievementsWindow() {
  if (g_ui) { auto* ui = g_ui; ui->PostTask([ui] { ui->ShowOverlay(kAchName, true); }); }
}

constexpr rex::ui::OverlayConfig kOverlays[] = {
    {kTwneoMenuName, {rex::VirtualKey::kF1}, MakeMenu},
    {kAchName, {rex::VirtualKey::kF6}, MakeAchievements},
    {kFpsName, {}, MakeFps},
};

// ---- Controller pass-through with menu shortcut and input blocking ----

constexpr u32 kErrorSuccess = 0;
constexpr u32 kErrorDeviceNotConnected = 1167;
constexpr u16 kComboMask = rex::hid::kPadLeftThumb | rex::hid::kPadRightThumb;
std::atomic<bool> g_combo_held{false};

void WriteBE16(u8* p, u16 v) { p[0] = u8(v >> 8); p[1] = u8(v); }
void WriteBE32(u8* p, u32 v) { p[0] = u8(v >> 24); p[1] = u8(v >> 16); p[2] = u8(v >> 8); p[3] = u8(v); }

// The controller port the keyboard plays on: 0 (Player 1) or 1 (Player 2).
u32 KeyboardUser() { return g_kb_player2 ? 1 : 0; }

// The keyboard as a pad (same keys as the built-in keyboard mapping), merged into a port below.
rex::hid::PadState KeyboardPad() {
  using rex::VirtualKey;
  rex::hid::PadState s{};
  auto k = [](VirtualKey v) { return g_input->IsKeyDown(v); };
  const bool shift = k(VirtualKey::kShift) || k(VirtualKey::kLShift) || k(VirtualKey::kRShift);
  u16 b = 0;
  if (k(VirtualKey::kOem1) || k(VirtualKey::kSpace)) b |= rex::hid::kPadA;
  if (k(VirtualKey::kOem7) || k(VirtualKey::kBack)) b |= rex::hid::kPadB;
  if (k(VirtualKey::kL)) b |= rex::hid::kPadX;
  if (k(VirtualKey::kP)) b |= rex::hid::kPadY;
  if (k(VirtualKey::k1)) b |= rex::hid::kPadLeftShoulder;
  if (k(VirtualKey::k3)) b |= rex::hid::kPadRightShoulder;
  if (k(VirtualKey::kF)) b |= rex::hid::kPadLeftThumb;
  if (k(VirtualKey::kK)) b |= rex::hid::kPadRightThumb;
  if (k(VirtualKey::kZ) || k(VirtualKey::kTab)) b |= rex::hid::kPadBack;
  if (k(VirtualKey::kX) || k(VirtualKey::kReturn)) b |= rex::hid::kPadStart;
  if (shift) {
    if (k(VirtualKey::kUp)) b |= rex::hid::kPadDPadUp;
    if (k(VirtualKey::kDown)) b |= rex::hid::kPadDPadDown;
    if (k(VirtualKey::kLeft)) b |= rex::hid::kPadDPadLeft;
    if (k(VirtualKey::kRight)) b |= rex::hid::kPadDPadRight;
  } else {
    if (k(VirtualKey::kUp)) s.thumb_ry = INT16_MAX;
    if (k(VirtualKey::kDown)) s.thumb_ry = -INT16_MAX;
    if (k(VirtualKey::kLeft)) s.thumb_rx = -INT16_MAX;
    if (k(VirtualKey::kRight)) s.thumb_rx = INT16_MAX;
  }
  if (k(VirtualKey::kW)) s.thumb_ly = INT16_MAX;
  if (k(VirtualKey::kS)) s.thumb_ly = -INT16_MAX;
  if (k(VirtualKey::kA)) s.thumb_lx = -INT16_MAX;
  if (k(VirtualKey::kD)) s.thumb_lx = INT16_MAX;
  if (k(VirtualKey::kQ) || k(VirtualKey::kI)) s.left_trigger = 255;
  if (k(VirtualKey::kE) || k(VirtualKey::kO)) s.right_trigger = 255;
  s.buttons = b;
  return s;
}

std::atomic<u32> g_kb_packet{1};
rex::hid::PadState g_kb_last{};

u32 TwneoInputGetCaps(u32 user_index, u32 flags, u8* caps) {
  if ((flags & 0xFF) && (flags & 1) == 0) return kErrorDeviceNotConnected;
  u32 user = user_index;
  if ((user & 0xFF) == 0xFF) user = 0;
  if (!g_input || user >= 4 || !caps) return kErrorDeviceNotConnected;
  const bool kb = g_input && user == KeyboardUser();
  if (!kb && !g_input->GetCapabilities(user)) return kErrorDeviceNotConnected;
  // A standard gamepad with every control and both motors.
  std::memset(caps, 0, 20);
  caps[0] = 1;  // XINPUT_DEVTYPE_GAMEPAD
  caps[1] = 1;  // XINPUT_DEVSUBTYPE_GAMEPAD
  WriteBE16(caps + 4, 0xF3FF);
  caps[6] = 0xFF;
  caps[7] = 0xFF;
  for (int i = 8; i < 16; i += 2) WriteBE16(caps + i, 0xFFC0);
  WriteBE16(caps + 16, 0xFFFF);
  WriteBE16(caps + 18, 0xFFFF);
  return kErrorSuccess;
}

u32 TwneoInputGetCapsEx(u32, u32 user_index, u32 flags, u8* caps) {
  return TwneoInputGetCaps(user_index, flags, caps);
}

u32 TwneoInputGetState(u32 user_index, u32 flags, u8* state) {
  // Flags that ask for a device other than a gamepad.
  if ((flags & 0xFF) && (flags & 1) == 0) return kErrorDeviceNotConnected;
  u32 user = user_index;
  if ((user & 0xFF) == 0xFF) user = 0;
  if (!g_input || user >= 4) return kErrorDeviceNotConnected;
  auto r = g_input->GetState(user);
  u32 packet = r ? r->packet : 0;
  rex::hid::PadState s = r ? r->state : rex::hid::PadState{};
  // Presses the port makes itself: A on the storage questions (any port, the one that pressed
  // START answers them), START through the intro (player 1).
  // The achievements window was closed (it stopped drawing): tell the game, see EndAchievementsUI.
  if (g_ach_notify.load() && NowMs() - g_ach_last_draw_ms.load() > 500) EndAchievementsUI();
  if (s.buttons & rex::hid::kPadStart) TwneoNoteStartPress();
  u16 autob = TwneoAutoButtons(g_skip_intro && !g_launcher_mode);
  if (user == 0) TwneoApplyCheats(g_cheat_unlock, g_cheat_invincible, g_cheat_lives, g_cheat_money, g_cheat_score);
  if (user != 0) autob &= static_cast<u16>(~rex::hid::kPadStart);
  if (autob && !MenuOpen()) {
    s.buttons |= autob;
    static std::atomic<u32> auto_packet{0x40000000};
    packet = auto_packet.fetch_add(1);
  }
  if (user == KeyboardUser()) {
    // The keyboard, merged with the controller on the same port if there is one: a controller
    // plugged in later works right away, on the same player.
    const rex::hid::PadState kb = KeyboardPad();
    if (kb.buttons & rex::hid::kPadStart) TwneoNoteStartPress();
    if (std::memcmp(&kb, &g_kb_last, sizeof kb) != 0) {
      g_kb_last = kb;
      g_kb_packet.fetch_add(1);
    }
    s.buttons |= kb.buttons;
    if (kb.thumb_lx) s.thumb_lx = kb.thumb_lx;
    if (kb.thumb_ly) s.thumb_ly = kb.thumb_ly;
    if (kb.thumb_rx) s.thumb_rx = kb.thumb_rx;
    if (kb.thumb_ry) s.thumb_ry = kb.thumb_ry;
    s.left_trigger = std::max(s.left_trigger, kb.left_trigger);
    s.right_trigger = std::max(s.right_trigger, kb.right_trigger);
    packet += g_kb_packet.load();
  } else if (!r && !autob) {
    return kErrorDeviceNotConnected;
  }
  if (user == 0) {
    g_pad_raw.store(PackPad(s));
    const bool combo = (s.buttons & kComboMask) == kComboMask;
    if (combo && !g_combo_held.exchange(true)) {
      if (g_ui) {
        auto* ui = g_ui;
        ui->PostTask([ui] { ui->ToggleOverlay(kTwneoMenuName); });
      }
    } else if (!combo) {
      g_combo_held.store(false);
    }
  }
  if (MenuOpen() || g_combo_held.load()) s = rex::hid::PadState{};

  if (state) {
    WriteBE32(state + 0, packet);
    WriteBE16(state + 4, s.buttons);
    state[6] = s.left_trigger;
    state[7] = s.right_trigger;
    WriteBE16(state + 8, static_cast<u16>(s.thumb_lx));
    WriteBE16(state + 10, static_cast<u16>(s.thumb_ly));
    WriteBE16(state + 12, static_cast<u16>(s.thumb_rx));
    WriteBE16(state + 14, static_cast<u16>(s.thumb_ry));
  }
  return kErrorSuccess;
}

}  // namespace

// The game's ACHIEVEMENTS menu: shows the window above, and tells the game the system UI is open
// until it closes (the game waits for that, as for any Xbox guide screen).
u32 TwneoShowAchievementsUI(u32 /*user_index*/) {
  auto* notify = &rex::kernel::GetCurrent().GetNotificationBroadcaster();
  g_ach_last_draw_ms.store(NowMs());  // the window gets a moment to appear before it counts as closed
  g_ach_notify.store(notify);
  notify->BroadcastNotification(0x9, 1);  // XN_SYS_UI open
  ShowAchievementsWindow();
  return 0;
}

REX_EXPORT(__imp__XamInputGetState, TwneoInputGetState)
REX_EXPORT(__imp__XamShowAchievementsUI, TwneoShowAchievementsUI)
REX_EXPORT(__imp__XamInputGetCapabilities, TwneoInputGetCaps)
REX_EXPORT(__imp__XamInputGetCapabilitiesEx, TwneoInputGetCapsEx)

void TwneoMenuInit(rex::ui::IUISystem& ui, rex::hid::IInputSystem& input) {
  g_ui = &ui;
  g_input = &input;
  LoadPrefs();
  auto r = ui.AddOverlays(kOverlays);
  std::fprintf(stderr, "[twneo] options menu %s\n", r ? "registered" : r.error().message.c_str());
  if (r && g_show_fps) ShowFps(true);
}

// Started from RecompLauncher, the game plays at once: its settings are on the launcher's page.
// After PLAY restarted the program to apply settings (SetSkipLauncherOnce), it plays at once too.
bool TwneoLauncherWanted() {
  const char* skip = std::getenv(kSkipLauncherEnv);
  const bool skip_once = skip && std::strcmp(skip, "1") == 0;
  if (skip_once) {  // once: a later restart from the in-game menu shows the launcher again
#if defined(_WIN32)
    _putenv_s(kSkipLauncherEnv, "");
#else
    unsetenv(kSkipLauncherEnv);
#endif
  }
  const char* rl = std::getenv("RECOMPLAUNCHER");
  return g_launcher_at_start && !skip_once && !(rl && std::strcmp(rl, "1") == 0);
}

void TwneoShowLauncher() {
  if (!g_ui) return;
  g_launcher_mode = true;
  auto* ui = g_ui;
  ui->PostTask([ui] { ui->ShowOverlay(kTwneoMenuName, true); });
}

bool TwneoLauncherOpen() { return g_launcher_mode.load(); }

const std::string& TwneoActiveTextMod() { return g_textmod; }
const std::string& TwneoActiveTexturePack() {
  // HD textures are experimental: they stay off until chosen in the menu.
  return g_texpack;
}
