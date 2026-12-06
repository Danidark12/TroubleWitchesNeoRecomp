// twneo - keeps the game at its own speed, 60 frames per second.
//
// The game moves one step per frame it draws, so it runs too fast whenever it draws more than 60
// frames a second. That happens with V-Sync off (the SDK then sends the game a vertical blank every
// millisecond, and gpu.frame_limit only limits what is shown, not what the game draws) and was
// reported on PCs with screens above 60 Hz. Sound plays at its normal speed, so only the game
// is faster.
//
// Every frame the game draws ends in VdSwap. This file wraps the SDK's VdSwap: when the speed lock
// is on, it waits until 1/60 s has passed since the previous frame before handing the frame on.
// The lock is built in, with no option: it is always on in low-latency mode (V-Sync off), and with
// V-Sync on it turns on as soon as the game is measured above 64 FPS for two seconds in a row. At a
// steady 60 with V-Sync it never waits.

#include "twneo_menu.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>

#include <rex/logging/log_category.h>
#include <rex/platform/dynlib.h>
#include <rex/platform/thread.h>
#include <rex/ppc/hook.h>
#include <rex/setting.h>
#include <rex/settings_registry.h>

namespace {

using Clock = std::chrono::steady_clock;
// The game's frame rate: the title's video mode is 60 Hz (ui.video_mode_refresh_rate).
constexpr Clock::duration kPeriod = std::chrono::duration_cast<Clock::duration>(std::chrono::nanoseconds(16'666'667));
// Above this the game is running fast: 60 plus room for timing noise.
constexpr int kFastFps = 64;
// Seconds in a row above kFastFps before Auto turns the lock on.
constexpr int kFastSeconds = 2;

std::atomic<bool> g_detected{false};  // the lock saw the game running fast this session
std::atomic<bool> g_active{false};  // the lock paced the last frame
std::atomic<int> g_fps{0};

std::string SettingText(const char* name) {
  auto s = REX_SETTINGS().Find(name);
  return s ? (*s)->GetText() : std::string();
}

using GuestFunction = void (*)(PPCContext&, u8*);

// The SDK's own VdSwap, exported by rexkernel (rexkernel.dll on Windows, librexkernel.so on Linux,
// with a "rd" or "d" suffix in RelWithDebInfo and Debug builds of the SDK). This file's
// __imp__VdSwap replaces it for the game.
GuestFunction OriginalVdSwap() {
  static const GuestFunction fn = [] {
    static rex::platform::DynamicLibrary kernel;
    GuestFunction f = nullptr;
    for (const char* name : {"rexkernel", "rexkernelrd", "rexkerneld"}) {
      if (kernel.LoadNamed(name)) f = kernel.GetSymbol<GuestFunction>("__imp__VdSwap");
      if (f) break;
    }
    if (f) {
      REXLOG_CAT_INFO(::rex::log::gpu, "twneo: game speed lock ready");
    } else {
      REXLOG_CAT_ERROR(::rex::log::gpu, "twneo: VdSwap of rexkernel not found ({}), the game cannot present",
                       kernel.GetLastError());
    }
    return f;
  }();
  return fn;
}

void PaceFrame() {
  static std::mutex mutex;
  static Clock::time_point window_start{};
  static int frames = 0;
  static int fast_seconds = 0;
  static bool vsync_off = false;
  static Clock::time_point next{};  // earliest time of the next frame while the lock is on

  std::lock_guard lock(mutex);
  const Clock::time_point now = Clock::now();

  if (window_start == Clock::time_point{}) {  // first frame
    window_start = now;
    vsync_off = SettingText("gpu.vsync") == "false";
    REXLOG_CAT_INFO(::rex::log::gpu, "twneo: game speed lock {}, gpu.vsync {}, gpu.frame_limit {}",
                    vsync_off ? "on (low latency)" : "auto", SettingText("gpu.vsync"),
                    SettingText("gpu.frame_limit"));
  }
  ++frames;
  if (now - window_start >= std::chrono::seconds(1)) {
    const double seconds = std::chrono::duration<double>(now - window_start).count();
    const int fps = static_cast<int>(frames / seconds + 0.5);
    g_fps.store(fps);
    frames = 0;
    window_start = now;
    vsync_off = SettingText("gpu.vsync") == "false";  // the menu can change it while playing
    if (!g_detected.load()) {
      fast_seconds = fps > kFastFps ? fast_seconds + 1 : 0;
      if (fast_seconds >= kFastSeconds) {
        g_detected.store(true);
        REXLOG_CAT_WARN(::rex::log::gpu,
                        "twneo: the game ran at {} FPS (its speed is 60), game speed lock turned on", fps);
      }
    }
  }

  const bool on = vsync_off || g_detected.load();
  g_active.store(on);
  if (!on) {
    next = {};
    return;
  }
  if (next == Clock::time_point{}) {
    next = now + kPeriod;
    return;
  }
  if (now < next) {
    rex::platform::SleepFor(std::chrono::duration_cast<std::chrono::microseconds>(next - now));
    next += kPeriod;
  } else if (now - next < kPeriod / 4) {
    next += kPeriod;  // a little late: keep the 60 Hz cadence
  } else {
    next = now + kPeriod;  // a slow frame: start over, never rush to catch up
  }
}

}  // namespace

int TwneoGameFps() { return g_fps.load(); }
bool TwneoSpeedLockActive() { return g_active.load(); }

REX_HOOK_RAW(__imp__VdSwap) {
  PaceFrame();
  if (const GuestFunction original = OriginalVdSwap()) original(ctx, base);
}
