// twneo - ReXGlue Recompiled Project

#include "generated/default/twneo_funcs.h"

#include <chrono>
#include <cstring>
#include <thread>

#include <rex/kernel/object/notification_broadcaster.h>
#include <rex/kernel/thread_state.h>
#include <rex/kernel/title_runtime.h>
#include <rex/ppc/hook.h>

// Fix for the title screen hanging at "PRESS START BUTTON" (the same bug Xenia has).
//
// After Start, the title state machine (sub_821FFAA0) calls XamShowSigninUI and then waits in
// two steps: first until it has seen XN_SYS_UI = 1 (the system UI opened), then until it sees
// XN_SYS_UI = 0 (the UI closed). The SDK only sends XN_SYS_SIGNINCHANGED and XN_SYS_UI = 0, so
// the game never sees the UI open and waits forever. Here the sign-in UI opens at once and
// closes half a second later, so the game's polling loop sees both states.
static u32 TwneoShowSigninUI(u32 /*user_index*/, u32 /*flags*/) {
  auto* notifier = &rex::kernel::GetCurrent().GetNotificationBroadcaster();
  notifier->BroadcastNotification(0x9, 1);  // XN_SYS_UI: open
  std::thread([notifier] {
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    notifier->BroadcastNotification(0xA, 0xF);  // XN_SYS_SIGNINCHANGED, every port
    notifier->BroadcastNotification(0x9, 0);  // XN_SYS_UI: closed
  }).detach();
  return 0;  // X_ERROR_SUCCESS
}
REX_EXPORT(__imp__XamShowSigninUI, TwneoShowSigninUI)


// Every controller port is signed in with the same local profile.
//
// The SDK signs in only port 0, but the game makes the port that pressed START the main player.
// When that is another port (a second controller, the keyboard set as Player 2, or a pad that
// Windows put in XInput slot 2), the game finds no profile there, keeps asking to "select a
// storage device" and never saves. Local co-op also wants Player 2 signed in. All ports share
// the profile of port 0, so every save goes to the same user folder.
namespace {
constexpr u64 kXuid = 0xB13EBABEBABEBABEull;  // the SDK's local profile (see user\<XUID>)
constexpr u32 kSuccess = 0;
constexpr u32 kInvalidArg = 0x80070057;
constexpr u32 kErrorInvalidParameter = 87;

u32 ResolveUser(u32 user) { return (user & 0xFF) == 0xFF ? 0 : user; }

void PutBE32(u8* p, u32 v) { p[0] = u8(v >> 24); p[1] = u8(v >> 16); p[2] = u8(v >> 8); p[3] = u8(v); }
void PutBE64(u8* p, u64 v) { PutBE32(p, u32(v >> 32)); PutBE32(p + 4, u32(v)); }

// Every profile reports "signed in to Xbox LIVE": with "signed in locally" the game stops on a
// "you must sign in to Xbox LIVE" message each time Arrange 360 Mode is chosen. Leaderboards
// then just say they are disconnected.
u32 TwneoGetSigninState(u32 user) { return ResolveUser(user) < 4 ? 2 : 0; }

u32 TwneoGetXUID(u32 user, u32 type_mask, u8* xuid) {
  if (!xuid) return kInvalidArg;
  if (ResolveUser(user) >= 4) return kInvalidArg;
  PutBE64(xuid, (type_mask & 7) ? kXuid : 0);
  return kSuccess;
}

u32 TwneoGetSigninInfo(u32 user, u32 /*flags*/, u8* info) {
  if (!info) return kInvalidArg;
  std::memset(info, 0, 40);
  const u32 u = ResolveUser(user);
  if (u >= 4) return kInvalidArg;
  PutBE64(info + 0, kXuid);
  PutBE32(info + 12, 2);  // eXUserSigninState_SignedInToLive
  char name[16] = "Player 1";
  name[7] = char('1' + u);
  std::memcpy(info + 24, name, 16);
  return kSuccess;
}

u32 TwneoCheckPrivilege(u32 user, u32 /*mask*/, u8* out) {
  if (ResolveUser(user) >= 4) return kErrorInvalidParameter;
  if (out) PutBE32(out, 0);
  return kSuccess;
}
}  // namespace

REX_EXPORT(__imp__XamUserGetSigninState, TwneoGetSigninState)
REX_EXPORT(__imp__XamUserGetXUID, TwneoGetXUID)
REX_EXPORT(__imp__XamUserGetSigninInfo, TwneoGetSigninInfo)
REX_EXPORT(__imp__XamUserCheckPrivilege, TwneoCheckPrivilege)
