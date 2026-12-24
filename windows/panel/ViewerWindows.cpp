#include "ViewerWindows.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <vector>

namespace tv::viewerwin {
namespace {

constexpr wchar_t kStoreRoot[] = L"Software\\TailRemote\\ViewerWindows";
constexpr wchar_t kValueRect[] = L"Rect";
constexpr wchar_t kValueMaximized[] = L"Maximized";
constexpr wchar_t kValueTopmost[] = L"Topmost";

std::wstring lowerCopy(std::wstring s) {
    for (auto& ch : s) ch = towlower(ch);
    return s;
}

std::wstring subkeyPath(const std::wstring& key) {
    return std::wstring(kStoreRoot) + L"\\" + key;
}

// Registry value names cannot be empty and must not contain backslashes; keep
// peer keys to the safe DNS/id character set.
std::wstring sanitizeKey(const std::wstring& raw) {
    std::wstring out;
    out.reserve(raw.size());
    for (wchar_t ch : raw) {
        if ((ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z') || (ch >= L'0' && ch <= L'9') ||
            ch == L'-' || ch == L'_' || ch == L'.') {
            out.push_back(ch);
        }
    }
    if (out.size() > 200) out.resize(200);
    return out;
}

struct MatchCtx {
    const std::wstring* prefix;
    std::vector<HWND>* hits;
    HWND first = nullptr;
    size_t count = 0;
};

BOOL CALLBACK enumProc(HWND hwnd, LPARAM lp) {
    auto* ctx = reinterpret_cast<MatchCtx*>(lp);
    if (!IsWindowVisible(hwnd)) return TRUE;
    int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return TRUE;
    std::wstring title(size_t(len) + 1, L'\0');
    int got = GetWindowTextW(hwnd, title.data(), len + 1);
    if (got <= 0) return TRUE;
    title.resize(size_t(got));
    auto lower = lowerCopy(title);
    if (lower.find(L"tailremote") == std::wstring::npos) return TRUE;
    if (lower.rfind(*ctx->prefix, 0) != 0) return TRUE;
    ++ctx->count;
    if (!ctx->first) ctx->first = hwnd;
    if (ctx->hits) ctx->hits->push_back(hwnd);
    return TRUE;
}

std::wstring titlePrefix(const std::wstring& peerName) {
    std::wstring needle = lowerCopy(peerName);
    while (!needle.empty() && (needle.back() == L' ' || needle.back() == L'\t')) needle.pop_back();
    return needle + L" \u00B7";
}

}  // namespace

std::wstring keyForPeer(const std::wstring& dns, const std::wstring& id) {
    auto k = sanitizeKey(dns);
    if (!k.empty()) return k;
    return sanitizeKey(id);
}

Placement load(const std::wstring& key) {
    Placement p;
    if (key.empty()) return p;
    HKEY h = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, subkeyPath(key).c_str(), 0, KEY_READ, &h) != ERROR_SUCCESS) return p;
    wchar_t buf[96]{};
    DWORD sz = sizeof(buf);
    if (RegQueryValueExW(h, kValueRect, nullptr, nullptr, reinterpret_cast<BYTE*>(buf), &sz) == ERROR_SUCCESS) {
        int x = 0, y = 0, w = 0, ht = 0;
        if (swscanf_s(buf, L"%d,%d,%d,%d", &x, &y, &w, &ht) == 4 && w > 0 && ht > 0) {
            p.has = true;
            p.x = x;
            p.y = y;
            p.w = w;
            p.h = ht;
        }
    }
    DWORD dw = 0, dwSize = sizeof(dw);
    if (RegQueryValueExW(h, kValueMaximized, nullptr, nullptr, reinterpret_cast<BYTE*>(&dw), &dwSize) == ERROR_SUCCESS)
        p.maximized = dw != 0;
    dw = 0;
    dwSize = sizeof(dw);
    if (RegQueryValueExW(h, kValueTopmost, nullptr, nullptr, reinterpret_cast<BYTE*>(&dw), &dwSize) == ERROR_SUCCESS)
        p.topmost = dw != 0;
    RegCloseKey(h);
    return p;
}

void save(const std::wstring& key, const Placement& p) {
    if (key.empty()) return;
    HKEY h = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, subkeyPath(key).c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &h, nullptr) !=
        ERROR_SUCCESS)
        return;
    if (p.has && p.w > 0 && p.h > 0) {
        wchar_t buf[96]{};
        swprintf_s(buf, L"%d,%d,%d,%d", p.x, p.y, p.w, p.h);
        RegSetValueExW(h, kValueRect, 0, REG_SZ, reinterpret_cast<const BYTE*>(buf),
                       DWORD((wcslen(buf) + 1) * sizeof(wchar_t)));
    }
    DWORD dw = p.maximized ? 1u : 0u;
    RegSetValueExW(h, kValueMaximized, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&dw), sizeof(dw));
    dw = p.topmost ? 1u : 0u;
    RegSetValueExW(h, kValueTopmost, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&dw), sizeof(dw));
    RegCloseKey(h);
}

void clear(const std::wstring& key) {
    if (key.empty()) return;
    RegDeleteTreeW(HKEY_CURRENT_USER, subkeyPath(key).c_str());
}

HWND findWindow(const std::wstring& peerName) {
    if (peerName.empty()) return nullptr;
    const std::wstring prefix = titlePrefix(peerName);
    if (prefix.empty()) return nullptr;
    MatchCtx ctx{&prefix, nullptr};
    EnumWindows(enumProc, reinterpret_cast<LPARAM>(&ctx));
    return ctx.first;
}

HWND findSingleWindow(const std::wstring& peerName) {
    if (peerName.empty()) return nullptr;
    const std::wstring prefix = titlePrefix(peerName);
    if (prefix.empty()) return nullptr;
    std::vector<HWND> hits;
    MatchCtx ctx{&prefix, &hits};
    EnumWindows(enumProc, reinterpret_cast<LPARAM>(&ctx));
    return hits.size() == 1 ? hits.front() : nullptr;
}

Placement readPlacement(HWND hwnd) {
    Placement p;
    if (!hwnd || !IsWindow(hwnd)) return p;
    WINDOWPLACEMENT wp{};
    wp.length = sizeof(wp);
    if (!GetWindowPlacement(hwnd, &wp)) return p;
    RECT r = wp.rcNormalPosition;
    int wPx = r.right - r.left;
    int hPx = r.bottom - r.top;
    if (wPx < 200 || hPx < 150) return p;
    int dpi = GetDpiForWindow(hwnd);
    if (dpi <= 0) dpi = 96;
    p.has = true;
    p.x = MulDiv(r.left, 96, dpi);
    p.y = MulDiv(r.top, 96, dpi);
    p.w = MulDiv(wPx, 96, dpi);
    p.h = MulDiv(hPx, 96, dpi);
    p.maximized = wp.showCmd == SW_SHOWMAXIMIZED;
    p.topmost = isTopmost(hwnd);
    return p;
}

bool samePlacement(const Placement& a, const Placement& b) {
    if (a.has != b.has) return false;
    if (!a.has) return a.maximized == b.maximized && a.topmost == b.topmost;
    // Allow 1 DIP of rounding drift from DPI conversion.
    auto closeEnough = [](int x, int y) { return std::abs(x - y) <= 1; };
    return closeEnough(a.x, b.x) && closeEnough(a.y, b.y) && closeEnough(a.w, b.w) && closeEnough(a.h, b.h) &&
           a.maximized == b.maximized &&
           a.topmost == b.topmost;
}

std::wstring launchArgs(const Placement& p) {
    std::wstring args;
    if (p.has && p.w > 0 && p.h > 0) {
        args += L" --window-size=" + std::to_wstring(p.w) + L"," + std::to_wstring(p.h);
        args += L" --window-position=" + std::to_wstring(p.x) + L"," + std::to_wstring(p.y);
    }
    if (p.maximized) args += L" --start-maximized";
    return args;
}

std::wstring maximizedArgs() {
    return L" --start-maximized";
}

std::wstring fullscreenArgs() {
    return L" --start-fullscreen";
}

bool isTopmost(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return false;
    return (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
}

void setTopmost(HWND hwnd, bool on) {
    if (!hwnd || !IsWindow(hwnd)) return;
    SetWindowPos(hwnd, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void applyPlacement(HWND hwnd, const Placement& p, bool forceMaximize) {
    if (!hwnd || !IsWindow(hwnd)) return;
    if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
    const bool wantMax = forceMaximize || p.maximized;
    int dpi = GetDpiForWindow(hwnd);
    if (dpi <= 0) dpi = 96;
    if (wantMax) {
        if (p.has && p.w > 0 && p.h > 0 && !IsZoomed(hwnd)) {
            SetWindowPos(hwnd, nullptr, MulDiv(p.x, dpi, 96), MulDiv(p.y, dpi, 96), MulDiv(p.w, dpi, 96),
                         MulDiv(p.h, dpi, 96), SWP_NOZORDER | SWP_NOACTIVATE);
        }
        if (!IsZoomed(hwnd)) ShowWindow(hwnd, SW_MAXIMIZE);
        return;
    }
    if (IsZoomed(hwnd)) ShowWindow(hwnd, SW_RESTORE);
    if (p.has && p.w > 0 && p.h > 0) {
        SetWindowPos(hwnd, nullptr, MulDiv(p.x, dpi, 96), MulDiv(p.y, dpi, 96), MulDiv(p.w, dpi, 96),
                     MulDiv(p.h, dpi, 96), SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void sendFullscreenToggle(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return;
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    Sleep(120);
    keybd_event(VK_F11, 0, 0, 0);
    keybd_event(VK_F11, 0, KEYEVENTF_KEYUP, 0);
}

}  // namespace tv::viewerwin
