// =================================================================================
// FIELD PICKUP (2026-12-13) - players 2 / 3 open treasure chests and pick up materia orbs themselves
// =================================================================================
// [General] FieldPickup=1 (default). Outside battle, player 2 / 3 walks up to an unopened chest or a materia orb and presses
// Y / Triangle: THEIR character does the game's own opening action; the leader never changes, the camera never moves and
// player 1 keeps moving (the author 2026-12-13: "Especially in the field we can't have the camera jumping"). Chests and orbs
// ONLY - doors, ladders, levers, NPCs and story triggers stay player 1's ("Ladders/doors mean going to new areas and new game
// loading takes place"). Each of them gets the game's own field reticle on their chest / orb, in their own window, in their
// color, with "Interact" and their own controller's button (input/40c). Loot goes to the one shared inventory.
// Built from chests research 1 - 25 (the log-only research module seats/13c is gone; RE notes: the project's
// FF7R_P2_P3_Chests_Plan.md). Steam + Epic (pickup 18): the code addresses below are the same in both exes, the field manager
// global goes through A(); the code is checked byte for byte first (PuCodeCheck).
//
// How it works (exe RE, Steam):
//  - Their own target: the game's field action candidate list (field manager global 0x57E99D0 -> +0x158 = the field action
//    manager "fam"; list fam+0xBC50, next +8; target name +0x24 (FName), position +0x3C) - the nearest name holding
//    "Treasure" / "tresure" / "Materia" within 2.5 m (height 1.5 m), skipping ones already done (the game's 0xFCBFC0(name)).
//  - The press: DoFieldAction 0x11456D0(executor = manager+0x138, &name, &name, zeros) - the game queues "acgCmn_OpenTreasure".
//    Its node asks GetLeader at 0xE170C3 who performs -> answered with their character (passes/07 Hook_GetLeader ->
//    PickupPerformerAsk); the action's leader reset at 0xFF66E0 gets the same answer once (so player 1's character isn't
//    taken over), and the action's field exclusion (0x113ED90 from 0xFB6786) is skipped (player 1 keeps the field controls).
//  - The reticle: made the game's way 0x1429770(reticle manager = (0x13ACA90())+0x78, world, TARGET NAME, &position, state,
//    type 0 Triangle) - the name gives it the "Interact" text. State 3 = far ring (up to 8 m), 1 = close look (2.5 m).
//    The game places every field reticle in 0x142B500(out, pc, widget, world) with player 1's camera: its 3 calls are
//    pointed at a small jump next to the game's code -> Hook_PuPlace, which gives theirs the point that lands on their window
//    (EsMapWorld, as the battle bars) and collapses it outside their window. Only the reticle's blue parts take their color.
// Gates: joined, not paused / talking scene (= the game took the field controls - also while player 1 opens something) /
// battle / cutscene / scripted shot; one pickup at a time (3 s).

static bool g_PuBattle = false;   // once a frame (FieldPickupTick)
static bool EsMapWorld(int pn, const float* world, float out[3]);   // pip_hud/36f
static void IconReticleSet(int pn);   // input/40c
static void IconReticleMade(int pn);  // input/40c
static void EsSetVis(void* w, unsigned char v);   // pip_hud/36f
static bool PopWinShowing(int pn, void** ch);     // pip_hud/36e
static int PropOff(void* cls, const char* name);  // pip_hud/30
static void* MonAllocNear(uintptr_t nearAddr);    // pip_hud/31b

static constexpr uintptr_t RVA_PU_FIELD_MGR = 0x57E99D0;        // Steam: the field manager global
static constexpr uintptr_t RVA_PU_DO_FIELD_ACTION = 0x11456D0;  // DoFieldAction(executor, &name, &name, a10)
static constexpr uintptr_t RVA_PU_TARGET_DONE = 0xFCBFC0;       // bool(name by value): true = already opened / taken
static constexpr uintptr_t RVA_PU_PERFORMER_ASK = 0xE170C3;     // the opening action's "who performs" GetLeader call
static constexpr uintptr_t RVA_PU_LEADER_RESET_ASK = 0xFF66E0;  // the action's leader reset GetLeader call
static constexpr uintptr_t RVA_PU_SET_EXCLUSION = 0x113ED90, RVA_PU_ACTION_EXCL_RET = 0xFB678B;
static constexpr uintptr_t RVA_PU_RETICLE_MAKE = 0x1429770, RVA_PU_RETICLE_PLACE = 0x142B500, RVA_PU_MENU_SYSTEM = 0x13ACA90;
static constexpr uintptr_t RVA_PU_PLACE_CALLS[3] = {0x1429C88, 0x142A11E, 0x142B92A};

// pickup 18: Epic too - the code addresses are the same in both builds (core/02 A(): only data differs; the field manager
// global is in the Steam -> Epic table, 0x57E99D0 -> 0x57E0950); the press / place / make code is checked byte for byte first
static int g_PuCodeOk = 0;   // 0 not checked, 1 ok, -1 not this game version
static bool PuCodeCheck()
{
    if (g_PuCodeOk) return g_PuCodeOk > 0;
    struct Chk { uintptr_t rva; unsigned char b[10]; } const k[] = {
        {RVA_PU_RETICLE_PLACE, {0x4C, 0x8B, 0xDC, 0x53, 0x55, 0x56, 0x48, 0x83, 0xEC, 0x60}},
        {RVA_PU_RETICLE_MAKE,  {0x4C, 0x8B, 0xDC, 0x55, 0x41, 0x56, 0x48, 0x8D, 0x6C, 0x24}},
        {RVA_PU_SET_EXCLUSION, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10}},
        {RVA_PU_DO_FIELD_ACTION, {0x4C, 0x89, 0x4C, 0x24, 0x20, 0x4C, 0x89, 0x44, 0x24, 0x18}},
    };
    g_PuCodeOk = 1;
    for (const Chk& c : k) if (!Readable((void*)(g_Base + c.rva), 10) || memcmp((void*)(g_Base + c.rva), c.b, 10)) { g_PuCodeOk = -1; CoopLog("PICKUP: the game's code at RVA 0x%llX isn't what this mod expects - chest / orb pickup stays off", (unsigned long long)c.rva); break; }
    return g_PuCodeOk > 0;
}
static bool PuOn() { return g_Cfg.fieldPickup && (g_GameBuild == 1 || g_GameBuild == 2) && PuCodeCheck(); }
static unsigned char* PuFam()
{
    unsigned char* g = *(unsigned char**)(g_Base + A(RVA_PU_FIELD_MGR));
    unsigned char* fam = (g && Readable(g + 0x158, 8)) ? *(unsigned char**)(g + 0x158) : nullptr;
    return (fam && Readable(fam + 0xBC50, 8)) ? fam : nullptr;
}
static void PuName(const void* fname, char* out, size_t n)
{
    out[0] = 0;
    if (!fname || !Readable(fname, 8)) return;
    FStringRaw s{};
    ((FNameToString_t)(g_Base + RVA_FNAME_TOSTRING))((void*)fname, &s);
    if (s.data)
    {
        WideCharToMultiByte(CP_UTF8, 0, s.data, -1, out, (int)n, nullptr, nullptr);
        ((void (*)(void*))(g_Base + 0x16C0370))(s.data);   // FMemory::Free (as NameOf)
    }
}
static bool PuHas(const char* s, const char* w) { size_t L = strlen(w); for (; *s; ++s) if (!_strnicmp(s, w, L)) return true; return false; }
// the nearest unopened chest / orb to `who` within maxD metres (height 1.5 m); out: its name (8 bytes), position, readable name
static unsigned char* PuPick(unsigned char* fam, void* who, uint64_t* nameOut, float posOut[3], char* nm, size_t nmLen, float maxD, float* distOut)
{
    float wp[3]; if (!who || !CharLoc(who, wp)) return nullptr;
    unsigned char* best = nullptr; float bestD = 1e9f; int seen = 0;
    for (unsigned char* e = *(unsigned char**)(fam + 0xBC50); e && seen < 300 && Readable(e, 0xB0); e = *(unsigned char**)(e + 8), ++seen)
    {
        if (!*(uint32_t*)(e + 0x24) || *(uint32_t*)(e + 0x24) >= 0x400000 || *(uint32_t*)(e + 0x28) > 16) continue;
        char en[96]; PuName(e + 0x24, en, sizeof(en));
        if (!(PuHas(en, "Treasure") || PuHas(en, "tresure") || PuHas(en, "Materia"))) continue;   // (the game's orbs: 'obt050_tresure0060')
        float* p = (float*)(e + 0x3C);
        float dx = p[0] - wp[0], dy = p[1] - wp[1], dz = p[2] - wp[2];
        float d = sqrtf(dx * dx + dy * dy) / 100.f;
        if (fabsf(dz) > 150.f || d > maxD || d >= bestD) continue;
        if (((bool (*)(uint64_t))(g_Base + RVA_PU_TARGET_DONE))(*(uint64_t*)(e + 0x24))) continue;   // opened already
        best = e; bestD = d; if (nm && nmLen) snprintf(nm, nmLen, "%s", en);
    }
    if (best) { if (nameOut) memcpy(nameOut, best + 0x24, 8); if (posOut) memcpy(posOut, best + 0x3C, 12); if (distOut) *distOut = bestD; }
    return best;
}
// the gates both the reticle and the press use (the current player's state loaded)
static bool PuPlayerCan()
{
    return g_Player->joined && !g_GamePaused && !g_TalkScene && !g_PuBattle && !g_InCutscene && !g_ScriptedShot;
}

// ---- the performer: answered at the opening action's GetLeader calls (passes/07) ----
static int g_PuPerfIdx = -1, g_PuPerfSer = 0; static ULONGLONG g_PuPerfUntil = 0; static bool g_PuPerfResetDone = false;
static ULONGLONG g_PuExclUntil = 0, g_PuBusyUntil = 0;
static void* PickupPerformerAsk(uintptr_t site)
{
    if (!g_PuPerfUntil || GetCurrentThreadId() != g_GameThreadId) return nullptr;
    if (site != RVA_PU_PERFORMER_ASK && !(site == RVA_PU_LEADER_RESET_ASK && !g_PuPerfResetDone)) return nullptr;
    if (GetTickCount64() > g_PuPerfUntil) { g_PuPerfUntil = 0; CoopLog("PICKUP: no opening action came - nothing changed"); return nullptr; }
    void* who = ResolveWeak(g_PuPerfIdx, g_PuPerfSer);
    if (site == RVA_PU_LEADER_RESET_ASK) { g_PuPerfResetDone = true; return who; }
    g_PuPerfUntil = 0;   // once
    return who;
}
// the action's field exclusion (would take player 1's field controls) - skipped once for their pickup
typedef uint64_t (*PuSetExcl_t)(void* mgr, uint32_t flags, void* who);
static PuSetExcl_t Orig_PuSetExcl = nullptr;
static uint64_t Hook_PuSetExcl(void* mgr, uint32_t flags, void* who)
{
    if (g_PuExclUntil && GetCurrentThreadId() == g_GameThreadId && (uintptr_t)__builtin_return_address(0) - g_Base == RVA_PU_ACTION_EXCL_RET)
    {
        bool live = GetTickCount64() <= g_PuExclUntil;
        g_PuExclUntil = 0;
        if (live) return 0;
    }
    return Orig_PuSetExcl(mgr, flags, who);
}

// ---- the press: Y / Triangle (0x8000) on player 2's / 3's controller ----
static void PuPressTick(unsigned char* fam)
{
    static DWORD prev[2] = {};
    ULONGLONG now = GetTickCount64();
    for (int s = 0; s < 2; ++s)
    {
        if (s == 1 && !g_P3Enabled) { prev[1] = 0; continue; }
        DWORD btn = 0; void* who = nullptr; bool can = false;
        auto read = [&]() { btn = g_Player->joined ? g_Player->padNow : 0; who = P2Char(); can = PuPlayerCan(); };
        if (s == 0) read(); else { WithP3 w; read(); }
        bool edge = (btn & 0x8000) && !(prev[s] & 0x8000);
        prev[s] = btn;
        if (!edge || !can || !who || now < g_PuBusyUntil) continue;
        char nm[96] = ""; float d = 0.f;
        unsigned char* best = PuPick(fam, who, nullptr, nullptr, nm, sizeof(nm), 2.5f, &d);
        if (!best) continue;
        unsigned char* g = *(unsigned char**)(g_Base + A(RVA_PU_FIELD_MGR));
        unsigned char* exec = (g && Readable(g + 0x138, 8)) ? *(unsigned char**)(g + 0x138) : nullptr;
        if (!exec) continue;
        if (!MakeWeak(who, &g_PuPerfIdx, &g_PuPerfSer)) continue;
        g_PuPerfUntil = now + 1000; g_PuPerfResetDone = false; g_PuExclUntil = now + 1500; g_PuBusyUntil = now + 3000;   // (the game asks within a frame - research: +16 ms; short windows so player 1's own next action is never answered with theirs)
        alignas(16) unsigned char nm0[16] = {}, nm1[16] = {}, a10[64] = {};
        memcpy(nm0, best + 0x24, 8); memcpy(nm1, best + 0x24, 8);
        g_LeaderOverride = who; g_LeaderOverrideAsked = 0;
        ((uint64_t (*)(void*, void*, void*, void*))(g_Base + RVA_PU_DO_FIELD_ACTION))(exec, nm0, nm1, a10);
        g_LeaderOverride = nullptr; g_LeaderOverrideAsked = 0;
        char wn[96] = "?"; NameOf(who, wn, sizeof(wn));
        static int logs = 0; if (logs < 200) { ++logs; CoopLog("PICKUP: player %d (%s) takes '%s' (%.1f m)", s + 2, wn, nm, d); }
        break;
    }
}

// ---- the reticle ----
struct PuRet { int iIdx = -1, iSer = 0; uint64_t name = 0; float pos[3] = {}; bool want = false; int setState = -1; ULONGLONG tintAt = 0; };
static PuRet g_Fr[4];   // [2] / [3] (input/40c reads it: their reticle's texts get their button icons)
static unsigned char g_PuPrevVis[4] = {255, 255, 255, 255};
static void* g_PuApi = nullptr; static void *g_PuHideFn = nullptr, *g_PuStateFn = nullptr;
static int g_PuHideIcon = -1, g_PuStateIcon = -1, g_PuStateVal = -1, g_PuApiOk = 0, g_PuVisOff = -2;
static bool PuApiInit()
{
    if (g_PuApiOk) return g_PuApiOk > 0;
    g_PuApiOk = -1;
    g_PuApi = FindObj("Default__EndMenuAPI", "EndMenuAPI");
    if (g_PuApi)
    {
        g_PuHideFn = FindFunc(g_PuApi, "HideFieldTargetIcon");
        g_PuStateFn = FindFunc(g_PuApi, "ChangeFieldTargetIconState");
        if (g_PuHideFn) g_PuHideIcon = ParamOff(g_PuHideFn, "Icon");
        if (g_PuStateFn)
        {
            g_PuStateIcon = ParamOff(g_PuStateFn, "Icon");
            for (void* p = *(void**)((unsigned char*)g_PuStateFn + 0x38); p; p = *(void**)((unsigned char*)p + 0x28))
            { char pn2[48]; NameOf(p, pn2, sizeof(pn2)); if (strcmp(pn2, "Icon")) { g_PuStateVal = *(int*)((unsigned char*)p + 0x44); break; } }
        }
    }
    bool ok = g_PuHideFn && g_PuStateFn && g_PuHideIcon >= 0 && g_PuStateIcon >= 0 && g_PuStateVal >= 0 && ParmsSize(g_PuHideFn) <= 32 && ParmsSize(g_PuStateFn) <= 32;
    CoopLog("PICKUP: the game's field reticle functions %s", ok ? "found" : "NOT found - no reticle for players 2 / 3 (picking up still works)");
    g_PuApiOk = ok ? 1 : -1;
    return ok;
}
static void PuSetState(void* icon, int st)
{
    if (g_PuApiOk <= 0 || !icon) return;
    alignas(16) unsigned char b[32] = {}; memcpy(b + g_PuStateIcon, &icon, 8); b[g_PuStateVal] = (unsigned char)st; Orig_ProcessEvent(g_PuApi, g_PuStateFn, b);
}
static void PuHide(int pn)
{
    PuRet& s = g_Fr[pn];
    void* icon = ResolveWeak(s.iIdx, s.iSer);
    if (icon && g_PuApiOk > 0) { alignas(16) unsigned char b[32] = {}; memcpy(b + g_PuHideIcon, &icon, 8); Orig_ProcessEvent(g_PuApi, g_PuHideFn, b); }
    s = PuRet(); g_PuPrevVis[pn] = 255;
}
// only the reticle's BLUE images take the player's color (white stays white - like the battle reticle); its images are object
// properties +0x3F0 .. +0x538 (EndImage / EndImageSet, ColorAndOpacity +0x108); again every 0.5 s (its animations reset them)
// pickup 5 (pickup 3 / 4 logs): this reticle has no blue IMAGES - its parts are white and the color comes from their textures and
// from its animations (BtnLight 0 0.9 0.96, Ring2 / Ring3 0.4 1 1 - set by the animation each frame). So every part except
// the button icon (Icon_Btn_*: the triangle / button stays white) takes the player's color (alpha kept), checked every frame
// and set only where it differs (the animated ones are set again each frame).
static void PuTint(void* icon, const float* col)
{
    static void* cls[4] = {}; static void* fn[4] = {}; static int off[4] = {-1, -1, -1, -1}, co[4] = {-1, -1, -1, -1};
    static void* skipObj[64] = {}; static bool skipV[64] = {}; static int skipN = 0;
    for (int o = 0x3F0; o <= 0x538; o += 8)
    {
        unsigned char* im = Readable((unsigned char*)icon + o, 8) ? *(unsigned char**)((unsigned char*)icon + o) : nullptr;
        if (!im || !Readable(im + 0x10, 8)) continue;
        void* c = *(void**)(im + 0x10);
        int k = -1; for (int i = 0; i < 4; ++i) if (cls[i] == c) { k = i; break; }
        if (k < 0) for (int i = 0; i < 4; ++i) if (!cls[i])
        {
            k = i; cls[i] = c; co[i] = PropOff(c, "ColorAndOpacity");
            fn[i] = FindFunc(im, "SetColorAndOpacity"); off[i] = fn[i] ? ParamOff(fn[i], "InColorAndOpacity") : -1;
            if (fn[i] && ParmsSize(fn[i]) > 32) off[i] = -1;
            char cn[64] = "?"; NameOf(c, cn, sizeof(cn)); CoopLog("PICKUP: %s color at +0x%X, SetColorAndOpacity %s", cn, co[i], off[i] >= 0 ? "found" : "NOT found");
            break;
        }
        if (k < 0 || off[k] < 0 || co[k] <= 0 || !Readable(im + co[k], 16)) continue;
        int si = -1; for (int i = 0; i < skipN; ++i) if (skipObj[i] == im) { si = i; break; }
        if (si < 0)
        {
            char on[64] = ""; NameOf(im, on, sizeof(on));
            if (skipN >= 64) skipN = 0;
            si = skipN++; skipObj[si] = im; skipV[si] = false;   // (pickup 6: the triangle too - the author 14:16 "the triangle stays blue")
        }
        if (skipV[si]) continue;
        float* cc = (float*)(im + co[k]);
        if (fabsf(cc[0] - col[0]) < 0.01f && fabsf(cc[1] - col[1]) < 0.01f && fabsf(cc[2] - col[2]) < 0.01f) continue;
        float nc[4] = {col[0], col[1], col[2], cc[3]};
        alignas(16) unsigned char b[32] = {}; memcpy(b + off[k], nc, 16); Orig_ProcessEvent(im, fn[k], b);
    }
}
// the game places every field reticle here (player 1's camera); theirs: their window's point, or collapsed outside it
typedef void* (*PuPlace_t)(float* out, void* pc, void* widget, float* world);
static PuPlace_t Orig_PuPlace = nullptr;
static void* Hook_PuPlace(float* out, void* pc, void* widget, float* world)
{
    if (widget && world && GetCurrentThreadId() == g_GameThreadId)
        for (int pn = 2; pn <= 3; ++pn)
        {
            PuRet& s = g_Fr[pn];
            if (s.iIdx < 0 || ResolveWeak(s.iIdx, s.iSer) != widget) continue;
            void* chx = nullptr;
            float pz[3] = {s.pos[0], s.pos[1], s.pos[2] + 1.f}, w2[3];
            bool ok = PopWinShowing(pn, &chx) && EsMapWorld(pn, pz, w2);
            void* r = Orig_PuPlace(out, pc, widget, ok ? w2 : world);
            if (g_PuVisOff == -2) g_PuVisOff = PropOff(*(void**)((unsigned char*)widget + 0x10), "Visibility");
            unsigned char* vp = g_PuVisOff > 0 ? (unsigned char*)widget + g_PuVisOff : nullptr;
            if (!ok) { if (vp && *vp != 1) { if (g_PuPrevVis[pn] == 255) g_PuPrevVis[pn] = *vp; EsSetVis(widget, 1); } }
            else if (g_PuPrevVis[pn] != 255) { EsSetVis(widget, g_PuPrevVis[pn]); g_PuPrevVis[pn] = 255; }
            return r;
        }
    return Orig_PuPlace(out, pc, widget, world);
}
// (an inline hook doesn't fit there - its 11th byte is a rip-relative load: the calls are redirected instead, pip_hud/31b's way)
static bool PuPlaceInstall()
{
    static int st = 0;
    if (st) return st > 0;
    st = -1;
    uintptr_t fn = g_Base + RVA_PU_RETICLE_PLACE;
    unsigned char* stub = (unsigned char*)MonAllocNear(fn);
    if (!stub) { CoopLog("PICKUP: no memory next to the game's code - no reticle for players 2 / 3"); return false; }
    stub[0] = 0xFF; stub[1] = 0x25; *(DWORD*)(stub + 2) = 0; *(uint64_t*)(stub + 6) = (uint64_t)(void*)&Hook_PuPlace;
    FlushInstructionCache(GetCurrentProcess(), stub, 14);
    Orig_PuPlace = (PuPlace_t)fn;
    int ok = 0;
    for (uintptr_t rva : RVA_PU_PLACE_CALLS)
    {
        unsigned char* c = (unsigned char*)(g_Base + rva);
        if (!Readable(c, 5) || c[0] != 0xE8) continue;
        int32_t rel; memcpy(&rel, c + 1, 4);
        if ((uintptr_t)(c + 5 + rel) != fn) continue;
        int64_t nr = (int64_t)(uintptr_t)stub - (int64_t)(uintptr_t)(c + 5);
        if (nr > INT32_MAX || nr < INT32_MIN) continue;
        int32_t n32 = (int32_t)nr; DWORD old;
        if (!VirtualProtect(c + 1, 4, PAGE_EXECUTE_READWRITE, &old)) continue;
        memcpy(c + 1, &n32, 4);
        VirtualProtect(c + 1, 4, old, &old);
        FlushInstructionCache(GetCurrentProcess(), c, 5);
        ++ok;
    }
    CoopLog("PICKUP: reticle placing on %d of 3 calls%s", ok, ok == 3 ? "" : " - no reticle for players 2 / 3");
    if (ok != 3) { Orig_PuPlace = nullptr; return false; }   // (a partly redirected set still works - the stub calls the original)
    st = 1;
    return true;
}
static void PuReticleTick(unsigned char* fam)
{
    if (!g_P1Pc) return;
    for (int pn = 2; pn <= 3; ++pn)
    {
        bool want = false; uint64_t name = 0; float pos[3] = {}; float col[3] = {1, 1, 1}; float dist = 99.f;
        auto look = [&]() {
            if (!PuPlayerCan()) return;
            void* who = P2Char(); if (!who) return;
            want = PuPick(fam, who, &name, pos, nullptr, 0, 8.f, &dist) != nullptr;
            memcpy(col, g_Player->color, 12);
        };
        if (pn == 2) look(); else if (g_P3Enabled) { WithP3 w; look(); }
        PuRet& s = g_Fr[pn];
        if (!want) { if (s.iIdx >= 0) PuHide(pn); continue; }
        if (!PuApiInit() || !PuPlaceInstall()) return;
        int st = dist <= 2.5f ? 1 : 3;   // 1 = the game's "selected" look (triangle + Interact), 3 = the far ring
        void* icon = ResolveWeak(s.iIdx, s.iSer);
        static ULONGLONG madeAt[4] = {}, waitUntil[4] = {};
        ULONGLONG nowM = GetTickCount64();
        if (s.iIdx >= 0 && !icon && nowM - madeAt[pn] < 300) waitUntil[pn] = nowM + 1000;   // the game removed it at once - don't fight it every frame
        if (s.iIdx >= 0 && (!icon || s.name != name)) { PuHide(pn); icon = nullptr; }
        if (!icon && nowM < waitUntil[pn]) continue;
        memcpy(s.pos, pos, 12); s.want = true;
        if (!icon)
        {
            madeAt[pn] = nowM;
            void** vt = *(void***)g_P1Pc;
            void* world = (vt && Readable(vt + 0x140 / 8, 8)) ? ((void* (*)(void*))vt[0x140 / 8])(g_P1Pc) : nullptr;
            unsigned char* ms = (unsigned char*)((void* (*)())(g_Base + RVA_PU_MENU_SYSTEM))();
            void* mgr = (ms && Readable(ms + 0x78, 8)) ? *(void**)(ms + 0x78) : nullptr;
            if (!world || !mgr) continue;
            alignas(16) float p4[4] = {pos[0], pos[1], pos[2] + 1.f, 0.f};   // (1 cm off the spot player 1's own reticle uses)
            IconReticleSet(pn);
            icon = ((void* (*)(void*, void*, uint64_t, float*, unsigned char, unsigned char))(g_Base + RVA_PU_RETICLE_MAKE))(mgr, world, name, p4, (unsigned char)st, 0);
            IconReticleSet(0);
            if (!icon || !MakeWeak(icon, &s.iIdx, &s.iSer)) { s = PuRet(); continue; }
            s.name = name; s.setState = st; s.tintAt = 0; s.want = true; memcpy(s.pos, pos, 12);
            IconReticleMade(pn);
        }
        if (st != s.setState) { PuSetState(icon, st); s.setState = st; }
        PuTint(icon, col);   // (every frame: its animations put their own colors back)
    }
}

// core/27, once a frame
static void FieldPickupTick()
{
    g_PuBattle = InBattleNow();
    static bool told = false;
    if (!told && g_Base) { told = true; CoopLog("PICKUP: players 2 / 3 open chests and pick up materia themselves - %s", !g_Cfg.fieldPickup ? "off ([General] FieldPickup=0)" : PuOn() ? (g_GameBuild == 2 ? "on (Epic)" : "on") : "not available on this game version"); }
    if (!PuOn()) { for (int pn = 2; pn <= 3; ++pn) if (g_Fr[pn].iIdx >= 0) PuHide(pn); return; }
    static int hk = 0;
    if (!hk)
    {
        static const unsigned char ex[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20};
        hk = MakeInlineHook(g_Base + RVA_PU_SET_EXCLUSION, (void*)Hook_PuSetExcl, 15, ex, "field exclusion (FieldPickup)", (void**)&Orig_PuSetExcl) ? 1 : -1;
    }
    if (hk < 0) return;   // without it player 1 would be frozen during their pickup - the feature stays off
    unsigned char* fam = PuFam(); if (!fam) return;
    if (!g_PuBattle) PuPressTick(fam);
    PuReticleTick(fam);   // (puts the reticles away in battle / paused / talking scene)
}
