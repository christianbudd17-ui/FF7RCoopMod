// THE WINDOWS' PICTURE LIKE PLAYER 1'S (d1.14 / d1.15 / d1.18, 2026-12-21). The shadows are in pip_hud/30e.
//
// 1. DARK PARTS (gamma). The window's picture gets one brightening step (power 1/2.2) too many when it's drawn; PipDraw undoes it
//    by drawing it twice (picture x picture = power 2, not 2.2), which leaves power 2 / 2.2 = 0.909: dark parts too light.
//    Measured on a screenshot (Cloud's trousers, player 1's half -> the window): 8,23,57 -> 11,27,64 = exactly that. Undone in
//    the capture's own color settings (shadows / midtones / highlights gamma, so the level's ColorGamma stays the level's).
//    [PictureInPicture] WindowMatchPlayer1=1 (default). (d1.14 also copied player 1's camera's picture settings - the game's
//    camera has none, so that did nothing and is gone.)
// 2. MODELS. With [PlayerN] WindowHighRes=1 and that window showing, the party's models are held at their most detailed version
//    (SkinnedMeshComponent.ForcedLodModel = 1 = LOD 0; 0 = automatic). Only where the game left it automatic, and put
//    back to automatic afterwards. MODELS lines.

static void WindowMatchTick()   // from Hook_UpdateCamera, after everything else (before the windows are drawn)
{
    if (!g_Cfg.pipMatch || g_PpS.state != 1 || !AnyWindowShowing() || GetCurrentThreadId() != g_GameThreadId) return;
    static int state = 0; static struct { int f, b; unsigned char m; } o[3];
    if (state == 0)
    {
        static const char* const nm[3] = {"ColorGammaShadows", "ColorGammaMidtones", "ColorGammaHighlights"};
        void* st = FindObj("PostProcessSettings", "ScriptStruct");
        state = st ? 1 : -1;
        for (int i = 0; i < 3 && state > 0; ++i)
        {
            char bn[64]; snprintf(bn, sizeof(bn), "bOverride_%s", nm[i]);
            o[i].f = PropOff(st, nm[i]);
            if (o[i].f < 0x10 || o[i].f + 16 > 0x5E0 || !PpBool(st, bn, &o[i].b, &o[i].m)) state = -1;
        }
        CoopLog("MATCH: the windows' dark parts %s", state > 0 ? "corrected to player 1's" : "NOT corrected (the settings weren't found)");
    }
    if (state < 0) return;
    static const float g[4] = {1.f, 1.f, 1.f, 2.f / 2.2f};
    PlayerSlot* const slots[2] = {&g_Player2Slot, &g_Player3Slot};
    for (PlayerSlot* sl : slots)
    {
        void* actor = sl->pipVisible ? ResolveWeak(sl->pipActIdx, sl->pipActSer) : nullptr;
        unsigned char* c = actor ? (unsigned char*)PipComponent(actor) : nullptr;
        if (!c || !Readable(c + g_PpS.pp, 0x5E0)) continue;
        unsigned char* s = c + g_PpS.pp;
        for (int i = 0; i < 3; ++i) { memcpy(s + o[i].f, g, 16); s[o[i].b] |= o[i].m; }
    }
}

// ---- the party's models at full detail while a high-res window shows
static void ModelLodWalk(void* comp, bool full, int depth, int* seen, int* changed)
{
    if (!comp || depth > 3 || *seen > 60 || !Readable(comp, 0x40)) return;
    ++*seen;
    void* cls = *(void**)((unsigned char*)comp + 0x10);
    static struct { void* cls; int lod, kids; } cache[32]; static int nc = 0;
    int lod = -1, kids = -1; bool hit = false;
    for (int i = 0; i < nc; ++i) if (cache[i].cls == cls) { lod = cache[i].lod; kids = cache[i].kids; hit = true; break; }
    if (!hit) { lod = PropOff(cls, "ForcedLodModel"); kids = PropOff(cls, "AttachChildren"); if (nc < 32) { cache[nc].cls = cls; cache[nc].lod = lod; cache[nc].kids = kids; ++nc; } }
    if (lod > 0 && Readable((unsigned char*)comp + lod, 4))
    {
        int& v = *(int*)((unsigned char*)comp + lod);
        if (full && v == 0) { v = 1; ++*changed; }
        else if (!full && v == 1) { v = 0; ++*changed; }
    }
    if (kids > 0 && Readable((unsigned char*)comp + kids, 16))
    {
        HcTArray a = *(HcTArray*)((unsigned char*)comp + kids);
        if (a.num > 0 && a.num <= 64 && Readable(a.data, (size_t)a.num * 8))
            for (int i = 0; i < a.num; ++i) ModelLodWalk(((void**)a.data)[i], full, depth + 1, seen, changed);
    }
}
static void WindowModelTick()   // from the main tick, once a second
{
    static ULONGLONG at = 0; static bool wasOn = false; static int logs = 0;
    bool on = false;
    PlayerSlot* const slots[2] = {&g_Player2Slot, &g_Player3Slot};
    for (PlayerSlot* sl : slots) if (sl->pipVisible && sl->cfg && sl->cfg->winHighRes) on = true;
    if (!on && !wasOn) return;
    ULONGLONG now = GetTickCount64();
    if (on == wasOn && now - at < 1000) return;
    at = now;
    int seen = 0, changed = 0;
    for (int i = 0; GetPartyMember && i < 3; ++i)
    {
        void* ch = GetPartyMember(i);
        if (!ch || !Readable(ch, 0x40)) continue;
        static void* lastCls = nullptr; static int mesh = -1;
        void* cls = *(void**)((unsigned char*)ch + 0x10);
        if (cls != lastCls) { lastCls = cls; mesh = PropOff(cls, "Mesh"); }
        if (mesh > 0 && Readable((unsigned char*)ch + mesh, 8)) ModelLodWalk(*(void**)((unsigned char*)ch + mesh), on, 0, &seen, &changed);
    }
    if (on != wasOn || (changed && logs < 20))
    { ++logs; CoopLog("MODELS: the party's models %s - %d part(s) looked at, %d changed", on ? "at full detail (high-res window showing)" : "back to automatic", seen, changed); }
    wasOn = on;
}
