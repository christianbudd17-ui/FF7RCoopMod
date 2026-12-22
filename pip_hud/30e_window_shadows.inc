// SHADOWS IN THE WINDOWS (d1.16 - d1.18, 2026-12-21). The author: "It looks like shadows to me. We don't have them ... none for
// the railing on the tifa window"; d1.17 test: "Shadow test B fixed it" = the two changes below TOGETHER (one alone: nothing).
//
// RE (Steam exe; the code is the same in the Epic exe). A window is a "scene capture", and the game's renderer drops the
// environment lights' shadows from those in two places:
//  1. The environment's lights are the game's "field lights" (light + 0x7C bit 0x10). The whole-scene shadow of a light
//     (0x25F1EB0) skips a view for them when the view's byte + 0xC0D is set (0x25F2098). It comes from the view's start values
//     (+ 0x225, 0x3209B87); player 1's is set every frame (0x3018A26), a capture's (0x25B6ECD ff.) NEVER - leftover from the
//     stack, seen as 1. Fix: the three writes at 0x25B7006 (24 bytes: dword + 0x220 = 0, byte + 0x224 = 0, byte + 0x226 = 1)
//     become dword + 0x220 = 0, dword + 0x224 = 0x00010000 (= the same + 0x225 = 0), nop.
//  2. A view marked as a capture (byte + 0xC02 = 1, set at 0x25B7297) doesn't use the stored shadow maps (0x25F2202): its shadows
//     go the uncached way (mode 2 in the d1.17 log), and those never show up in the picture. Fix: the mark is 0, so the window
//     gets the stored shadow maps + the moving things' (modes 1 / 0), like player 1's view.
//     The mark's other uses (all checked): preshadow cache 0x25EF674 / 0x25EF911, flat mirror surfaces 0x25C0DF8, scene
//     target sizes 0x2540CA0, the final copy 0x223F303, 100 % render size 0x321026B (stays 100 %: the window's
//     ScreenPercentage show flag is off).
// Both only while a window shows - the game's own captures (if any) are left alone the rest of the time. No addresses in the
// bytes; checked first, both or none. In memory only, on the game thread (as this tick and the captures' setup).
static const unsigned char kCapInitGame[24] = {0xC7, 0x85, 0x30, 0x03, 0, 0, 0, 0, 0, 0,  0xC6, 0x85, 0x34, 0x03, 0, 0, 0,  0xC6, 0x85, 0x36, 0x03, 0, 0, 1};
static const unsigned char kCapInitFix[24]  = {0xC7, 0x85, 0x30, 0x03, 0, 0, 0, 0, 0, 0,  0xC7, 0x85, 0x34, 0x03, 0, 0, 0, 0, 1, 0,  0x0F, 0x1F, 0x40, 0x00};
static const unsigned char kCapMarkGame[8]  = {0x41, 0xC6, 0x85, 0x02, 0x0C, 0x00, 0x00, 0x01};
static const unsigned char kCapMarkFix[8]   = {0x41, 0xC6, 0x85, 0x02, 0x0C, 0x00, 0x00, 0x00};
static void WindowShadowTick()   // main tick
{
    static int state = 0;   // 0 not looked at yet, 1 the game's own, 2 fix on, -1 not possible
    static int logs = 0;
    bool want = AnyWindowShowing();
    if (state < 0 || (state != 2 && !want) || (state == 2 && want)) return;
    unsigned char* a = (unsigned char*)(g_Base + 0x25B7006);
    unsigned char* b = (unsigned char*)(g_Base + 0x25B7297);
    bool on = state == 2;
    if (!Readable(a, 24) || !Readable(b, 8) || memcmp(a, on ? kCapInitFix : kCapInitGame, 24) != 0 || memcmp(b, on ? kCapMarkFix : kCapMarkGame, 8) != 0)
    {
        state = -1; CoopLog("WINSHADOW: the game's code isn't as expected - the windows stay without the environment's shadows"); return;
    }
    static const size_t len = 0x25B7297 + 8 - 0x25B7006;   // one stretch of code
    DWORD old;
    if (!VirtualProtect(a, len, PAGE_EXECUTE_READWRITE, &old)) { state = -1; CoopLog("WINSHADOW: the code page can't be written (error %lu)", GetLastError()); return; }
    memcpy(a, want ? kCapInitFix : kCapInitGame, 24);
    memcpy(b, want ? kCapMarkFix : kCapMarkGame, 8);
    VirtualProtect(a, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), a, len);
    state = want ? 2 : 1;
    if (++logs <= 6) CoopLog("WINSHADOW: %s", want ? "on - the windows get the environment's shadows" : "off - no window showing");
}
