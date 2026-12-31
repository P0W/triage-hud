#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>

static HGLOBAL unicode_text(const uint8_t *text, uint64_t len) {
    if (len > INT_MAX || (len && (!text || memchr(text, 0, (size_t)len)))) return NULL;
    // UTF-8 never needs more UTF-16 code units than its byte length.
    HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, ((size_t)len + 1) * sizeof(WCHAR));
    if (!data) return NULL;
    WCHAR *wide = GlobalLock(data);
    if (!wide) {
        GlobalFree(data);
        return NULL;
    }
    BOOL ok = !len || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        (const char *)text, (int)len, wide, (int)len) > 0;
    GlobalUnlock(data);
    if (!ok) {
        GlobalFree(data);
        return NULL;
    }
    return data;
}

// The Engine has already normalized the URL and checked the citation host.
uint32_t hud_open_url(const uint8_t *url, uint64_t len) {
    if (!url || len <= 8 || memcmp(url, "https://", 8)) return 0;
    HGLOBAL data = unicode_text(url, len);
    if (!data) return 0;
    WCHAR *wide = GlobalLock(data);
    BOOL opened = FALSE;
    if (wide) {
        HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        if (SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE) {
            SHELLEXECUTEINFOW info = {0};
            info.cbSize = sizeof(info);
            info.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
            info.lpVerb = L"open";
            info.lpFile = wide;
            info.nShow = SW_SHOWNORMAL;
            opened = ShellExecuteExW(&info);
            if (SUCCEEDED(hr)) CoUninitialize();
        }
        GlobalUnlock(data);
    }
    GlobalFree(data);
    return opened != FALSE;
}

uint32_t hud_copy_text(const uint8_t *text, uint64_t len) {
    HGLOBAL data = unicode_text(text, len);
    if (!data) return 0;
    // Engine commands can arrive with no visible HUD. EmptyClipboard needs an owner.
    HWND owner = CreateWindowExW(0, L"STATIC", NULL, 0, 0, 0, 0, 0, HWND_MESSAGE,
                                 NULL, GetModuleHandleW(NULL), NULL);
    BOOL copied = FALSE;
    if (owner && OpenClipboard(owner)) {
        copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, data) != NULL;
        CloseClipboard();
    }
    if (owner) DestroyWindow(owner);
    if (!copied) GlobalFree(data);
    return copied != FALSE;
}
