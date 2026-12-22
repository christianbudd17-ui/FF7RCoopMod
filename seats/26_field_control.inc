// =================================================================================
// FIELD CONTROL (d1.5, 2026-12-12) - players 2 / 3 outside battle: their character moves from their own stick, at player 1's
// speeds, and stays where they leave it for [General] FieldFollowDelay seconds (1 - 60, 0 = never; default 5) before the game's AI
// walks it back to the leader. Replaces the d1.4 "stay put" hold and the s1 - s24 research (claude/FF7R_Field_Speed_Research.md).
//
// Why: outside battle the character a person plays stays possessed by its FIELD AI controller (PC000x_Field_Base_AI_C <
// AEndFieldAIController, a behaviour tree). The movement pass feeds the game's own player update with the person's stick, and
// the controller's native movement layer turns that into move orders - but the behaviour tree on top kept doing its companion
// job: its catch-up run, walking back to the leader the moment the stick was let go, turning (a turn-in-place animation) to
// face the leader ~1 s after a stop. In battle the mod has always switched the BATTLE AI's decisions off for people-played
// characters (passes/15 ApplyP2AI). The field AI is now switched off the same way while a person steers:
//  - AAIController.BrainComponent -> UBrainComponent::StopLogic("") / RestartLogic() (UFUNCTIONs). s25 test (the author:
//    "That solved the movement issues"): she follows the stick and no longer turns toward the leader.
//  - The behaviour tree runs again when: the stick has been let go for FieldFollowDelay seconds (the AI then walks them
//    back), the leader heads for a jump / climb spot (the field AI's blackboard FieldActionGoalLocation / IsPlayingFieldAction -
//    companions follow through those with a "field action"; a person who can't do that jump would be stranded), a battle /
//    cutscene / story shot, another character, the player leaves. It is only stopped once they push the stick (a fresh join /
//    load keeps the AI until then).
//  - Speed: her locomotion is ROOT MOTION (the animation carries her), and with the stick fully pushed the game plays a fast
//    run (15 m/s, 21 sprinting - s2b / s25) where player 1 runs 6.0 / sprints 8.4. The working lever (s16 / s26): the character's
//    AnimRootMotionTranslationScale, set each frame so her speed is MaxRunSpeed x stick (at least 0.3), x1.4 sprinting, (lowest
//    scale 0.25); kept for 0.8 s after the stick is let go (s17: "it briefly goes very fast before she stops"), then 1.0 again.
//    s26 test (the author): "It seemed to work well now" - run 5 - 6 m/s, sprint 7.6 - 8.6.
//  - Sprint (s2): in their movement pass the game's DashHold1 / DashHold2 (held) and Dash (just pressed) key checks answer
//    from their own pad - [PlayerN] SprintHoldButtons (default RB, RT) / SprintToggleButton (default L3), outside battle only.
// Log: FIELDCTRL lines - setup once per character, AI off / back on (why), the speed limit's start / end.
// =================================================================================

// an FName as text (NameOf reads an object's own FName; this one any FName in memory)
static void FieldFName(const void* fname, char* out, size_t n)
{
    out[0] = 0;
    uint64_t copy = *(const uint64_t*)fname;
    FStringRaw st{};
    ((FNameToString_t)(g_Base + RVA_FNAME_TOSTRING))(&copy, &st);
    if (st.data)
    {
        WideCharToMultiByte(CP_UTF8, 0, st.data, -1, out, (int)n, nullptr, nullptr);
        typedef void (*Free_t)(void*);
        ((Free_t)(g_Base + 0x16C0370))(st.data);   // FMemory::Free (as NameOf)
    }
}
static void* FieldPtr(void* obj, const char* prop)   // an object property (pointer) read by name, nullptr if missing
{
    if (!obj || !Readable((unsigned char*)obj + 0x10, 8)) return nullptr;
    int o = PropOff(*(void**)((unsigned char*)obj + 0x10), prop);
    return (o > 0 && Readable((unsigned char*)obj + o, 8)) ? *(void**)((unsigned char*)obj + o) : nullptr;
}

// ---- sprint buttons (passes/05 P2PassKey asks SprintKeyAnswer inside the movement pass) ----
static DWORD g_SprintHold[2][2] = {{0x0200, PAD_RT}, {0x0200, PAD_RT}};   // [player][DashHold1, DashHold2]
static DWORD g_SprintToggle[2] = {0x0040, 0x0040};                         // L3
static bool g_SprintRead = false;
static bool g_SprintToggled[2] = {false, false};   // the L3 toggle's state (for the speed limit)
static void SprintReadCfg()
{
    if (g_SprintRead) return;
    g_SprintRead = true;
    static const wchar_t* const sec[2] = {L"Player2", L"Player3"};
    for (int i = 0; i < 2; ++i)
    {
        DWORD m = 0xFFFFFFFF; IniPad(sec[i], L"SprintHoldButtons", &m);
        if (m != 0xFFFFFFFF) { g_SprintHold[i][0] = m; g_SprintHold[i][1] = m; }
        IniPad(sec[i], L"SprintToggleButton", &g_SprintToggle[i]);
    }
    CoopLog("FIELDCTRL: players 2 / 3 sprint outside battle - hold %04lX / %04lX (default RB / RT), toggle %04lX (default L3)",
        g_SprintHold[0][0], g_SprintHold[0][1], g_SprintToggle[0]);
}
// 1 = DashHold1, 3 = DashHold2 (held), 2 = Dash (just pressed), 0 = another key (cached by FName)
static int SprintKeyKind(uint64_t fn)
{
    static struct { uint64_t fn; int kind; } cache[32]; static int n = 0;
    for (int i = 0; i < n; ++i) if (cache[i].fn == fn) return cache[i].kind;
    char nm[64]; FieldFName(&fn, nm, sizeof(nm));
    int k = !strcmp(nm, "DashHold1") ? 1 : !strcmp(nm, "DashHold2") ? 3 : !strcmp(nm, "Dash") ? 2 : 0;
    if (n < 32) cache[n++] = {fn, k};
    return k;
}
// this player's answer for a sprint key (-1 = not a sprint key / in battle)
static int SprintKeyAnswer(uint64_t fn, bool pressedEdge)
{
    (void)pressedEdge;
    if (!fn || InBattleNow()) return -1;
    int k = SprintKeyKind(fn);
    if (!k) return -1;
    SprintReadCfg();
    int si = g_P3Loaded ? 1 : 0;
    DWORD b = k == 1 ? g_SprintHold[si][0] : k == 3 ? g_SprintHold[si][1] : g_SprintToggle[si];
    bool down = (g_Player->padNow & b) != 0, was = (g_Player->fieldPrevButtons & b) != 0;
    return k == 2 ? (down && !was ? 1 : 0) : (down ? 1 : 0);
}

// ---- per player ----
struct FieldCtrlSeat
{
    bool ready = false, aiStopped = false;
    int chIdx = -1, chSer = 0, brIdx = -1, brSer = 0, bbIdx = -1, bbSer = 0, ctlIdx = -1, ctlSer = 0;
    uint64_t keyFaGoal = 0, keyFaPlaying = 0;
    uint64_t keyDest = 0, keyWay = 0, keyLeader = 0;   // pickup 15: the blackboard's Destination / WayPoint / Leader
    float faLast[3] = {};
    ULONGLONG faUntil = 0, idleSince = 0, lastSteer = 0, rmSince = 0;
    bool rmOn = false; float rmLowest = 1.f;
    int aiLogs = 0, rmLogs = 0;
    int rawMax = 0, rawReads = 0, rawMoved = 0, padFails = 0;
    bool aiRan = false;     // pickup 16: the AI had them again (RestartLogic) since the player last steered
    ULONGLONG stopAt = 0;   // pickup 5: when their stick took the character back from the AI   // pickup 4 (log only): their controller's raw stick while "standing still"
};
static FieldCtrlSeat g_FieldCtrl[2];
// pickup 14: the behaviour tree component (EndAIBehaviorTreeComponent) - is it still running after StopLogic? (UE4: a "safe" stop
// waits for the running task to finish aborting - a walk-to-the-leader task that only ends at the leader keeps the tree
// going.) Its own tick is switched off while a player steers (SetComponentTickEnabled) and on again when the AI has them.
static int FieldBrainRunning(void* brain)
{
    static void* fn = nullptr; static int oR = -1, st = 0;
    if (!brain) return -1;
    if (!st) { st = -1; fn = FindFunc(brain, "IsRunning"); oR = fn ? ParamOff(fn, "ReturnValue") : -1; if (fn && oR >= 0 && ParmsSize(fn) <= 16) st = 1; }
    if (st < 0) return -1;
    alignas(16) unsigned char p[16] = {}; Orig_ProcessEvent(brain, fn, p); return p[oR];
}
static void FieldBrainTick(void* brain, bool on)
{
    static void* fn = nullptr; static int oE = -1, st = 0;
    if (!brain) return;
    if (!st)
    {
        st = -1; fn = FindFunc(brain, "SetComponentTickEnabled"); oE = fn ? ParamOff(fn, "bEnabled") : -1; if (fn && oE >= 0 && ParmsSize(fn) <= 16) st = 1;
        void** vt = *(void***)brain;
        CoopLog("FIELDCTRL: SetComponentTickEnabled %s; the tree's StopLogic = RVA 0x%llX, RestartLogic = RVA 0x%llX", st > 0 ? "found" : "NOT found",
            (unsigned long long)((uintptr_t)vt[0x3F8 / 8] - g_Base), (unsigned long long)((uintptr_t)vt[0x3F0 / 8] - g_Base));
    }
    if (st < 0) return;
    alignas(16) unsigned char p[16] = {}; p[oE] = on ? 1 : 0; Orig_ProcessEvent(brain, fn, p);
}
static void* g_FcStop = nullptr; static void* g_FcRestart = nullptr;
static void* g_FcStopMove = nullptr; static int g_FcStopMoveSt = 0;   // pickup 5: AController::StopMovement
static void* g_FcVec = nullptr; static int g_FcVecKey = -1, g_FcVecRet = -1;
static void* g_FcBool = nullptr; static int g_FcBoolKey = -1, g_FcBoolRet = -1;
static int g_FcRmOff = -2, g_FcCmcOff = -2, g_FcRunOff = -2, g_FcVelOff = -2;

// the blackboard keys FieldActionGoalLocation / IsPlayingFieldAction (their FNames) from the asset and its parents
static void FieldFindKeys(FieldCtrlSeat& f, void* asset, int depth)
{
    if (!asset || depth > 4 || !Readable((unsigned char*)asset + 0x10, 8)) return;
    void* acls = *(void**)((unsigned char*)asset + 0x10);
    int pOff = PropOff(acls, "Parent");
    if (pOff > 0 && Readable((unsigned char*)asset + pOff, 8)) FieldFindKeys(f, *(void**)((unsigned char*)asset + pOff), depth + 1);
    void* keysProp = FindField(acls, "Keys");
    if (!keysProp) return;
    int kOff = *(int*)((unsigned char*)keysProp + 0x44);
    void* inner = *(void**)((unsigned char*)keysProp + 0x70);   // ArrayProperty Inner
    char ic[48] = "?"; if (inner) ObjClassName(inner, ic, sizeof(ic));
    if (!inner || strcmp(ic, "StructProperty")) return;
    int es = *(int*)((unsigned char*)inner + 0x34);
    void* st = *(void**)((unsigned char*)inner + 0x70);           // StructProperty Struct
    int oName = st ? PropOff(st, "EntryName") : -1;
    if (es < 16 || es > 0x100 || oName < 0) return;
    unsigned char* arr = (unsigned char*)asset + kOff;
    if (!Readable(arr, 16)) return;
    unsigned char* data = *(unsigned char**)arr; int num = *(int*)(arr + 8);
    if (!data || num <= 0 || num > 256 || !Readable(data, (size_t)num * es)) return;
    for (int i = 0; i < num; ++i)
    {
        unsigned char* e = data + (size_t)i * es;
        char nm[64]; FieldFName(e + oName, nm, sizeof(nm));
        if (!strcmp(nm, "FieldActionGoalLocation")) f.keyFaGoal = *(uint64_t*)(e + oName);
        else if (!strcmp(nm, "IsPlayingFieldAction")) f.keyFaPlaying = *(uint64_t*)(e + oName);
        else if (!strcmp(nm, "Destination")) f.keyDest = *(uint64_t*)(e + oName);
        else if (!strcmp(nm, "WayPoint")) f.keyWay = *(uint64_t*)(e + oName);
        else if (!strcmp(nm, "Leader")) f.keyLeader = *(uint64_t*)(e + oName);
    }
}
// once per character: its field AI's behaviour tree + blackboard (and the field-action keys), the speed offsets
static void FieldCtrlSetup(int si, void* ch)
{
    FieldCtrlSeat& f = g_FieldCtrl[si];
    f.ready = false; f.keyFaGoal = f.keyFaPlaying = 0; f.keyDest = f.keyWay = f.keyLeader = 0; f.brIdx = f.bbIdx = -1;
    if (!MakeWeak(ch, &f.chIdx, &f.chSer)) f.chIdx = -1;
    void* cls = *(void**)((unsigned char*)ch + 0x10);
    if (g_FcRmOff == -2) g_FcRmOff = PropOff(cls, "AnimRootMotionTranslationScale");
    if (g_FcCmcOff == -2) g_FcCmcOff = PropOff(cls, "CharacterMovement");
    void* cmc = FieldPtr(ch, "CharacterMovement");
    if (cmc && g_FcRunOff == -2) { void* mc = *(void**)((unsigned char*)cmc + 0x10); g_FcRunOff = PropOff(mc, "MaxRunSpeed"); g_FcVelOff = PropOff(mc, "Velocity"); }
    void* ctl = FieldPtr(ch, "Controller");
    f.ctlIdx = -1; f.ctlSer = 0;
    if (ctl && !MakeWeak(ctl, &f.ctlIdx, &f.ctlSer)) f.ctlIdx = -1;   // (d1.6: set up again when it changes)
    void* brain = ctl ? FieldPtr(ctl, "BrainComponent") : nullptr;
    void* bb = ctl ? FieldPtr(ctl, "Blackboard") : nullptr;
    if (brain && !g_FcStop)
    {
        g_FcStop = FindFunc(brain, "StopLogic"); g_FcRestart = FindFunc(brain, "RestartLogic");
        if (g_FcStop && (ParamOff(g_FcStop, "Reason") != 0 || ParmsSize(g_FcStop) > 64)) g_FcStop = nullptr;   // the FString at 0, small block
        if (g_FcRestart && ParmsSize(g_FcRestart) > 64) g_FcRestart = nullptr;
    }
    if (bb)
    {
        FieldFindKeys(f, FieldPtr(bb, "BlackboardAsset"), 0);
        if (!g_FcVec)
        {
            g_FcVec = FindFunc(bb, "GetValueAsVector"); g_FcVecKey = g_FcVec ? ParamOff(g_FcVec, "KeyName") : -1; g_FcVecRet = g_FcVec ? ParamOff(g_FcVec, "ReturnValue") : -1;
            if (g_FcVec && (g_FcVecKey < 0 || g_FcVecRet < 0 || g_FcVecRet + 12 > 64 || ParmsSize(g_FcVec) > 64)) g_FcVec = nullptr;
            g_FcBool = FindFunc(bb, "GetValueAsBool"); g_FcBoolKey = g_FcBool ? ParamOff(g_FcBool, "KeyName") : -1; g_FcBoolRet = g_FcBool ? ParamOff(g_FcBool, "ReturnValue") : -1;
            if (g_FcBool && (g_FcBoolKey < 0 || g_FcBoolRet < 0 || ParmsSize(g_FcBool) > 64)) g_FcBool = nullptr;
        }
    }
    char cn[96] = "?", ctn[96] = "none";
    NameOf(ch, cn, sizeof(cn));
    if (ctl) ObjClassName(ctl, ctn, sizeof(ctn));
    bool fieldCtl = strstr(ctn, "Field") != nullptr;
    bool faOk = bb && f.keyFaGoal && f.keyFaPlaying && g_FcVec && g_FcBool;
    // the AI is only switched off when the jump / climb check works (else a player could strand their character there)
    f.ready = fieldCtl && brain && g_FcStop && g_FcRestart && faOk && MakeWeak(brain, &f.brIdx, &f.brSer) && MakeWeak(bb, &f.bbIdx, &f.bbSer);
    CoopLog("FIELDCTRL: player %d's %s - controller %s, behaviour tree %s, StopLogic / RestartLogic %s, jump / climb check %s, speed limit %s - %s",
        si + 2, cn, ctn, brain ? "found" : "missing", g_FcStop && g_FcRestart ? "ok" : "missing", faOk ? "ok" : "missing",
        g_FcRmOff > 0 && g_FcVelOff > 0 ? "ok" : "missing", f.ready ? "ready" : "NOT used (the game's AI keeps them)");
}
static void FieldAiRestart(int si, const char* why)
{
    FieldCtrlSeat& f = g_FieldCtrl[si];
    if (!f.aiStopped) return;
    f.aiStopped = false;
    void* brain = ResolveWeak(f.brIdx, f.brSer);
    f.aiRan = true;
    if (brain) { FieldBrainTick(brain, true); alignas(16) unsigned char p[64] = {}; Orig_ProcessEvent(brain, g_FcRestart, p); }   // (pickup 14: its tick on again first)
    if (f.aiLogs < 400) { ++f.aiLogs; CoopLog("FIELDCTRL: player %d - the game's AI is back on (%s)%s", si + 2, why, brain ? "" : " - it's gone, nothing to restart"); }
}
static void FieldRmOff(int si, const char* why)
{
    FieldCtrlSeat& f = g_FieldCtrl[si];
    if (!f.rmOn) return;
    f.rmOn = false;
    unsigned char* ch = (unsigned char*)ResolveWeak(f.chIdx, f.chSer);
    if (ch && g_FcRmOff > 0 && Readable(ch + g_FcRmOff, 4)) *(float*)(ch + g_FcRmOff) = 1.f;
    if (f.rmLogs < 200) { ++f.rmLogs; CoopLog("FIELDCTRL: player %d - speed limit off after %.1f s (%s; lowest scale %.2f)", si + 2, (GetTickCount64() - f.rmSince) / 1000.0, why, f.rmLowest); }
}
// the root-motion scale that keeps her at `want` cm/s (her speed as the animation gives it = speed / current scale)
static void FieldRmApply(int si, unsigned char* ch, float want)
{
    FieldCtrlSeat& f = g_FieldCtrl[si];
    if (g_FcRmOff <= 0 || g_FcCmcOff <= 0 || g_FcVelOff <= 0 || !Readable(ch + g_FcRmOff, 4)) return;
    unsigned char* cmc = Readable(ch + g_FcCmcOff, 8) ? *(unsigned char**)(ch + g_FcCmcOff) : nullptr;
    if (!cmc || !Readable(cmc + g_FcVelOff, 12)) return;
    float* vel = (float*)(cmc + g_FcVelOff);
    float v = sqrtf(vel[0] * vel[0] + vel[1] * vel[1]);
    float* sc = (float*)(ch + g_FcRmOff);
    float cur = (*sc > 0.05f && *sc <= 1.5f) ? *sc : 1.f;
    float u = v / cur;
    float s = (u > want * 1.05f && u > 1.f) ? want / u : 1.f;
    if (s < 0.25f) s = 0.25f;
    if (!f.rmOn)
    {
        f.rmOn = true; f.rmSince = GetTickCount64(); f.rmLowest = 1.f;
        if (f.rmLogs < 200) { ++f.rmLogs; CoopLog("FIELDCTRL: player %d - speed limit on (%.1f m/s wanted)", si + 2, want / 100.f); }
    }
    *sc = s;
    if (s < f.rmLowest) f.rmLowest = s;
}
// per player, once a frame after their movement pass (core/27). ch = their character if a person plays it this frame.
static void FieldControlTick(void* ch)
{
    int si = g_Player->num == 3 ? 1 : 0;
    FieldCtrlSeat& f = g_FieldCtrl[si];
    if (GetCurrentThreadId() != g_GameThreadId) return;
    // d1.12 (the author 2026-12-21: "Is there a fix we can put in to make sure that the battle and field are always separate?"):
    // for 2 s after a battle starts AND after it ends the field code is hands-off (the moment the battle AI and the field AI
    // hand the character over) - battle / field change seen here once a frame, per seat
    static bool lastBattle[2] = {}; static ULONGLONG edgeAt[2] = {};
    bool battleNow = InBattleNow();
    ULONGLONG nowE = GetTickCount64();
    if (battleNow != lastBattle[si]) { lastBattle[si] = battleNow; edgeAt[si] = nowE; }
    bool handover = edgeAt[si] && nowE - edgeAt[si] < 2000;
    const char* why = !ch ? "nobody plays the character" : battleNow ? "a battle" : handover ? "just after a battle (hands-off 2 s)" : g_InCutscene ? "a cutscene" : g_StoryShot ? "a story shot" : nullptr;
    if (why) { FieldAiRestart(si, why); FieldRmOff(si, why); f.idleSince = 0; g_SprintToggled[si] = false; return; }
    void* known = f.chIdx >= 0 ? ResolveWeak(f.chIdx, f.chSer) : nullptr;
    if (known != ch) { FieldAiRestart(si, "another character"); FieldRmOff(si, "another character"); FieldCtrlSetup(si, ch); }
    // d1.6: the character's controller changed (Epic test 2026-12-13 08:16:29, the author: "Tifa started racing again after the
    // cutscene and ensuing battle" - the setup ran in the moment after the battle while she was still possessed by her BATTLE AI
    // (PC0002_00_Tifa_Standard_AI_C) -> "NOT used" and never set up again once the field AI had her back)
    else if (FieldPtr(ch, "Controller") != ResolveWeak(f.ctlIdx, f.ctlSer)) { FieldAiRestart(si, "its controller changed"); FieldRmOff(si, "its controller changed"); FieldCtrlSetup(si, ch); }
    if (!f.ready) return;
    ULONGLONG now = GetTickCount64();
    // the leader heading for a jump / climb spot: never off (15 s after a new action spot, 2 s after IsPlayingFieldAction)
    void* bb = ResolveWeak(f.bbIdx, f.bbSer);
    if (!bb) { FieldAiRestart(si, "its AI is gone"); FieldRmOff(si, "its AI is gone"); f.chIdx = -1; return; }   // set up again next frame
    {
        alignas(16) unsigned char p[64] = {};
        memcpy(p + g_FcVecKey, &f.keyFaGoal, 8);
        Orig_ProcessEvent(bb, g_FcVec, p);
        float* fa = (float*)(p + g_FcVecRet);
        bool valid = fabsf(fa[0]) < 1e30f && fabsf(fa[1]) < 1e30f && fabsf(fa[2]) < 1e30f && (fa[0] != 0.f || fa[1] != 0.f || fa[2] != 0.f);
        float dx = fa[0] - f.faLast[0], dy = fa[1] - f.faLast[1];
        if (valid && dx * dx + dy * dy > 100.f)
        {
            memcpy(f.faLast, fa, 12); f.faUntil = now + 15000;
            CoopLog("FIELDCTRL: player %d - the leader heads for a jump / climb spot - the game's AI keeps them for 15 s", si + 2);
        }
        alignas(16) unsigned char q[64] = {};
        memcpy(q + g_FcBoolKey, &f.keyFaPlaying, 8);
        Orig_ProcessEvent(bb, g_FcBool, q);
        if (q[g_FcBoolRet] && now + 2000 > f.faUntil) f.faUntil = now + 2000;
    }
    float sx = g_Player->stickX, sy = g_Player->stickY, mag = sqrtf(sx * sx + sy * sy);
    bool stick = sx != 0.f || sy != 0.f;
    if (stick) f.idleSince = 0; else if (!f.idleSince) { f.idleSince = now; f.rawMax = f.rawReads = f.rawMoved = f.padFails = 0; }
    if (!stick)
    {   // pickup 4 (the author 13:50, P3 over Parsec: "She ran back while I was actively controlling her") - what the controller
        // really sent while the mod counted them as standing still: below the dead zone, nothing at all, or failed reads
        ++f.rawReads;
        if (!g_Player->padFrameOk) ++f.padFails;
        else
        {
            int ax = abs((int)g_Player->padFrame.Gamepad.sThumbLX), ay = abs((int)g_Player->padFrame.Gamepad.sThumbLY);
            int m = ax > ay ? ax : ay; if (m > f.rawMax) f.rawMax = m; if (m > 1500) ++f.rawMoved;
        }
    }
    float delay = g_Cfg.fieldFollowDelay;   // pickup 5: 1 - 60 s, 0 = never (they stay where they are left)
    bool idleLong = delay > 0.f && f.idleSince && now - f.idleSince >= (ULONGLONG)(delay * 1000.f);
    if (now < f.faUntil || idleLong)
    {
        if (idleLong && f.aiStopped && f.aiLogs < 400)
            CoopLog("FIELDCTRL: player %d - stood still %.1f s: their controller sent stick up to %d (dead zone %d), moved in %d of %d reads, %d failed reads",
                si + 2, (now - f.idleSince) / 1000.0, f.rawMax, (int)(g_Player->cfg->moveDeadzone * 32767.f), f.rawMoved, f.rawReads, f.padFails);
        FieldAiRestart(si, now < f.faUntil ? "a jump / climb spot" : "they stood still - it walks them back");
        FieldRmOff(si, "the AI has them");
        return;
    }
    if (!f.aiStopped && stick)
    {
        void* brain = ResolveWeak(f.brIdx, f.brSer);
        if (!brain) { f.chIdx = -1; return; }
        // d1.12: only when the FIELD AI really holds the character right now (in battle the battle AI does) - else hands off
        if (FieldPtr(ch, "Controller") != ResolveWeak(f.ctlIdx, f.ctlSer))
        {
            static int ol = 0; if (ol < 40) { ++ol; CoopLog("FIELDCTRL: player %d - their character isn't held by its field AI right now - left alone", si + 2); }
            return;
        }
        alignas(16) unsigned char p[64] = {};   // Reason = an empty FString (no data): nothing to free
        Orig_ProcessEvent(brain, g_FcStop, p);
        // pickup 16 (the author 15:15: "a while back there was a way to 'unpossess' a character ... Would unpossessing them make
        // them lose that info, even if it only happened briefly?"): after the AI had them again, its controller lets go of the
        // character and takes it again at once (AController UnPossess / Possess) - the game clears its own movement state for
        // the pawn on that; the tree is stopped again after (taking a character may start it)
        if (f.aiRan)
        {
            void* ctl = ResolveWeak(f.ctlIdx, f.ctlSer);
            static void *un = nullptr, *pos = nullptr; static int oP = -1, st = 0;
            if (ctl && !st)
            {
                st = -1; un = FindFunc(ctl, "UnPossess"); pos = FindFunc(ctl, "Possess"); oP = pos ? ParamOff(pos, "InPawn") : -1;
                if (un && pos && oP >= 0 && ParmsSize(un) <= 16 && ParmsSize(pos) <= 16) st = 1;
                CoopLog("FIELDCTRL: UnPossess / Possess %s", st > 0 ? "found" : "NOT found");
            }
            if (ctl && st > 0)
            {
                alignas(16) unsigned char u[16] = {}; Orig_ProcessEvent(ctl, un, u);
                alignas(16) unsigned char q[16] = {}; memcpy(q + oP, &ch, 8); Orig_ProcessEvent(ctl, pos, q);
                void* nowCtl = FieldPtr(ch, "Controller");
                alignas(16) unsigned char p2[64] = {}; Orig_ProcessEvent(brain, g_FcStop, p2);
                static int ul = 0; if (ul < 40) { ++ul; CoopLog("FIELDCTRL: player %d - their AI let go of the character and took it again (%s); tree %s", si + 2, nowCtl == ctl ? "the same controller has it" : "ANOTHER CONTROLLER HAS IT", FieldBrainRunning(brain) == 1 ? "STILL RUNNING" : "stopped"); }
            }
        }
        f.aiRan = false;
        f.aiStopped = true; f.stopAt = now;
        FieldBrainTick(brain, false);   // pickup 14
        { static int rl = 0; if (rl < 40) { ++rl; CoopLog("FIELDCTRL: player %d - after StopLogic the behaviour tree %s", si + 2, FieldBrainRunning(brain) == 1 ? "is STILL RUNNING" : "has stopped"); } }
        if (f.aiLogs < 400) { ++f.aiLogs; CoopLog("FIELDCTRL: player %d - the game's AI is off while they steer", si + 2); }
    }
    if (!f.aiStopped) return;
    // pickup 5 (the author 13:57: "once the delay period ends and the AI takes back over, then it fights even when a new input
    // is entered"): stopping the behaviour tree doesn't end the walk it already asked for (the path following goes on) - for
    // 1 s after taking the character back, the controller's own StopMovement ends it every frame
    if (f.stopAt && now - f.stopAt < 1000)
    {
        void* ctl = ResolveWeak(f.ctlIdx, f.ctlSer);
        if (ctl && !g_FcStopMoveSt)
        {
            g_FcStopMoveSt = -1; g_FcStopMove = FindFunc(ctl, "StopMovement");
            if (g_FcStopMove && ParmsSize(g_FcStopMove) <= 16) g_FcStopMoveSt = 1;
            CoopLog("FIELDCTRL: StopMovement %s (ends the AI's walk when a player takes their character back)", g_FcStopMoveSt > 0 ? "found" : "NOT found");
        }
        if (ctl && g_FcStopMoveSt > 0) { alignas(16) unsigned char p[16] = {}; Orig_ProcessEvent(ctl, g_FcStopMove, p); }
        // pickup 11 (pickup 10's log: no animation montage; the d1.4 / s10 research: the field AI moves the pawn along its OWN path,
        // Controller.PathLocations +0x720, through the controller's native movement layer - which also turns the stick into
        // movement): the run back to the leader is that path, and stopping the behaviour tree leaves it in place, so the pawn
        // keeps following it to its end (a door on the way interrupts it). Now the path is emptied (ArrayNum = 0) every frame
        // for 1 s after a player takes the character back.
        if (ctl)
        {
            // pickup 13: pickup 12's dump - while running back, PathLocations had 6 points AND PathLeapLocations 27 (0 / 0 when
            // idle); emptying PathLocations alone left the 27 (still there 1 s later) and he ran on. All three path arrays now.
            static const char* const kPath[3] = {"PathLocations", "PathLeapLocations", "SwapPathLocations"};
            static int plOff[3] = {-2, -2, -2};
            for (int k = 0; k < 3; ++k)
            {
                if (plOff[k] == -2) { plOff[k] = PropOff(*(void**)((unsigned char*)ctl + 0x10), kPath[k]); CoopLog("FIELDCTRL: the field AI's %s at +0x%X", kPath[k], plOff[k]); }
                if (plOff[k] <= 0 || !Readable((unsigned char*)ctl + plOff[k], 16)) continue;
                int* num = (int*)((unsigned char*)ctl + plOff[k] + 8);
                if (*num > 0)
                {
                    static int pl = 0; if (pl < 90) { ++pl; CoopLog("FIELDCTRL: player %d - taken back with %d point(s) in the AI's %s - emptied", si + 2, *num, kPath[k]); }
                    *num = 0;
                }
            }
        }
    }
    // speed: MaxRunSpeed x stick (at least 0.3), x1.4 sprinting; kept 0.8 s after letting go, then 1.0 again
    SprintReadCfg();
    DWORD pad = g_Player->padNow, prev = g_Player->fieldPrevButtons;
    if ((pad & g_SprintToggle[si]) && !(prev & g_SprintToggle[si])) g_SprintToggled[si] = !g_SprintToggled[si];
    if (!stick && f.idleSince && now - f.idleSince > 500) g_SprintToggled[si] = false;   // (the game's own toggle ends when they stop)
    if (mag >= 0.1f) f.lastSteer = now;
    else if (!(f.lastSteer && now - f.lastSteer < 800)) { FieldRmOff(si, "stopped"); return; }
    unsigned char* cmc = (g_FcCmcOff > 0 && Readable((unsigned char*)ch + g_FcCmcOff, 8)) ? *(unsigned char**)((unsigned char*)ch + g_FcCmcOff) : nullptr;
    float run = (cmc && g_FcRunOff > 0 && Readable(cmc + g_FcRunOff, 4)) ? *(float*)(cmc + g_FcRunOff) : 600.f;
    if (run < 100.f || run > 3000.f) run = 600.f;
    bool sprint = (pad & (g_SprintHold[si][0] | g_SprintHold[si][1])) != 0 || g_SprintToggled[si];
    float m = mag > 1.f ? 1.f : mag;
    if (mag < 0.1f) m = 1.f;   // the let-go tail: her stop at no more than the full run speed
    float want = run * (sprint ? 1.4f : 1.f) * (m < 0.3f ? 0.3f : m);
    FieldRmApply(si, (unsigned char*)ch, want);
}
