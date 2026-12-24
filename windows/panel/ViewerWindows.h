#pragma once
#include <windows.h>
#include <string>
#include <vector>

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

// All visible TailRemote viewer windows whose title starts with a known name.
// findWindow returns the first match; findSingleWindow returns nullptr when
// there is no match or more than one window (ambiguous, e.g. "open all displays").
// peerName is the panel's peer display name; alias is the remote host's own
// reported name (e.g. peer "kuozui-kn-ems" reports host name "EMS-KN").
HWND findWindow(const std::wstring& peerName, const std::wstring& alias = {});
HWND findSingleWindow(const std::wstring& peerName, const std::wstring& alias = {});

// Title prefix observed for a peer (remote host name), stored beside placement.
std::wstring titleAlias(const std::wstring& key);
void setTitleAlias(const std::wstring& key, const std::wstring& alias);

std::vector<HWND> tailRemoteWindowSnapshot();
std::wstring windowTitle(HWND hwnd);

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
