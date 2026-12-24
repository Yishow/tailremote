#pragma once
#include <windows.h>
#include <string>

// Remembered TailRemote viewer window placement per peer, plus helpers to
// locate and control the Chromium --app= viewer window.
namespace tv::viewerwin {

struct Placement {
    bool has = false;
    bool maximized = false;
    bool topmost = false;
    // Window rectangle in DIPs (the unit Chromium's --window-size/--window-position use).
    int x = 0, y = 0, w = 0, h = 0;
};

// Stable registry key for a peer: Tailscale DNS name, falling back to node id.
std::wstring keyForPeer(const std::wstring& dns, const std::wstring& id);

Placement load(const std::wstring& key);
void save(const std::wstring& key, const Placement& p);
void clear(const std::wstring& key);

// All visible TailRemote viewer windows whose title starts with "<peerName> · ".
// findWindow returns the first match; findSingleWindow returns nullptr when
// there is no match or more than one window (ambiguous, e.g. "open all displays").
HWND findWindow(const std::wstring& peerName);
HWND findSingleWindow(const std::wstring& peerName);

Placement readPlacement(HWND hwnd);
bool samePlacement(const Placement& a, const Placement& b);

// Chromium command-line fragments appended after --app=<url>.
std::wstring launchArgs(const Placement& p);
std::wstring maximizedArgs();
std::wstring fullscreenArgs();

bool isTopmost(HWND hwnd);
void setTopmost(HWND hwnd, bool on);

// Resize/move the viewer window itself (Windows browsers ignore Chromium's
// --window-size/--window-position when another browser process is already running).
void applyPlacement(HWND hwnd, const Placement& p, bool forceMaximize);
// Toggle browser full screen (F11) on the given foregrounded window.
void sendFullscreenToggle(HWND hwnd);

}  // namespace tv::viewerwin
