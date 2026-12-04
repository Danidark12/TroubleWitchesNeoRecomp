// twneo - loose-file mod loader.
//
// The game ships a developer mode that reads each file loose from GAME:\DATA\... by its
// original name instead of from the .PACK archives. This hook turns that mode on for one
// load at a time, only when a replacement file exists, so mods are plain files dropped
// into the game folder (game\Data\TEXTURE\XBOX\NAME.BMP and so on).

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <regex>
#include <atomic>
#include <fstream>
#include <thread>
#include <vector>

extern "C" {
#include "mspack.h"
#include "lzx.h"
}

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#include "stb_image.h"
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <rex/kernel/heap.h>
#include <rex/kernel/thread_state.h>
#include <rex/ppc/hook.h>
#include <rex/setting.h>
#include <rex/settings_registry.h>

#include "generated/default/twneo_funcs.h"
#include "twneo_menu.h"

namespace {

constexpr uint32_t kNameTables = 0x826A59C0;   // per pack: array of {name, size}
constexpr uint32_t kLooseFileFlag = 0x828DD738; // 1 = read files loose from GAME:\DATA
constexpr uint32_t kOffsetTables = 0x826994F4;  // per pack: array of {offset/0x800, size}
// End of the game image: name pointers past it are not names (and may point at unmapped memory).
constexpr uint32_t kImageEnd = 0x828F0000;
const char* const kPackFiles[5] = {"ID00000_DATAS.PACK", "ID10000_STAGE.PACK", "ID20000_SOUND.PACK",
                                   "ID30000_ARCADE.PACK", "ID40000_XBOX.PACK"};
std::atomic<uint8_t*> g_base{nullptr};

uint32_t Load32(const uint8_t* base, uint32_t addr) {
  uint32_t v;
  std::memcpy(&v, base + addr, 4);
  return __builtin_bswap32(v);
}
void Store32(uint8_t* base, uint32_t addr, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(base + addr, &v, 4);
}

std::filesystem::path GameRoot() {
  auto s = REX_SETTINGS().Find("title.game_root");
  return s ? std::filesystem::path((*s)->GetText()) : std::filesystem::path("game");
}

// Path of a packed file relative to the DATA folder ("TEXTURE/XBOX/NAME.BMP"), from the name the
// game's developer mode would open: the part of the original name after "DATA\".
std::string RelPath(const uint8_t* base, uint32_t id) {
  const uint32_t pack = id / 10000, entry = id % 10000;
  if (pack > 4) return {};
  const uint32_t table = Load32(base, kNameTables + pack * 4);
  if (!table) return {};
  const uint32_t name_ptr = Load32(base, table + entry * 8);
  if (!name_ptr) return {};
  std::string name(reinterpret_cast<const char*>(base + name_ptr));
  std::string upper = name;
  for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  const size_t at = upper.find("\\DATA\\");
  if (at == std::string::npos) return {};
  std::string rel = name.substr(at + 6);
  for (char& c : rel) if (c == '\\') c = '/';
  return rel;
}

bool PrepareReplacement(uint8_t* base, uint32_t id, const std::filesystem::path& bmp);
bool PreparePack(uint8_t* base, uint32_t id, const std::string& rel);

// Where a replacement comes from: none, the active translation mod (game\mods\<name>\Data),
// or the plain mod folder (game\Data). The translation wins over plain mods.
enum class Source : uint8_t { kNone, kTextMod, kData, kPack };

std::mutex g_mutex;
std::unordered_map<uint32_t, Source> g_source;  // id -> where its replacement is

Source ModSource(uint8_t* base, uint32_t id) {
  std::lock_guard lock(g_mutex);
  auto it = g_source.find(id);
  if (it != g_source.end()) return it->second;
  Source src = Source::kNone;
  const std::string rel = RelPath(base, id);
  std::error_code ec;
  if (!rel.empty()) {
    const std::string& tm = TwneoActiveTextMod();
    if (!tm.empty() && PrepareReplacement(base, id, GameRoot() / "mods" / tm / "Data" / rel))
      src = Source::kTextMod;
    else if (PrepareReplacement(base, id, GameRoot() / "Data" / rel))
      src = Source::kData;
    else if (PreparePack(base, id, rel))
      src = Source::kPack;
  }
  g_source.emplace(id, src);
  return src;
}

// What a texture shows, for the texture pack: the game has only 480 MB, as on the console, and a
// 2x texture takes 4 times the memory, so not everything can be HD. The anime art comes first,
// then the backgrounds; the rest (effects, menus, text, items) stays original.
enum class Tier { kNone, kCharacter, kBackground };

Tier TextureTier(const std::string& rel) {
  // rel uses '/' between folders.
  static const std::regex character(
      R"(.*EVENT_CHARA/(GT|N[EJ]|EVENT_SHOP).*|(.*/)?(PLAYER\d+(_\dP)?|TW360_SELECT_PC\d+[BTM](_TRY)?(_E)?|AC_SELECT_CHRPC\d+(BUP|SOZAI(_E)?))"
      R"(|EYECATCH_CHR_STAGE\d+|CLEAR_RESULT_PC\d+_CUT|END_PC\d+_CUT\d+|BOSS\d+(_CHR\d*)?|ARCADE_BOSS\d+|M_BOSS\d+)"
      R"(|SECRET_OPEN_PC\d+|STAFF_PC\d+|STAFF_1P_CUT\d+|\d*STAFF_\d+)\.BMP)",
      std::regex::icase);
  static const std::regex background(
      R"((BG_SCENE|.*EVENT_BG)/.*|(.*/)?(BG_SHOP|.*_BG\d*|OP_STORY\d+)\.BMP)", std::regex::icase);
  // Menu backgrounds: the title screens, the main menu and the art beside Original Mode's
  // screen are HD (as backgrounds, with the same memory reserve); the other menu backgrounds stay
  // original.
  static const std::regex menu_art(
      R"((.*/)?(TW360_MAIN_MENU_BG|TW360_MAIN_TITLE_BG|TW360_MODE_TITLE_BG|AC_TITLE_BG|AC_TITLE_BG_CHR|TW360_AC_FRAME_?\d+)\.BMP)",
      std::regex::icase);
  static const std::regex menu(R"((.*/)?(TW360_.*_BG\d*|AC_TITLE_BG.*)\.BMP)", std::regex::icase);
  // Original Mode: only the drawn art; the in-game sprites of the witches and bosses stay original.
  static const std::regex original_sprites(
      R"(TEXTURE/ARCHADE/(PLAYER\d+(_\dP)?|BOSS\d+(_CHR\d*)?|M_BOSS\d+)\.BMP)", std::regex::icase);
  if (std::regex_match(rel, menu_art)) return Tier::kBackground;
  if (std::regex_match(rel, menu) || std::regex_match(rel, original_sprites)) return Tier::kNone;
  if (std::regex_match(rel, character)) return Tier::kCharacter;
  if (std::regex_match(rel, background)) return Tier::kBackground;
  return Tier::kNone;
}

// The game crashes when an allocation fails, so a pack texture is used only when there's room
// for it (the file read plus the texture made from it) with a reserve left for the rest of the
// game; otherwise that texture stays original. A stage takes most of its memory before its
// textures load, so the reserve covers what comes after them. Backgrounds keep a bigger
// reserve, so the characters (loaded last) still have room.
bool ReplacementFits(const std::filesystem::path& file, Tier tier) {
  std::error_code ec;
  const uint64_t bytes = std::filesystem::file_size(file, ec);
  if (ec) return true;
  auto* ts = rex::kernel::ThreadState::Get();
  auto* mem = ts ? ts->GetAddressSpace() : nullptr;
  if (!mem || !mem->GetBudgetPages()) return true;
  const uint64_t budget = uint64_t(mem->GetBudgetPages()) * 4096;
  const uint64_t used = uint64_t(mem->GetTitlePages()) * 4096;
  const uint64_t reserve = (tier == Tier::kBackground ? 130ull : 40ull) << 20;
  return used + 2 * bytes + reserve <= budget;
}

std::filesystem::path ReplacementFile(Source src, uint8_t* base, uint32_t id) {
  const std::string rel = RelPath(base, id);
  return src == Source::kPack ? GameRoot() / "mods_cache" / "Data" / rel : GameRoot() / "Data" / rel;
}

// Set while the game opens a replacement that is not in game\Data: the file open below then
// reads GAME:\<prefix>DATA\... instead of GAME:\DATA\... (the translation's folder, or the
// cache of converted texture-pack images).
thread_local std::string t_prefix;

// ---- Texture extraction (menu: "Extract textures") ----

uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
uint64_t Be64(const uint8_t* p) { return uint64_t(Be32(p)) << 32 | Be32(p + 4); }

struct MemFile { const uint8_t* rd; uint8_t* wr; size_t size, pos; };
mspack_file* MOpen(mspack_system*, const char* f, int) { return (mspack_file*)f; }
void MClose(mspack_file*) {}
int MRead(mspack_file* h, void* b, int n) {
  auto* f = (MemFile*)h; size_t left = f->size - f->pos; if ((size_t)n > left) n = (int)left;
  std::memcpy(b, f->rd + f->pos, n); f->pos += n; return n;
}
int MWrite(mspack_file* h, void* b, int n) {
  auto* f = (MemFile*)h; size_t left = f->size - f->pos; if ((size_t)n > left) n = (int)left;
  std::memcpy(f->wr + f->pos, b, n); f->pos += n; return n;
}
int MSeek(mspack_file*, off_t, int) { return -1; }
off_t MTell(mspack_file* f) { return (off_t)((MemFile*)f)->pos; }
void MMsg(mspack_file*, const char*, ...) {}
void* MAlloc(mspack_system*, size_t n) { return std::calloc(1, n); }
void MFree(void* p) { std::free(p); }
void MCopy(void* a, void* b, size_t n) { std::memmove(b, a, n); }
mspack_system g_msys = {MOpen, MClose, MRead, MWrite, MSeek, MTell, MMsg, MAlloc, MFree, MCopy, nullptr};

// Decompresses one XCompress (LZX native, magic 0x0FF512EE) stream. Raw data passes through.
bool Unpack(const uint8_t* d, size_t n, std::vector<uint8_t>& out) {
  if (n < 0x30 || Be32(d) != 0x0FF512EE) { out.assign(d, d + n); return true; }
  const uint32_t window = Be32(d + 0x10);
  const uint64_t unc = Be64(d + 0x18), comp = Be64(d + 0x20);
  const uint32_t ublock = Be32(d + 0x28);
  if (comp + 0x30 > n) return false;
  int wbits = 0; while ((1u << wbits) < window) ++wbits;
  out.assign(size_t(unc), 0);
  size_t outpos = 0;
  const uint8_t* p = d + 0x30; const uint8_t* end = p + comp;
  std::vector<uint8_t> lz;
  while (p + 4 <= end && outpos < unc) {
    const uint32_t bsize = Be32(p); p += 4;
    if (!bsize || p + bsize > end) break;
    const uint8_t* b = p; const uint8_t* be = p + bsize;
    lz.clear(); size_t bunc = 0;
    while (b + 2 <= be) {
      uint32_t fu = 0x8000;
      if (b[0] == 0xFF) { if (b + 5 > be) break; fu = uint32_t(b[1]) << 8 | b[2]; b += 3; }
      const uint32_t fc = uint32_t(b[0]) << 8 | b[1]; b += 2;
      if (!fc || b + fc > be) break;
      lz.insert(lz.end(), b, b + fc); b += fc; bunc += fu;
    }
    size_t want = std::min<size_t>(unc - outpos, ublock);
    if (bunc && bunc < want) want = bunc;
    MemFile in{lz.data(), nullptr, lz.size(), 0}, o{nullptr, out.data() + outpos, want, 0};
    lzxd_stream* s = lzxd_init(&g_msys, (mspack_file*)&in, (mspack_file*)&o, wbits, 0, 0x8000, (off_t)want, 0);
    const int r = s ? lzxd_decompress(s, (off_t)want) : MSPACK_ERR_NOMEMORY;
    if (s) lzxd_free(s);
    if (r != MSPACK_ERR_OK) return false;
    outpos += want; p += bsize;
  }
  out.resize(outpos);
  return true;
}

// ---- Images: game BMPs, and replacements in any common format ----

struct Img { int w = 0, h = 0; std::vector<uint8_t> rgba; };

// The game's BMPs: BI_RGB, 32-bit with the alpha in the fourth byte, or 24-bit.
bool ParseBmp(const uint8_t* p, size_t n, Img& img) {
  if (n < 54 || p[0] != 'B' || p[1] != 'M') return false;
  uint32_t off; int32_t w, h; uint16_t bpp;
  std::memcpy(&off, p + 10, 4); std::memcpy(&w, p + 18, 4); std::memcpy(&h, p + 22, 4); std::memcpy(&bpp, p + 28, 2);
  if (w <= 0 || h == 0 || (bpp != 32 && bpp != 24)) return false;
  const bool bottom_up = h > 0; if (h < 0) h = -h;
  const size_t stride = bpp == 32 ? size_t(w) * 4 : (size_t(w) * 3 + 3) & ~size_t(3);
  if (off + stride * size_t(h) > n) return false;
  img.w = w; img.h = h; img.rgba.assign(size_t(w) * h * 4, 255);
  for (int y = 0; y < h; ++y) {
    const uint8_t* row = p + off + stride * size_t(bottom_up ? h - 1 - y : y);
    uint8_t* o = img.rgba.data() + size_t(y) * w * 4;
    for (int x = 0; x < w; ++x) {
      const uint8_t* q = row + x * (bpp / 8);
      o[x * 4 + 0] = q[2]; o[x * 4 + 1] = q[1]; o[x * 4 + 2] = q[0];
      o[x * 4 + 3] = bpp == 32 ? q[3] : 255;
    }
  }
  return true;
}

bool WriteBmp32(const std::filesystem::path& path, const Img& img) {
  const uint32_t data = uint32_t(img.w) * img.h * 4;
  uint8_t hdr[54] = {'B', 'M'};
  auto put32 = [&](int at, uint32_t v) { std::memcpy(hdr + at, &v, 4); };
  put32(2, 54 + data); put32(10, 54); put32(14, 40); put32(18, uint32_t(img.w)); put32(22, uint32_t(img.h));
  hdr[26] = 1; hdr[28] = 32; put32(34, data);
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  f.write(reinterpret_cast<const char*>(hdr), 54);
  std::vector<uint8_t> row(size_t(img.w) * 4);
  for (int y = img.h - 1; y >= 0; --y) {
    const uint8_t* s = img.rgba.data() + size_t(y) * img.w * 4;
    for (int x = 0; x < img.w; ++x) {
      row[x * 4 + 0] = s[x * 4 + 2]; row[x * 4 + 1] = s[x * 4 + 1];
      row[x * 4 + 2] = s[x * 4 + 0]; row[x * 4 + 3] = s[x * 4 + 3];
    }
    f.write(reinterpret_cast<const char*>(row.data()), row.size());
  }
  return bool(f);
}

Img Resize(const Img& src, int nw, int nh) {
  Img out; out.w = nw; out.h = nh; out.rgba.resize(size_t(nw) * nh * 4);
  for (int y = 0; y < nh; ++y) {
    const float fy = std::max(0.0f, (y + 0.5f) * src.h / nh - 0.5f);
    const int y0 = std::min(int(fy), src.h - 1), y1 = std::min(y0 + 1, src.h - 1); const float ty = fy - y0;
    for (int x = 0; x < nw; ++x) {
      const float fx = std::max(0.0f, (x + 0.5f) * src.w / nw - 0.5f);
      const int x0 = std::min(int(fx), src.w - 1), x1 = std::min(x0 + 1, src.w - 1); const float tx = fx - x0;
      for (int c = 0; c < 4; ++c) {
        auto at = [&](int xx, int yy) { return float(src.rgba[(size_t(yy) * src.w + xx) * 4 + c]); };
        const float v = (at(x0, y0) * (1 - tx) + at(x1, y0) * tx) * (1 - ty) + (at(x0, y1) * (1 - tx) + at(x1, y1) * tx) * ty;
        out.rgba[(size_t(y) * nw + x) * 4 + c] = uint8_t(std::lround(std::clamp(v, 0.0f, 255.0f)));
      }
    }
  }
  return out;
}

std::atomic<int> g_dump_done{0}, g_dump_total{0}, g_dump_failed{0};
std::atomic<bool> g_dump_running{false};

void DumpWorker(uint8_t* base) {
  struct Item { int pack; uint32_t off, size; std::string rel; };
  std::vector<Item> items;
  for (int pack = 0; pack < 5; ++pack) {
    const uint32_t names = Load32(base, kNameTables + pack * 4);
    const uint32_t offs = Load32(base, kOffsetTables + pack * 4);
    for (uint32_t e = 0; names && offs; ++e) {
      const uint32_t np = Load32(base, names + e * 8);
      if (np < 0x82000000u || np >= kImageEnd) break;
      std::string name(reinterpret_cast<const char*>(base + np));
      std::string up = name;
      for (char& c : up) c = char(std::toupper((unsigned char)c));
      if (up.rfind("C:\\TEMP", 0) != 0) break;
      if (up.size() < 4 || up.compare(up.size() - 4, 4, ".BMP") != 0) continue;
      const size_t at = up.find("\\DATA\\");
      if (at == std::string::npos) continue;
      std::string rel = name.substr(at + 6);
      for (char& c : rel) if (c == '\\') c = '/';
      items.push_back({pack, Load32(base, offs + e * 8) * 0x800u, Load32(base, offs + e * 8 + 4), rel});
    }
  }
  g_dump_total = int(items.size());
  const std::filesystem::path root = GameRoot() / "Data";
  int open_pack = -1; std::ifstream pf;
  std::vector<uint8_t> raw, out;
  for (const Item& it : items) {
    if (it.pack != open_pack) { pf = std::ifstream(root / kPackFiles[it.pack], std::ios::binary); open_pack = it.pack; }
    raw.resize(it.size);
    pf.seekg(it.off);
    bool ok = pf && pf.read(reinterpret_cast<char*>(raw.data()), it.size) && Unpack(raw.data(), raw.size(), out);
    Img img;
    if (ok && ParseBmp(out.data(), out.size(), img)) {
      // PNG keeps the transparency and opens in any image editor or upscaler.
      std::error_code ec;
      std::filesystem::path dst = std::filesystem::path("texture_dump") / it.rel;
      dst.replace_extension(".png");
      std::filesystem::create_directories(dst.parent_path(), ec);
      ok = stbi_write_png(dst.string().c_str(), img.w, img.h, 4, img.rgba.data(), img.w * 4) != 0;
      if (!ok) ++g_dump_failed;
    } else if (ok) {
      // A BMP kind this reader does not convert (palette, compressed): keep it as it is.
      std::error_code ec;
      const std::filesystem::path dst = std::filesystem::path("texture_dump") / it.rel;
      std::filesystem::create_directories(dst.parent_path(), ec);
      std::ofstream(dst, std::ios::binary).write(reinterpret_cast<const char*>(out.data()), out.size());
    } else {
      pf.clear();
      ++g_dump_failed;
    }
    ++g_dump_done;
  }
  g_dump_running = false;
}

// ---- High-resolution replacements ----
// A replacement may be an integer multiple of the original size (an upscale). The game keeps
// the image size and its reciprocal in the texture object and turns sprite pixel coordinates
// into texture coordinates with them, so after the texture is created from the big image those
// fields are put back to the original size: the GPU samples the big image at the same spots.

struct Dims { uint32_t w = 0, h = 0; };
std::unordered_map<uint32_t, Dims> g_orig_dims;     // id -> original image size
std::unordered_map<uint32_t, Dims> g_pending_scale; // guest buffer -> original image size

bool BmpDims(const uint8_t* p, size_t n, Dims& d) {
  if (n < 26 || p[0] != 'B' || p[1] != 'M') return false;
  int32_t w, h;
  std::memcpy(&w, p + 18, 4); std::memcpy(&h, p + 22, 4);  // little-endian BMP fields
  d.w = uint32_t(w < 0 ? -w : w); d.h = uint32_t(h < 0 ? -h : h);
  return d.w && d.h;
}

bool OriginalDims(uint8_t* base, uint32_t id, Dims& d) {
  {
    std::lock_guard lock(g_mutex);
    auto it = g_orig_dims.find(id);
    if (it != g_orig_dims.end()) { d = it->second; return d.w != 0; }
  }
  const uint32_t pack = id / 10000, entry = id % 10000;
  Dims found;
  const uint32_t offs = pack < 5 ? Load32(base, kOffsetTables + pack * 4) : 0;
  if (offs) {
    std::ifstream f(GameRoot() / "Data" / kPackFiles[pack], std::ios::binary);
    std::vector<uint8_t> raw(Load32(base, offs + entry * 8 + 4)), out;
    f.seekg(std::streamoff(Load32(base, offs + entry * 8)) * 0x800);
    if (f.read(reinterpret_cast<char*>(raw.data()), raw.size()) && Unpack(raw.data(), raw.size(), out)) {
      BmpDims(out.data(), out.size(), found);
    }
  }
  std::lock_guard lock(g_mutex);
  g_orig_dims[id] = found;
  d = found;
  return found.w != 0;
}

void Store32f(uint8_t* base, uint32_t addr, float f) {
  uint32_t v; std::memcpy(&v, &f, 4); Store32(base, addr, v);
}

// The original image of a packed file, straight from the .PACK.
bool OriginalImage(uint8_t* base, uint32_t id, Img& img) {
  const uint32_t pack = id / 10000, entry = id % 10000;
  const uint32_t offs = pack < 5 ? Load32(base, kOffsetTables + pack * 4) : 0;
  if (!offs) return false;
  std::ifstream f(GameRoot() / "Data" / kPackFiles[pack], std::ios::binary);
  std::vector<uint8_t> raw(Load32(base, offs + entry * 8 + 4)), out;
  f.seekg(std::streamoff(Load32(base, offs + entry * 8)) * 0x800);
  return f.read(reinterpret_cast<char*>(raw.data()), raw.size()) && Unpack(raw.data(), raw.size(), out) &&
         ParseBmp(out.data(), out.size(), img);
}

std::string Lower(std::string s) {
  for (char& c : s) c = char(std::tolower((unsigned char)c));
  return s;
}

// Lower-case file names (without extension) of every packed file, to tell "NAME_E" apart from
// "NAME" plus an upscaler suffix.
const std::vector<std::string>& KnownStems(uint8_t* base) {
  static std::vector<std::string> stems = [base] {
    std::vector<std::string> out;
    for (int pack = 0; pack < 5; ++pack) {
      const uint32_t names = Load32(base, kNameTables + pack * 4);
      for (uint32_t e = 0; names; ++e) {
        const uint32_t np = Load32(base, names + e * 8);
        if (np < 0x82000000u || np >= kImageEnd) break;
        std::string name(reinterpret_cast<const char*>(base + np));
        if (Lower(name).rfind("c:\\temp", 0) != 0) break;
        name = name.substr(name.find_last_of('\\') + 1);
        out.push_back(Lower(name.substr(0, name.find_last_of('.'))));
      }
    }
    return out;
  }();
  return stems;
}

// True when fstem is stem itself or stem plus a suffix, and no longer packed name fits better.
bool StemMatches(uint8_t* base, const std::string& fstem, const std::string& stem) {
  auto prefix = [&](const std::string& s) {
    return fstem == s || (fstem.size() > s.size() && fstem.compare(0, s.size(), s) == 0 &&
                          !std::isalnum((unsigned char)fstem[s.size()]));
  };
  if (!prefix(stem)) return false;
  if (fstem == stem) return true;
  for (const std::string& k : KnownStems(base))
    if (k.size() > stem.size() && prefix(k)) return false;
  return true;
}

// Loads a replacement in any common format and writes it as the game's BMP: an integer multiple
// of the original size, with the original transparency when the upscaler dropped it.
bool ConvertImage(uint8_t* base, uint32_t id, const std::filesystem::path& best, const std::filesystem::path& bmp,
                  bool strict = false) {
  int w, h, n;
  if (strict) {
    // A pack is one flat folder, where two textures with the same name (from different parts of
    // the game, with different sizes) can meet: use an image only if its shape is the original's.
    Img orig;
    if (!stbi_info(best.string().c_str(), &w, &h, &n) || !OriginalImage(base, id, orig)) return false;
    const int k = int(std::lround(double(w) / orig.w));
    if (k < 1 || std::abs(w - orig.w * k) > k * 2 || std::abs(h - orig.h * k) > k * 2) return false;
  }
  stbi_uc* px = stbi_load(best.string().c_str(), &w, &h, &n, 4);
  if (!px) return false;
  Img img; img.w = w; img.h = h; img.rgba.assign(px, px + size_t(w) * h * 4);
  stbi_image_free(px);

  Img orig;
  if (OriginalImage(base, id, orig)) {
    // Upscales must be an exact multiple of the original size.
    const int k = std::max(1, int(std::lround(double(img.w) / orig.w)));
    if (img.w != orig.w * k || img.h != orig.h * k) img = Resize(img, orig.w * k, orig.h * k);
    // Upscalers often drop the alpha channel: take it from the original, scaled up.
    bool opaque = true;
    for (size_t i = 3; i < img.rgba.size() && opaque; i += 4) opaque = img.rgba[i] == 255;
    bool orig_opaque = true;
    for (size_t i = 3; i < orig.rgba.size() && orig_opaque; i += 4) orig_opaque = orig.rgba[i] == 255;
    if (opaque && !orig_opaque) {
      const Img a = Resize(orig, img.w, img.h);
      for (size_t i = 3; i < img.rgba.size(); i += 4) img.rgba[i] = a.rgba[i];
    }
  }
  return WriteBmp32(bmp, img);
}

// Makes sure the BMP the game will read exists. A replacement can be saved as PNG, JPG, TGA or
// BMP, with the original name or the original name plus a suffix (upscalers add things like
// "-gigapixel-2x"). It is turned into the game's BMP format next to it: integer multiple of the
// original size, and with the original transparency when the upscaler dropped it.
bool PrepareReplacement(uint8_t* base, uint32_t id, const std::filesystem::path& bmp) {
  std::error_code ec;
  const std::filesystem::path dir = bmp.parent_path();
  if (!std::filesystem::is_directory(dir, ec)) return false;
  const std::string stem = Lower(bmp.stem().string());
  std::filesystem::path best;
  std::filesystem::file_time_type best_time{};
  bool have_bmp = false;
  std::filesystem::file_time_type bmp_time{};
  for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
    if (!e.is_regular_file(ec)) continue;
    const std::string name = Lower(e.path().filename().string());
    const std::string ext = Lower(e.path().extension().string());
    const std::string fstem = Lower(e.path().stem().string());
    if (name == stem + ".bmp") { have_bmp = true; bmp_time = e.last_write_time(ec); continue; }
    if (ext != ".png" && ext != ".jpg" && ext != ".jpeg" && ext != ".tga" && ext != ".bmp") continue;
    if (!StemMatches(base, fstem, stem)) continue;
    const auto t = e.last_write_time(ec);
    if (best.empty() || t > best_time) { best = e.path(); best_time = t; }
  }
  if (best.empty()) return have_bmp;
  if (have_bmp && bmp_time >= best_time) return true;  // already converted

  return ConvertImage(base, id, best, bmp) || have_bmp;
}

// Texture pack: the folder in game\mods chosen in the menu ("HD textures"), with images anywhere
// inside, named like the originals (an upscaler suffix is fine). Converted copies go to
// game\mods_cache\Data\<original path>, which the game then reads.
std::unordered_map<std::string, std::vector<std::filesystem::path>>& PackFiles(uint8_t* base) {
  static std::unordered_map<std::string, std::vector<std::filesystem::path>> files = [base] {
    std::unordered_map<std::string, std::vector<std::filesystem::path>> out;
    const std::string& pack_name = TwneoActiveTexturePack();
    if (pack_name.empty()) return out;
    // Converted copies made by an older version may be wrong: start the cache again.
    {
      std::error_code ec;
      const std::filesystem::path cache = GameRoot() / "mods_cache";
      const std::filesystem::path stamp = cache / "cache_version.txt";
      std::ifstream in(stamp);
      std::string v;
      std::getline(in, v);
      in.close();
      if (v != "3") {
        std::filesystem::remove_all(cache, ec);
        std::filesystem::create_directories(cache, ec);
        std::ofstream(stamp) << "3\n";
      }
    }
    std::unordered_set<std::string> known(KnownStems(base).begin(), KnownStems(base).end());
    std::error_code ec;
    const std::filesystem::path pack = GameRoot() / "mods" / pack_name;
    for (auto it = std::filesystem::recursive_directory_iterator(pack, ec);
         !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
      if (!it->is_regular_file(ec)) continue;
      const std::string ext = Lower(it->path().extension().string());
      if (ext != ".png" && ext != ".jpg" && ext != ".jpeg" && ext != ".tga" && ext != ".bmp") continue;
      const std::string fstem = Lower(it->path().stem().string());
      std::string owner;
      if (known.count(fstem)) owner = fstem;
      for (size_t i = fstem.size(); owner.empty() && i-- > 1;)
        if (!std::isalnum((unsigned char)fstem[i]) && known.count(fstem.substr(0, i))) owner = fstem.substr(0, i);
      if (!owner.empty()) out[owner].push_back(it->path());
    }
    return out;
  }();
  return files;
}

// How far an upscale is from the original texture: the upscale shrunk back to the original size
// (averaging each k x k block), then the mean color difference over the original's visible
// pixels. A flat pack can hold two images with the same name (the Arrange and the Original Mode
// versions of a texture), sometimes even with the same shape; only the content tells them apart.
double MatchScore(uint8_t* base, uint32_t id, const std::filesystem::path& file) {
  constexpr double kNoMatch = 1e9;
  Img orig;
  int w, h, n;
  if (!OriginalImage(base, id, orig) || !stbi_info(file.string().c_str(), &w, &h, &n)) return kNoMatch;
  const int k = int(std::lround(double(w) / orig.w));
  if (k < 1 || std::abs(w - orig.w * k) > k * 2 || std::abs(h - orig.h * k) > k * 2) return kNoMatch;
  stbi_uc* px = stbi_load(file.string().c_str(), &w, &h, &n, 4);
  if (!px) return kNoMatch;
  Img img; img.w = w; img.h = h; img.rgba.assign(px, px + size_t(w) * h * 4);
  stbi_image_free(px);
  if (img.w != orig.w * k || img.h != orig.h * k) img = Resize(img, orig.w * k, orig.h * k);
  double sum = 0, sum_all = 0;
  uint64_t count = 0, count_all = 0;
  for (int y = 0; y < orig.h; ++y)
    for (int x = 0; x < orig.w; ++x) {
      double c[3] = {0, 0, 0};
      for (int yy = 0; yy < k; ++yy)
        for (int xx = 0; xx < k; ++xx) {
          const uint8_t* q = &img.rgba[(size_t(y * k + yy) * img.w + x * k + xx) * 4];
          c[0] += q[0]; c[1] += q[1]; c[2] += q[2];
        }
      const uint8_t* o = &orig.rgba[(size_t(y) * orig.w + x) * 4];
      double d = 0;
      for (int i = 0; i < 3; ++i) d += std::abs(c[i] / (k * k) - o[i]);
      sum_all += d; ++count_all;
      if (o[3] >= 128) { sum += d; ++count; }
    }
  if (count * 20 < count_all) { sum = sum_all; count = count_all; }
  return count ? sum / (3.0 * count) : kNoMatch;
}

bool PreparePack(uint8_t* base, uint32_t id, const std::string& rel) {
  if (TextureTier(rel) == Tier::kNone) return false;
  auto& files = PackFiles(base);
  if (files.empty()) return false;
  const std::filesystem::path relp(rel);
  auto it = files.find(Lower(relp.stem().string()));
  if (it == files.end()) return false;
  std::error_code ec;
  const std::filesystem::path cache = GameRoot() / "mods_cache" / "Data" / relp;
  if (std::filesystem::exists(cache, ec)) {
    bool fresh = true;
    for (const auto& f : it->second)
      fresh &= std::filesystem::last_write_time(cache, ec) >= std::filesystem::last_write_time(f, ec);
    if (fresh) return true;
  }
  // A file named exactly like the texture (EVBG_008.png) is a deliberate replacement, such as a
  // redrawn picture: it is used when its shape fits, whatever it shows.
  const std::filesystem::path* best = nullptr;
  for (const auto& f : it->second) {
    if (Lower(f.stem().string()) != it->first) continue;
    Img orig;
    int w, h, n;
    if (!OriginalImage(base, id, orig) || !stbi_info(f.string().c_str(), &w, &h, &n)) continue;
    const int k = int(std::lround(double(w) / orig.w));
      if (k >= 1 && std::abs(w - orig.w * k) <= k * 2 && std::abs(h - orig.h * k) <= k * 2) {
      best = &f;
      break;
    }
  }
  // Otherwise the candidate closest to the original; none if even that one is a different picture.
  constexpr double kMaxScore = 20.0;
  double best_score = kMaxScore;
  for (const auto& f : it->second) {
    if (best && Lower(best->stem().string()) == it->first) break;
    const double score = MatchScore(base, id, f);
    if (score <= best_score) { best_score = score; best = &f; }
  }
  std::filesystem::create_directories(cache.parent_path(), ec);
  if (best && ConvertImage(base, id, *best, cache)) return true;
  std::filesystem::remove(cache, ec);
  return false;
}

}  // namespace

extern "C" void __imp__sub_82214070(PPCContext& ctx, uint8_t* base);

// sub_82214070(loader, id = pack * 10000 + entry, out buffer): loads one packed file.
REX_HOOK_RAW(sub_82214070) {
  g_base.store(base);
  const uint32_t id = ctx.r4.u32;
  Source src = ModSource(base, id);
  if (src == Source::kPack || src == Source::kData) {
    const Tier tier = src == Source::kPack ? TextureTier(RelPath(base, id)) : Tier::kCharacter;
    if (!ReplacementFits(ReplacementFile(src, base, id), tier)) src = Source::kNone;
  }
  if (src == Source::kNone) {
    __imp__sub_82214070(ctx, base);
    return;
  }
  const uint32_t out_ptr = ctx.r5.u32;
  // The loader keeps the last pack open (r3+0 = its number, r3+4 = the handle) and reads the
  // next file of that pack straight from it, without looking at loose files. Mark it as
  // "another pack" so the loader closes it and takes the loose path.
  const uint32_t loader = ctx.r3.u32;
  if (Load32(base, loader) == id / 10000) Store32(base, loader, 0xFFFFFFFEu);
  const uint32_t old = Load32(base, kLooseFileFlag);
  Store32(base, kLooseFileFlag, 1);
  t_prefix = src == Source::kTextMod ? "mods\\" + TwneoActiveTextMod() + "\\"
           : src == Source::kPack    ? std::string("mods_cache\\")
                                     : std::string();
  __imp__sub_82214070(ctx, base);
  t_prefix.clear();
  Store32(base, kLooseFileFlag, old);

  // An upscaled BMP: remember the original size for the texture created from this buffer.
  const uint32_t buf = Load32(base, out_ptr);
  Dims mod, orig;
  if (buf && BmpDims(base + buf, 26, mod) && OriginalDims(base, id, orig) &&
      (mod.w != orig.w || mod.h != orig.h)) {
    std::lock_guard lock(g_mutex);
    g_pending_scale[buf] = orig;
  }
}

extern "C" void __imp__sub_822A0FA0(PPCContext& ctx, uint8_t* base);

// sub_822A0FA0(path, ...): opens a file. The loose loader above builds "GAME:\DATA\..." in a
// 400-byte stack buffer; for the translation mod the path gets "mods\<name>\" after "GAME:\".
REX_HOOK_RAW(sub_822A0FA0) {
  if (!t_prefix.empty()) {
    char* path = reinterpret_cast<char*>(base + ctx.r3.u32);
    const std::string cur(path);
    const size_t colon = cur.find(":\\");
    const std::string fixed = colon == std::string::npos ? cur
        : cur.substr(0, colon + 2) + t_prefix + cur.substr(colon + 2);
    if (colon != std::string::npos && fixed.size() < 380) std::memcpy(path, fixed.c_str(), fixed.size() + 1);
  }
  __imp__sub_822A0FA0(ctx, base);
}

extern "C" void __imp__sub_824A9B18(PPCContext& ctx, uint8_t* base);

// sub_824A9B18: 2D texture object, create from an image file in memory (r4 = data).
// Fields: 308/312 and 348/352 image width/height, 336/340 their reciprocals (pixel -> UV).
REX_HOOK_RAW(sub_824A9B18) {
  const uint32_t self = ctx.r3.u32, data = ctx.r4.u32;
  __imp__sub_824A9B18(ctx, base);
  Dims orig;
  {
    std::lock_guard lock(g_mutex);
    auto it = g_pending_scale.find(data);
    if (it == g_pending_scale.end()) return;
    orig = it->second;
    g_pending_scale.erase(it);
  }
  Store32(base, self + 308, orig.w);
  Store32(base, self + 312, orig.h);
  Store32f(base, self + 336, 1.0f / float(orig.w));
  Store32f(base, self + 340, 1.0f / float(orig.h));
  Store32(base, self + 348, orig.w);  // second copy of the size, used by some draws (windows)
  Store32(base, self + 352, orig.h);
}

bool TwneoDumpAvailable() { return g_base.load() != nullptr; }

void TwneoDumpStart() {
  uint8_t* base = g_base.load();
  if (!base || g_dump_running.exchange(true)) return;
  g_dump_done = 0; g_dump_total = 0; g_dump_failed = 0;
  std::thread(DumpWorker, base).detach();
}

void TwneoDumpStatus(int& done, int& total, int& failed, bool& running) {
  done = g_dump_done; total = g_dump_total; failed = g_dump_failed; running = g_dump_running;
}

// Buttons the port presses for player 1, on every controller poll of the game.
//  - The storage questions after START ("select a storage device" for saves and for replays)
//    always get A: the answer is always the same folder, so asking is pointless.
//  - With "skip intro" on, START is pressed while the logos play, so the game opens on the
//    "PRESS START" title screen.
// The title flow keeps its step in 0x828D6EDC: 0 waiting for START, 7 and 20 the two storage
// questions waiting for A.
static std::atomic<long long> g_title_start_ms{0};

void TwneoNoteStartPress() {
  // The first START after the logos is the one on the title screen; the storage questions
  // come right after it.
  long long zero = 0;
  g_title_start_ms.compare_exchange_strong(zero, std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now().time_since_epoch()).count());
}

uint16_t TwneoAutoButtons(bool skip_intro) {
  uint8_t* base = g_base.load();
  if (!base) return 0;
  constexpr uint32_t kTitleStep = 0x828D6EDC;   // title flow after START
  constexpr uint32_t kBootPhase = 0x82868944;   // 1 while the logos play, 2+ from the title
  const uint32_t step = Load32(base, kTitleStep);
  const uint32_t phase = Load32(base, kBootPhase);
  using namespace std::chrono;
  const auto now = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
  const bool pulse = (now / 120) % 2 == 0;  // press 120 ms, release 120 ms
  // Each help is used once per run. The logos: until the title shows. The storage questions:
  // only in the minute after START on the title screen, and only until the title flow is
  // over. The same step values come back later for the game's other messages (such as "quit
  // and return to the title"), which must be answered by the player.
  static bool logos_done = false, questions_done = false, step_seen = false;
  if (phase >= 2) logos_done = true;
  const long long start = g_title_start_ms.load();
  if (step != 0) step_seen = true;
  else if (step_seen) questions_done = true;
  if (start && now - start > 60000) questions_done = true;
  if (start && !questions_done && (step == 7 || step == 16 || step == 20)) return pulse ? 0x1000 : 0;  // A
  if (skip_intro && !logos_done) return pulse ? 0x0010 : 0;                               // START
  return 0;
}

// Launcher cheats, through the game's own developer switches (left in the release build, with
// no menu to reach them): they change nothing in the save, so turning them off undoes them.
void TwneoClearGameAchievements() {
  uint8_t* base = g_base.load();
  if (!base) return;
  // The two profiles' system data (see TwneoApplyCheats): +2408 holds the awarded achievements.
  for (int i = 1; i <= 2; ++i) {
    const uint32_t obj = Load32(base, 0x827E1388u + 4 * i);
    if (!obj || Load32(base, obj) != 0x820DA584u) continue;
    base[obj + 256 + 2408] = 0;
    base[obj + 256 + 2409] = 0;
  }
}

void TwneoApplyCheats(bool unlock_all, bool invincible, bool infinite_lives, int money, int score) {
  uint8_t* base = g_base.load();
  if (!base) return;
  constexpr uint32_t kSecretCharacters = 0x828DBB38;  // "Secret Char Open": 0 save, 2 both open
  constexpr uint32_t kSecretMode = 0x828DBB3C;        // "AC Secret Mode Open": 0 save, 1 open
  constexpr uint32_t kInvincible = 0x828DBA9F;        // "Player MUTEKI!" (byte)
  constexpr uint32_t kLives = 0x828D5DD4;             // hearts of player 1 and 2 (int32 each)
  constexpr uint32_t kGold = 0x828D5D7C;              // gold of player 1 and 2 (uint32 each)
  constexpr uint32_t kScore = 0x828D5D88;             // score of player 1 and 2 (int64 each)
  constexpr int kFactor[] = {1, 2, 5, 10};
  static bool unlock_set = false, invincible_set = false;
  if (unlock_all) {
    Store32(base, kSecretCharacters, 2);
    Store32(base, kSecretMode, 1);
    unlock_set = true;
  } else if (unlock_set) {
    Store32(base, kSecretCharacters, 0);
    Store32(base, kSecretMode, 0);
    unlock_set = false;
  }
  if (invincible) {
    base[kInvincible] = 1;
    invincible_set = true;
  } else if (invincible_set) {
    base[kInvincible] = 0;
    invincible_set = false;
  }
  // Infinite lives: a heart lost is given back right away (the game ends a run only when the
  // count goes below zero, so it never gets there). A new run sets the count again.
  static int32_t hearts[2] = {0, 0};
  for (int p = 0; p < 2; ++p) {
    const int32_t v = static_cast<int32_t>(Load32(base, kLives + 4 * p));
    if (infinite_lives && v < hearts[p] && v >= -1 && hearts[p] <= 9)
      Store32(base, kLives + 4 * p, static_cast<uint32_t>(hearts[p]));
    else
      hearts[p] = v;
  }
  // Money and score multipliers: what the game adds is added again (factor - 1) times. Money
  // shows 6 digits and the score 10, so they stop there.
  constexpr uint32_t kMaxGold = 999999;
  constexpr uint64_t kMaxScore = 9999999999ull;
  static uint32_t gold[2] = {0, 0};
  static uint64_t points[2] = {0, 0};
  for (int p = 0; p < 2; ++p) {
    uint32_t g = Load32(base, kGold + 4 * p);
    if (money == 4 && g < kMaxGold) {
      g = kMaxGold;
      Store32(base, kGold + 4 * p, g);
    } else if (money >= 1 && money <= 3 && g > gold[p] && g <= kMaxGold) {
      g = static_cast<uint32_t>(std::min<uint64_t>(kMaxGold, g + uint64_t(g - gold[p]) * (kFactor[money] - 1)));
      Store32(base, kGold + 4 * p, g);
    }
    gold[p] = g;
    const uint32_t a = kScore + 8 * p;
    uint64_t s = (uint64_t(Load32(base, a)) << 32) | Load32(base, a + 4);
    if (score >= 1 && score <= 3 && s > points[p] && s <= kMaxScore) {
      s = std::min<uint64_t>(kMaxScore, s + (s - points[p]) * (kFactor[score] - 1));
      Store32(base, a, static_cast<uint32_t>(s >> 32));
      Store32(base, a + 4, static_cast<uint32_t>(s));
    }
    points[p] = s;
  }
}
