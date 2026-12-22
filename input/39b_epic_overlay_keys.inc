// EPIC OVERLAY KEYS (d1.21, 2026-12-22). The author (Epic, player 1 on the keyboard): player 1 can't move after starting the game,
// until he attacks twice - or opens and closes Epic's overlay (Shift+F3): "Done, and it cleared him to move". "Epic crap always
// pops up. I have hit dismiss every time." d1.20 log: while stuck the key messages reach the game's window thread, but the
// game's key handler gets none of them = the Epic overlay (EOSOVH) keeps the keyboard after its start-up pop-up. Not on Steam.
// Fix: key messages that arrive while the game's key handler sees none are handed to the game's own window procedure
// (the window class's, behind the overlay). Starts after 2 lost key-down messages in a row, stops as soon as the game gets a
// real one. The overlay opened on purpose (Shift+F3) ends it for the session - that frees the keyboard anyway.
// Only with the overlay in the process, and only if the key handler is hooked (menus/34 - else "seen" can't be told).
// Counts and states only, never which key. EPICKEYS lines.
struct EkMsg { UINT msg; WPARAM w; LPARAM l; };
static EkMsg g_EkQ[64]; static int g_EkN = 0;          // this frame's key messages (window thread = game thread)
static int g_EkSeen = 0, g_EkMine = 0;                 // key downs the game's handler got itself / handed over by us and still expected there
static bool g_EkUser = false;                          // Shift+F3 pressed
static void EpicKeysSeen() { if (g_EkMine > 0) --g_EkMine; else ++g_EkSeen; }   // from Hook_ProcKeyDown (menus/34)
static LRESULT CALLBACK EpicKeysMsgHook(int code, WPARAM w, LPARAM l)
{
    if (code == HC_ACTION && w == PM_REMOVE && l)
    {
        const MSG* m = (const MSG*)l;
        if ((m->message == WM_KEYDOWN || m->message == WM_KEYUP) && m->hwnd == g_GameHwnd)
        {
            if (m->message == WM_KEYDOWN && m->wParam == VK_F3 && (GetKeyState(VK_SHIFT) & 0x8000)) g_EkUser = true;
            if (g_EkN < 64) { g_EkQ[g_EkN].msg = m->message; g_EkQ[g_EkN].w = m->wParam; g_EkQ[g_EkN].l = m->lParam; ++g_EkN; }
        }
    }
    return CallNextHookEx(nullptr, code, w, l);
}
static void EpicKeysTick()   // main tick
{
    static int state = 0; static WNDPROC game = nullptr; static bool on = false; static int lost = 0, logs = 0; static bool down[256];
    if (state < 0) return;
    if (state == 0)
    {
        if (!g_GameHwnd) return;
        static ULONGLONG at = 0, first = 0; ULONGLONG now = GetTickCount64();
        if (!first) first = now;
        if (now - at < 1000) return;
        at = now;
        if (!GetModuleHandleW(L"EOSOVH-Win64-Shipping.dll")) { if (now - first > 120000) state = -1; return; }   // (Steam: never loaded)
        game = (WNDPROC)GetClassLongPtrW(g_GameHwnd, GCLP_WNDPROC);
        HMODULE m = nullptr;
        bool mine = game && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)game, &m) && m == (HMODULE)g_Base;
        DWORD th = GetWindowThreadProcessId(g_GameHwnd, nullptr);
        if (!mine || !g_FCtxOn || !Orig_ProcKeyDown || th != GetCurrentThreadId() || !SetWindowsHookExW(WH_GETMESSAGE, EpicKeysMsgHook, nullptr, th))
        {
            state = -1;
            CoopLog("EPICKEYS: the Epic overlay is loaded, but its key block can't be worked around here (window procedure %s, key handler %s, thread %s)", mine ? "ok" : "not the game's", g_FCtxOn && Orig_ProcKeyDown ? "ok" : "not hooked", th == GetCurrentThreadId() ? "ok" : "other");
            return;
        }
        state = 1; g_EkN = 0; g_EkSeen = 0;
        HMODULE pm = nullptr; wchar_t pn[MAX_PATH] = L"?"; LONG_PTR pr = GetWindowLongPtrW(g_GameHwnd, GWLP_WNDPROC);
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)pr, &pm) && pm) GetModuleFileNameW(pm, pn, MAX_PATH);
        const wchar_t* pb = wcsrchr(pn, L'\\');
        CoopLog("EPICKEYS: the Epic overlay is loaded - watching for key presses it keeps from the game (the window's messages go to %ls first)", pb ? pb + 1 : pn);
        return;
    }
    if (g_EkUser)
    {
        state = -1; g_EkN = 0;
        CoopLog("EPICKEYS: Epic's overlay opened with Shift+F3 - done for this session (that frees the keyboard)");
        return;
    }
    int n = g_EkN, seen = g_EkSeen; g_EkN = 0; g_EkSeen = 0; g_EkMine = 0;
    if (seen > 0)
    {
        if (on && ++logs <= 20) CoopLog("EPICKEYS: the game gets its key presses again");
        on = false; lost = 0; memset(down, 0, sizeof(down)); return;
    }
    if (!n) return;
    if (!on)
    {
        for (int i = 0; i < n; ++i) if (g_EkQ[i].msg == WM_KEYDOWN) ++lost;
        if (lost < 2) return;
        on = true;
        if (++logs <= 20) CoopLog("EPICKEYS: the Epic overlay keeps the key presses from the game (%d lost) - handing them over", lost);
    }
    EkMsg q[64]; memcpy(q, g_EkQ, sizeof(EkMsg) * n);
    for (int i = 0; i < n; ++i)
    {
        int vk = (int)(q[i].w & 0xFF); LPARAM l = q[i].l;
        if (q[i].msg == WM_KEYDOWN) { if (!down[vk]) l &= ~((LPARAM)1 << 30); down[vk] = true; ++g_EkMine; }   // the first one the game gets = a new press, not a repeat
        else { if (!down[vk]) continue; down[vk] = false; }
        CallWindowProcW(game, g_GameHwnd, q[i].msg, q[i].w, l);
    }
}
