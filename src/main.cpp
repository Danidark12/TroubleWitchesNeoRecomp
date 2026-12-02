// twneo - ReXGlue Recompiled Project

#include <cstdlib>
#include <filesystem>
#include <system_error>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <rex/app/title_app.h>

#include "generated/default/twneo_init.h"
#include "twneo_menu.h"

class TwneoApp : public rex::app::TitleApp {
 public:
  TwneoApp() : TitleApp("twneo", kPPCImageConfig) {}

 protected:
  rex::Result<void> OnInit() override {
    TwneoMenuInit(GetUI(), GetInput());
    return rex::Ok();
  }
};

// Shows the options menu as a launcher before the game loads (unless turned off in the menu),
// then starts the game.
// Work from the program's own folder, so relative paths in twneo.toml (game_root = 'game')
// point inside the portable game folder wherever it is opened from.
static void UseProgramFolder() {
  std::error_code ec;
#ifdef _WIN32
  wchar_t buf[32768];
  const DWORD n = GetModuleFileNameW(nullptr, buf, 32768);
  if (n == 0 || n >= 32768) return;
  const std::filesystem::path exe(buf);
#else
  const std::filesystem::path exe = std::filesystem::canonical("/proc/self/exe", ec);
  if (ec) return;
#endif
  std::filesystem::current_path(exe.parent_path(), ec);
}

int TwneoMain(TwneoApp& app, const rex::CLIArgList& args) {
  UseProgramFolder();
#ifdef _WIN32
  // Use the program icon (resource 1) for the game window too.
  _putenv("SDL_WINDOWS_INTRESOURCE_ICON=1");
  _putenv("SDL_WINDOWS_INTRESOURCE_ICON_SMALL=1");
#endif
  if (app.Init(args)) {
    if (TwneoLauncherWanted()) {
      TwneoShowLauncher();
      while (TwneoLauncherOpen() && app.RunFrame()) {
      }
    }
    if (!rex::app::IsShutdownRequested() && app.LaunchTitle()) {
      app.Run();
    }
  }
  return app.Shutdown();
}

REX_TITLE_APP_MAIN(TwneoApp, TwneoMain)
