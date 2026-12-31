/* Thread-safe wake of the ui shell's blocking poll (ui-internal symbols). */
#include <stdint.h>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>
void blood_win_wake_ui(void);
void hud_wake_ui(void) { blood_win_wake_ui(); }

/* Blood pumps all HWNDs on the UI thread. Keep one invisible top-level window for
 * the lifetime of the tray, including when the Panel and Orb are both hidden. */
enum { HUD_OPEN = 1, HUD_CHECK, HUD_PAUSE, HUD_SETTINGS, HUD_QUIT, HUD_TOGGLE };
#define HUD_NOTIFY (WM_APP + 10)
#define HUD_HOTKEY (WM_APP + 11)
static const wchar_t tray_class[] = L"TriageHudNotification";
static NOTIFYICONDATAW icon;
static UINT taskbar_created;
static UINT shortcut_id, shortcut_mods, shortcut_key;
static UINT events[16], first, count;
static BOOL paused;
static SRWLOCK tray_lock = SRWLOCK_INIT;
static WCHAR pending_tip[128];
static BOOL pending_pause;

static void queue_event(UINT event) {
    if (!event) return;
    if (count == ARRAYSIZE(events)) {
        MessageBeep(MB_ICONWARNING);
        return;
    }
    events[(first + count++) % ARRAYSIZE(events)] = event;
    blood_win_wake_ui();
}

static BOOL add_icon(void) {
    if (!Shell_NotifyIconW(NIM_ADD, &icon)) return FALSE;
    icon.uVersion = NOTIFYICON_VERSION_4;
    if (Shell_NotifyIconW(NIM_SETVERSION, &icon)) return TRUE;
    Shell_NotifyIconW(NIM_DELETE, &icon);
    return FALSE;
}

static void tray_menu(HWND window, POINT at) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, HUD_OPEN, L"Open Triage HUD");
    AppendMenuW(menu, MF_STRING, HUD_CHECK, L"Check now");
    AppendMenuW(menu, MF_STRING, HUD_PAUSE, paused ? L"Resume monitoring" : L"Pause monitoring");
    AppendMenuW(menu, MF_STRING, HUD_SETTINGS, L"Settings and audit log...");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, HUD_QUIT, L"Quit Triage HUD");
    SetMenuDefaultItem(menu, HUD_OPEN, FALSE);
    SetForegroundWindow(window);
    UINT choice = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y, window, NULL);
    DestroyMenu(menu);
    PostMessageW(window, WM_NULL, 0, 0);
    queue_event(choice);
}

static LRESULT CALLBACK tray_proc(HWND window, UINT msg, WPARAM w, LPARAM l) {
    if (msg == HUD_NOTIFY) {
        switch (LOWORD(l)) {
            case NIN_SELECT:
            case NIN_KEYSELECT: queue_event(HUD_OPEN); break;
            case WM_CONTEXTMENU: {
                POINT at = { (short)LOWORD(w), (short)HIWORD(w) };
                tray_menu(window, at);
                break;
            }
        }
        return 0;
    }
    if (msg == HUD_HOTKEY) {
        if (shortcut_id && shortcut_mods == w && shortcut_key == (UINT)l) return TRUE;
        UINT id = shortcut_id == 1 ? 2 : 1;
        if (!RegisterHotKey(window, id, (UINT)w | MOD_NOREPEAT, (UINT)l)) return FALSE;
        if (shortcut_id) UnregisterHotKey(window, shortcut_id);
        shortcut_id = id;
        shortcut_mods = (UINT)w;
        shortcut_key = (UINT)l;
        return TRUE;
    }
    if (msg == WM_HOTKEY && w == shortcut_id) {
        queue_event(HUD_TOGGLE);
        return 0;
    }
    if (taskbar_created && msg == taskbar_created) {
        if (!add_icon()) MessageBeep(MB_ICONWARNING);
        return 0;
    }
    if (msg == WM_CLOSE) {
        queue_event(HUD_QUIT);
        return 0;
    }
    return DefWindowProcW(window, msg, w, l);
}

void hud_tray_stop(void) {
    if (icon.hWnd) {
        if (shortcut_id) UnregisterHotKey(icon.hWnd, shortcut_id);
        Shell_NotifyIconW(NIM_DELETE, &icon);
        DestroyWindow(icon.hWnd);
        icon.hWnd = NULL;
    }
    UnregisterClassW(tray_class, GetModuleHandleW(NULL));
}

uint32_t hud_tray_start(void) {
    WNDCLASSW wc = {0};
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpfnWndProc = tray_proc;
    wc.lpszClassName = tray_class;
    if (!RegisterClassW(&wc)) return 0;
    taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    icon.cbSize = sizeof(icon);
    icon.hWnd = CreateWindowExW(WS_EX_TOOLWINDOW, tray_class, L"Triage HUD", WS_POPUP,
                                0, 0, 0, 0, NULL, NULL, wc.hInstance, NULL);
    icon.uID = 1;
    icon.uCallbackMessage = HUD_NOTIFY;
    icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    icon.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1));
    if (!icon.hIcon) icon.hIcon = LoadIconW(NULL, MAKEINTRESOURCEW(32512));
    lstrcpyW(icon.szTip, L"Triage HUD");
    if (icon.hWnd && add_icon()) return 1;
    hud_tray_stop();
    return 0;
}

/* The Engine owns settings. Register on the tray's thread, with a bounded wait. */
uint32_t hud_tray_hotkey(uint32_t mods, uint32_t key) {
    if (!icon.hWnd) return 1; /* Headless render */
    DWORD_PTR ok = 0;
    return SendMessageTimeoutW(icon.hWnd, HUD_HOTKEY, mods, key, SMTO_ABORTIFHUNG | SMTO_BLOCK, 3000, &ok) && ok;
}

void hud_tray_set(const uint8_t *text, uint64_t len, uint32_t pause) {
    AcquireSRWLockExclusive(&tray_lock);
    int n = MultiByteToWideChar(CP_UTF8, 0, (const char *)text, (int)len, pending_tip, ARRAYSIZE(pending_tip) - 1);
    pending_tip[n] = 0;
    pending_pause = pause != 0;
    ReleaseSRWLockExclusive(&tray_lock);
}

uint32_t hud_tray_next(void) {
    if (!icon.hWnd) return 0;
    AcquireSRWLockShared(&tray_lock);
    paused = pending_pause;
    const WCHAR *tip = paused ? L"Triage HUD - Monitoring paused" : pending_tip;
    BOOL changed = *tip && wcscmp(icon.szTip, tip) != 0;
    if (changed) lstrcpynW(icon.szTip, tip, ARRAYSIZE(icon.szTip));
    ReleaseSRWLockShared(&tray_lock);
    if (changed && !Shell_NotifyIconW(NIM_MODIFY, &icon)) icon.szTip[0] = 0;
    if (!count) return 0;
    UINT event = events[first];
    first = (first + 1) % ARRAYSIZE(events);
    count--;
    return event;
}

uint32_t hud_presentation(void) {
    QUERY_USER_NOTIFICATION_STATE state;
    if (FAILED(SHQueryUserNotificationState(&state))) return 0;
    if (state == QUNS_QUIET_TIME) return 2;
    return state == QUNS_BUSY || state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE;
}

void hud_alert(const uint8_t *message, uint64_t len) {
    WCHAR text[1024];
    int n = MultiByteToWideChar(CP_UTF8, 0, (const char *)message, (int)len, text, ARRAYSIZE(text) - 1);
    text[n] = 0;
    MessageBoxW(NULL, n ? text : L"Triage HUD could not start.", L"Triage HUD", MB_OK | MB_ICONERROR);
}
#elif defined(__linux__)
void blood_linux_wake_ui(void);
void hud_wake_ui(void) { blood_linux_wake_ui(); }
#else
void hud_wake_ui(void) {}
#endif

#if !defined(_WIN32)
uint32_t hud_tray_start(void) { return 0; }
void hud_tray_stop(void) {}
void hud_tray_set(const uint8_t *text, uint64_t len, uint32_t paused) { (void)text; (void)len; (void)paused; }
uint32_t hud_tray_next(void) { return 0; }
uint32_t hud_tray_hotkey(uint32_t mods, uint32_t key) { (void)mods; (void)key; return 0; }
uint32_t hud_presentation(void) { return 0; }
void hud_alert(const uint8_t *message, uint64_t len) { (void)message; (void)len; }
#endif

/* The pointer in physical screen pixels, for placing the Panel beside it: ui only reports the
 * display under the pointer. Returns 0 where it cannot be asked (Wayland without X, macOS). */
#if defined(_WIN32)
uint64_t hud_pointer(int32_t *xy, uint64_t cap) {
    POINT pt;
    if (cap < 2u || !GetCursorPos(&pt)) return 0u;
    xy[0] = (int32_t)pt.x;
    xy[1] = (int32_t)pt.y;
    return 1u;
}
#elif defined(__linux__) && __has_include(<xcb/xcb.h>)
#include <stdlib.h>
#include <xcb/xcb.h>
static const char hud_deplib_xcb[] __attribute__((used, section(".blood.deplibs"), aligned(1))) = "xcb";

uint64_t hud_pointer(int32_t *xy, uint64_t cap) {
    int screen = 0;
    uint64_t found = 0u;
    xcb_connection_t *c = xcb_connect(NULL, &screen);
    if (cap >= 2u && !xcb_connection_has_error(c)) {
        xcb_screen_iterator_t it = xcb_setup_roots_iterator(xcb_get_setup(c));
        for (; screen > 0 && it.rem > 1; screen--) xcb_screen_next(&it);
        xcb_query_pointer_reply_t *reply = xcb_query_pointer_reply(c, xcb_query_pointer(c, it.data->root), NULL);
        if (reply) {
            xy[0] = reply->root_x;
            xy[1] = reply->root_y;
            found = 1u;
            free(reply);
        }
    }
    xcb_disconnect(c);
    return found;
}
#else
uint64_t hud_pointer(int32_t *xy, uint64_t cap) { (void)xy; (void)cap; return 0u; }
#endif
