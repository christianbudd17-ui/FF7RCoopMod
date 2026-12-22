// CLASSIC DIFFICULTY WARNING (d1.25, 2026-12-22). In Classic the game plays the leader itself while player 1 does nothing, and the
// player controller's update (Hook_Tick) isn't called meanwhile: players 2 / 3 can attack but not move, and the mod's keys do
// nothing. The author: "I don't want to fix this. I don't think that classic mode is a good way to play the multiplayer mod" /
// "Maybe we can have a warning pop up if the game detects it is set to classic?"
// Asks the game's own static function IsClassic (no parameters, returns bool; by reflection - no address) every 2 s while player 2
// or 3 is in and shows a message: when it is first seen, after a change back to Classic, and again every 10 minutes.
static void ClassicWarnTick()   // main tick
{
    static int st = 0, ret = -1; static void* fn = nullptr; static int oIdx = -1, oSer = 0;
    static ULONGLONG at = 0, showFrom = 0, lastShow = 0; static bool classic = false;
    ULONGLONG now = GetTickCount64();
    if (showFrom)
    {   // two lines after each other, 6 s each (a notice fades after 4 s - put up again each frame until then)
        ULONGLONG e = now - showFrom;
        if (e < 5000) HudNotice(L"Classic difficulty isn't supported in co-op");
        else if (e < 10000) HudNotice(L"Players 2 / 3 may not be able to move - use Easy, Normal or Hard");
        else showFrom = 0;
    }
    if (st < 0 || now - at < 2000 || g_GamePaused || g_TalkScene || g_InCutscene) return;
    at = now;
    if (!g_Player->joined && !g_P3Human) return;
    if (st == 0)
    {
        st = -1;
        fn = FindObj("IsClassic", "Function");
        void* owner = fn && Readable(fn, 0x28) ? *(void**)((unsigned char*)fn + 0x20) : nullptr;   // the function's class
        char cn[96] = "?", dn[112];
        if (owner && Readable(owner, 0x40)) NameOf(owner, cn, sizeof(cn));
        snprintf(dn, sizeof(dn), "Default__%s", cn);
        void* obj = owner ? FindObj(dn, cn) : nullptr;
        ret = fn ? ParamOff(fn, "ReturnValue") : -1;
        if (obj && ret == 0 && ParmsSize(fn) <= 8 && MakeWeak(obj, &oIdx, &oSer)) st = 1;
        CoopLog("CLASSIC: the game's difficulty check %s (%s)", st == 1 ? "found" : "NOT found - no Classic warning", cn);
        if (st < 0) return;
    }
    void* obj = ResolveWeak(oIdx, oSer);
    if (!obj) { st = -1; return; }
    alignas(16) unsigned char b[32] = {};
    Orig_ProcessEvent(obj, fn, b);
    bool c = b[ret] != 0;
    if (c != classic) { classic = c; lastShow = 0; CoopLog("CLASSIC: the game is %s Classic difficulty", c ? "set to" : "no longer set to"); }
    if (classic && (!lastShow || now - lastShow > 600000)) { lastShow = showFrom = now; CoopLog("CLASSIC: warning shown"); }
}
