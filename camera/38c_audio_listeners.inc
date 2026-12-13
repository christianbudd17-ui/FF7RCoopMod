// SOUND AROUND PLAYERS (d1.3a2, 2026-12-12; research build d1.3a1). The author: "Right now the audio is based on where the leader is positioned,
// but if p2 is far away their sound is muted."
//
// RE (Steam exe, md5 3ea9092f...): the game plays its sounds through Unreal's own audio device (AudioDevice.cpp; the
// SQEXSEAD plugin adds its own device / sound source classes on top). Unreal keeps a LIST of listeners - one per split-screen
// player - and judges how loud / whether to play a sound from the CLOSEST one:
//  - FAudioDevice::SetListener(UWorld*, int ViewportIndex, const FTransform&, float DeltaSeconds) = 0x2D9F7C0. Its only
//    caller (the viewport's Draw, 0x2F6641F) passes index 0 - the game has one local player, so there is one listener.
//    It grows the list when the index is past the end (0x2D9F8AF), then hands the same values to the audio thread.
//  - UWorld::GetAudioDevice = 0x300B5A0.
//  - FAudioDevice + 0x88 / + 0x90 = the game thread's listener list (TArray<FTransform>, 0x30 each; location at + 0x10);
//    + 0x78 / + 0x80 = the audio thread's copy (FListener, 0xB0 each). Seen in LocationIsAudible 0x2DA3B90.
//  - 0x2DA3D44 (attenuation) picks the closest listener (0x2DA42D0) - so a second listener should count for distance.
//  - Left / right panning is (GUESS) still worked out from listener 0 (player 1's camera).
//
// [General] SoundAroundPlayers (default 1; d1.3a1 research build PASSED 2026-12-12 - the author: footsteps, Tifa's attacks,
// breaking boxes heard from a distance, battle "all sounds clear"): every frame, listener 1 at player 2's character and
// listener 2 at player 3's (facing the way player 1's camera faces). A player who isn't in gets a copy of listener 0 (= no
// effect; Unreal can't remove one once added). Off in cutscenes, and when switched off (F6) the extra listeners go back to
// copies of listener 0. Log: a start-up line, on / off, and the listener counts when they change.
// Steam addresses (code - the same in the Epic build); the code bytes are checked before anything is called (no match =
// logged, nothing called).

static constexpr uintptr_t RVA_AUDIO_SET_LISTENER = 0x2D9F7C0;
static constexpr uintptr_t RVA_WORLD_AUDIO_DEVICE = 0x300B5A0;
static constexpr int AUD_LISTENERS_GT = 0x88;     // TArray<FTransform>: data, + 8 = Num
static constexpr int AUD_LISTENERS_AT = 0x78;     // TArray<FListener> (audio thread's): data, + 8 = Num
static constexpr int AUD_TRANSFORM_SIZE = 0x30;
static constexpr float AUD_EAR_HEIGHT = 60.f;     // cm above the character's middle (roughly head height)

struct alignas(16) AudTransform { float q[4]; float t[4]; float s[4]; };
typedef void (*AudSetListener_t)(void* dev, void* world, int idx, const AudTransform* tr, float dt);
typedef void* (*AudWorldDevice_t)(void* world);

static AudSetListener_t g_AudSetListener = nullptr;
static AudWorldDevice_t g_AudWorldDevice = nullptr;

static bool AudCodeMatches(uintptr_t rva, const unsigned char* want, size_t n)
{
    const unsigned char* p = (const unsigned char*)(g_Base + rva);
    return Readable(p, n) && memcmp(p, want, n) == 0;
}
// pitch / yaw / roll in degrees -> quaternion (Unreal's FRotator::Quaternion)
static void AudRotToQuat(const float r[3], float q[4])
{
    const float h = DEG_TO_RAD * 0.5f;
    float sp = sinf(r[0] * h), cp = cosf(r[0] * h), sy = sinf(r[1] * h), cy = cosf(r[1] * h), sr = sinf(r[2] * h), cr = cosf(r[2] * h);
    q[0] = cr * sp * sy - sr * cp * cy;
    q[1] = -cr * sp * cy - sr * cp * sy;
    q[2] = cr * cp * sy - sr * sp * cy;
    q[3] = cr * cp * cy + sr * sp * sy;
}
static int AudListenerCount(unsigned char* dev, int arrOff)
{
    if (!dev || !Readable(dev + arrOff, 12)) return -1;
    return *(int*)(dev + arrOff + 8);
}
static bool AudListenerLoc(unsigned char* dev, int i, float out[3])
{
    if (!dev || !Readable(dev + AUD_LISTENERS_GT, 12)) return false;
    unsigned char* d = *(unsigned char**)(dev + AUD_LISTENERS_GT);
    int n = *(int*)(dev + AUD_LISTENERS_GT + 8);
    if (!d || i < 0 || i >= n || !Readable(d + i * AUD_TRANSFORM_SIZE, AUD_TRANSFORM_SIZE)) return false;
    memcpy(out, d + i * AUD_TRANSFORM_SIZE + 0x10, 12);
    return true;
}
static void AudioListenersTick(void* pc, void* const* human, float dt)
{
    static int state = 0;   // 0 = not checked, 1 = ready, -1 = not available
    if (state == 0)
    {
        static const unsigned char kSet[] = {0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x08, 0x01, 0x00, 0x00};   // mov r11, rsp; sub rsp, 108h
        static const unsigned char kDev[] = {0x48, 0x83, 0xEC, 0x28, 0x4C, 0x8B, 0x15};                     // sub rsp, 28h; mov r10, [rip+..]
        bool okSet = AudCodeMatches(RVA_AUDIO_SET_LISTENER, kSet, sizeof(kSet));
        bool okDev = AudCodeMatches(RVA_WORLD_AUDIO_DEVICE, kDev, sizeof(kDev));
        state = okSet && okDev ? 1 : -1;
        if (state == 1)
        {
            g_AudSetListener = (AudSetListener_t)(g_Base + RVA_AUDIO_SET_LISTENER);
            g_AudWorldDevice = (AudWorldDevice_t)(g_Base + RVA_WORLD_AUDIO_DEVICE);
        }
        CoopLog("AUDIO LISTENERS: %s (%s build; SetListener code %s, GetAudioDevice code %s) - SoundAroundPlayers=%d",
            state == 1 ? "ready" : "NOT available - log and extra listeners off", GameBuildName(),
            okSet ? "found" : "DIFFERENT", okDev ? "found" : "DIFFERENT", g_Cfg.soundAroundPlayers ? 1 : 0);
    }
    if (state != 1 || !pc) return;

    void** vt = Readable(pc, 8) ? *(void***)pc : nullptr;
    void* world = (vt && Readable(vt + 0x140 / 8, 8)) ? ((void* (*)(void*))vt[0x140 / 8])(pc) : nullptr;   // UObject::GetWorld
    unsigned char* dev = world ? (unsigned char*)g_AudWorldDevice(world) : nullptr;
    if (!dev) return;

    // where each extra listener goes this frame (player 2 -> 1, player 3 -> 2)
    bool on = g_Cfg.soundAroundPlayers && !g_InCutscene && !g_GamePaused;
    static bool wasOn = false;
    static int extraUsed = 0;   // how many extra listener slots this build has created (they can't be removed)
    if (on || (wasOn && extraUsed > 0))
    {
        float l0[3];
        if (AudListenerLoc(dev, 0, l0))
        {
            int want = on ? 2 : extraUsed;   // switching off: put the ones already made back on listener 0
            for (int i = 1; i <= want; ++i)
            {
                AudTransform tr = {};
                AudRotToQuat(g_GameCamRot, tr.q);
                tr.s[0] = tr.s[1] = tr.s[2] = 1.f;
                float p[3];
                if (on && human[i - 1] && ActorLoc(human[i - 1], p)) { tr.t[0] = p[0]; tr.t[1] = p[1]; tr.t[2] = p[2] + AUD_EAR_HEIGHT; }
                else { tr.t[0] = l0[0]; tr.t[1] = l0[1]; tr.t[2] = l0[2]; }
                g_AudSetListener(dev, world, i, &tr, dt);
            }
            if (want > extraUsed) extraUsed = want;
        }
        if (on != wasOn) CoopLog("AUDIO LISTENERS: extra listeners %s", on ? "ON - sounds around players 2 / 3 (listener 1 at player 2, 2 at player 3)"
            : "OFF - put back on listener 0 (no effect)");
        wasOn = on;
    }

    // the log: only when a count changes (start-up, switched on, a new level)
    static int lastGt = -2, lastAt = -2;
    int nGt = AudListenerCount(dev, AUD_LISTENERS_GT), nAt = AudListenerCount(dev, AUD_LISTENERS_AT);
    if (nGt != lastGt || nAt != lastAt)
    {
        CoopLog("AUDIO LISTENERS: %d on the game thread, %d on the audio thread", nGt, nAt);
        lastGt = nGt; lastAt = nAt;
    }
}
