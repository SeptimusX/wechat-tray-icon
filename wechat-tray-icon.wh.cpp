// ==WindhawkMod==
// @id              wechat-tray-icon
// @name            WeChat Tray Icon
// @description     Replace the WeChat system tray icon with a custom ICO file
// @version         1.1.1
// @author          Q
// @include         Weixin.exe
// @include         WeChat.exe
// @compilerOptions -lshell32 -lgdi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# WeChat Tray Icon

Replaces the WeChat system tray icon (`Weixin.exe` / `WeChat.exe`) with a custom
ICO file. Only the icon is replaced: clicking, right-clicking, hover tooltips
and the unread state logic still belong to WeChat.

## Usage

1. Create a new mod in Windhawk, paste this file and compile it, or load it as a
   local mod.
2. Set **Icon file** to the full path of the downloaded `.ico` file, for example
   `C:\Users\you\wechat-tray-icon\wc.ico`.
3. Save the settings and fully exit and restart WeChat.

A multi-resolution ICO (16, 20, 24, 32, 40, 48, 64, 128, 256) is recommended so
the icon stays sharp at different display scaling levels.

## Notes

- WeChat flashes the tray icon for unread messages by alternating
  `Shell_NotifyIconW(NIM_MODIFY)` between the real `HICON` and `hIcon = NULL`
  every ~500 ms. Those `hIcon = NULL` frames are passed through unchanged, so
  the custom icon flashes with the same rhythm as WeChat's own icon. Turn on
  **Replace empty icon frames** to always show the custom icon instead (the
  flash is then suppressed).
- Changing the icon path takes effect the next time WeChat updates its tray
  icon, or after restarting WeChat.
- An empty path restores WeChat's original tray icons. An invalid path keeps
  the previously loaded custom icon.
- This mod does not change WeChat's window icon or the icon of its executable.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- IconPath: ""
  $name: Icon file
  $description: Full path to a custom .ico file, for example C:\Users\you\wechat-tray-icon\wc.ico. Leave empty to restore WeChat's original tray icons.
- ReplaceNullIcon: 0
  $name: Replace empty icon frames
  $description: WeChat flashes its tray icon by sending a NULL icon every ~500 ms. Leave this off so the custom icon flashes too. Turn it on to always show the custom icon, which removes the flash.
*/
// ==/WindhawkModSettings==

#include <windows.h>
#include <shellapi.h>
#include <stddef.h>
#include <wchar.h>

// Windows 10 1703+; defined here as a fallback for older headers.
#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 \
    ((DPI_AWARENESS_CONTEXT)-4)
#endif

namespace {

SRWLOCK g_iconLock = SRWLOCK_INIT;
HICON g_icon = nullptr;
bool g_replaceNullIcon = false;

using Shell_NotifyIconW_t = decltype(&Shell_NotifyIconW);
Shell_NotifyIconW_t g_shellNotifyIconWOrig = nullptr;

HICON LoadTrayIcon(PCWSTR rawPath) {
    if (!rawPath) {
        return nullptr;
    }

    // Trim whitespace and surrounding quotes that are easy to pick up when
    // copying a path.
    PCWSTR begin = rawPath;
    while (*begin == L' ' || *begin == L'\t' || *begin == L'"') {
        ++begin;
    }

    PCWSTR end = begin + wcslen(begin);
    while (end > begin &&
           (end[-1] == L' ' || end[-1] == L'\t' || end[-1] == L'"')) {
        --end;
    }
    if (end == begin) {
        return nullptr;
    }

    WCHAR path[1024];
    size_t pathLen = static_cast<size_t>(end - begin);
    if (pathLen >= ARRAYSIZE(path)) {
        pathLen = ARRAYSIZE(path) - 1;
    }
    memcpy(path, begin, pathLen * sizeof(WCHAR));
    path[pathLen] = L'\0';

    WCHAR expanded[1024];
    PCWSTR finalPath = path;
    DWORD expandedLen =
        ExpandEnvironmentStringsW(path, expanded, ARRAYSIZE(expanded));
    if (expandedLen > 0 && expandedLen <= ARRAYSIZE(expanded)) {
        finalPath = expanded;
    }

    // Pick the tray's small icon size for the real system DPI. Windhawk may
    // run this code on a thread whose DPI awareness differs from the UI
    // thread's: when the mod is injected at process start, the app has not
    // set its DPI awareness yet, so metrics are virtualized to 96 DPI / 16x16.
    // LoadImageW would then pick a smaller ICO frame and the taskbar would
    // stretch it to the physical tray size, making the icon look blurry.
    // Query the metrics in an explicitly per-monitor-aware context and restore
    // the previous context afterwards.
    using SetThreadDpiAwarenessContext_t =
        DPI_AWARENESS_CONTEXT(WINAPI*)(DPI_AWARENESS_CONTEXT);
    using GetSystemMetricsForDpi_t = UINT(WINAPI*)(int, UINT);
    static SetThreadDpiAwarenessContext_t pSetThreadDpiAwarenessContext =
        reinterpret_cast<SetThreadDpiAwarenessContext_t>(GetProcAddress(
            GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext"));
    static GetSystemMetricsForDpi_t pGetSystemMetricsForDpi =
        reinterpret_cast<GetSystemMetricsForDpi_t>(GetProcAddress(
            GetModuleHandleW(L"user32.dll"), "GetSystemMetricsForDpi"));

    DPI_AWARENESS_CONTEXT oldDpiContext = nullptr;
    if (pSetThreadDpiAwarenessContext) {
        oldDpiContext = pSetThreadDpiAwarenessContext(
            DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    }

    int cx = GetSystemMetrics(SM_CXSMICON);
    int cy = GetSystemMetrics(SM_CYSMICON);
    if (pGetSystemMetricsForDpi) {
        HDC hdc = GetDC(nullptr);
        if (hdc) {
            int dpi = GetDeviceCaps(hdc, LOGPIXELSX);
            ReleaseDC(nullptr, hdc);
            if (dpi > 0) {
                cx = static_cast<int>(
                    pGetSystemMetricsForDpi(SM_CXSMICON, static_cast<UINT>(dpi)));
                cy = static_cast<int>(
                    pGetSystemMetricsForDpi(SM_CYSMICON, static_cast<UINT>(dpi)));
            }
        }
    }

    if (pSetThreadDpiAwarenessContext && oldDpiContext) {
        pSetThreadDpiAwarenessContext(oldDpiContext);
    }
    HICON icon = static_cast<HICON>(LoadImageW(
        nullptr, finalPath, IMAGE_ICON, cx, cy, LR_LOADFROMFILE | LR_DEFAULTCOLOR));
    if (!icon) {
        Wh_Log(L"Failed to load icon '%s' (error %lu)", finalPath, GetLastError());
        return nullptr;
    }

    Wh_Log(L"Loaded tray icon '%s' at %dx%d", finalPath, cx, cy);
    return icon;
}

void ApplySettings() {
    PCWSTR rawPath = Wh_GetStringSetting(L"IconPath");
    const bool hasPath = rawPath && rawPath[0];
    const bool replaceNullIcon = Wh_GetIntSetting(L"ReplaceNullIcon") != 0;
    HICON newIcon = hasPath ? LoadTrayIcon(rawPath) : nullptr;

    HICON oldIcon = nullptr;
    AcquireSRWLockExclusive(&g_iconLock);
    g_replaceNullIcon = replaceNullIcon;
    // A failed load keeps the previously working icon. An empty path disables
    // the replacement so WeChat's own icons are passed through again.
    if (newIcon || !hasPath) {
        if (g_icon != newIcon) {
            oldIcon = g_icon;
            g_icon = newIcon;
        }
    }
    ReleaseSRWLockExclusive(&g_iconLock);

    if (oldIcon) {
        DestroyIcon(oldIcon);
    }
    if (hasPath && !newIcon) {
        Wh_Log(L"Icon could not be loaded; keeping the previous icon");
    }

    Wh_FreeStringSetting(rawPath);
}

BOOL WINAPI Shell_NotifyIconW_hook(DWORD dwMessage,
                                   PNOTIFYICONDATAW lpData) {
    if (!lpData ||
        (dwMessage != NIM_ADD && dwMessage != NIM_MODIFY) ||
        !(lpData->uFlags & NIF_ICON) ||
        lpData->cbSize <
            offsetof(NOTIFYICONDATAW, hIcon) + sizeof(HICON) ||
        lpData->cbSize > sizeof(NOTIFYICONDATAW)) {
        return g_shellNotifyIconWOrig(dwMessage, lpData);
    }

    BOOL result;
    AcquireSRWLockShared(&g_iconLock);
    // WeChat (observed on 4.2.1.52) flashes the tray icon for unread messages
    // by alternating Shell_NotifyIconW(NIM_MODIFY) between the real icon and a
    // NULL icon every ~500 ms. The NULL hIcon is the "icon hidden" half of
    // that flash, so pass it through unchanged unless the user explicitly asks
    // for it to be replaced.
    const bool isEmptyFlashFrame =
        lpData->hIcon == nullptr && !g_replaceNullIcon;
    if (g_icon && !isEmptyFlashFrame) {
        // Work on a copy so the caller's structure is never modified.
        NOTIFYICONDATAW nid = {};
        memcpy(&nid, lpData, lpData->cbSize);
        nid.hIcon = g_icon;
        result = g_shellNotifyIconWOrig(dwMessage, &nid);
    } else {
        result = g_shellNotifyIconWOrig(dwMessage, lpData);
    }
    ReleaseSRWLockShared(&g_iconLock);
    return result;
}

}  // namespace

BOOL Wh_ModInit() {
    ApplySettings();

    if (!Wh_SetFunctionHook(reinterpret_cast<void*>(Shell_NotifyIconW),
                            reinterpret_cast<void*>(Shell_NotifyIconW_hook),
                            reinterpret_cast<void**>(&g_shellNotifyIconWOrig))) {
        Wh_Log(L"Wh_SetFunctionHook(Shell_NotifyIconW) failed");
        HICON icon = nullptr;
        AcquireSRWLockExclusive(&g_iconLock);
        icon = g_icon;
        g_icon = nullptr;
        ReleaseSRWLockExclusive(&g_iconLock);
        if (icon) {
            DestroyIcon(icon);
        }
        return FALSE;
    }

    return TRUE;
}

void Wh_ModSettingsChanged() {
    ApplySettings();
}

void Wh_ModUninit() {
    HICON icon = nullptr;
    AcquireSRWLockExclusive(&g_iconLock);
    icon = g_icon;
    g_icon = nullptr;
    ReleaseSRWLockExclusive(&g_iconLock);
    if (icon) {
        DestroyIcon(icon);
    }
}
