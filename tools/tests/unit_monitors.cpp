// f1.154: the monitors layout maths (pip_hud/30c MonitorRegions) - which part of the canvas each player gets.
// Build: x86_64-w64-mingw32-g++-posix -O1 -static -o t.exe tools/tests/unit_monitors.cpp ; WINEDEBUG=-all wine t.exe
// (plain g++ works too - the function is pure maths)
#define COOP_UNIT_TEST 1
#include <cstdio>
#include <cwchar>
#ifndef _WIN32
#define _wcsicmp wcscasecmp   // plain g++ on Linux
#endif
#include "../../pip_hud/30c_monitors.inc"
static int fails = 0;
static void Exp(const char* what, float r[4], float x, float y, float w, float h)
{
    bool ok = r[0] == x && r[1] == y && r[2] == w && r[3] == h;
    if (!ok) { ++fails; printf("FAIL %s: got %.0f,%.0f %.0fx%.0f want %.0f,%.0f %.0fx%.0f\n", what, r[0], r[1], r[2], r[3], x, y, w, h); }
}
int main()
{
    float o[3][4];
    {   // 1: two 1080p monitors, main on the left, window over both, canvas = window
        MonRect m[2] = {{0, 0, 1920, 1080, true}, {1920, 0, 1920, 1080, false}};
        int u = MonitorRegions(m, 2, 0, 0, 3840, 1080, 3840, 1080, 0, true, true, o);
        if (u != 2) { ++fails; printf("FAIL 1 used %d\n", u); }
        Exp("1 P1", o[0], 0, 0, 1920, 1080); Exp("1 P2 columns", o[1], 1920, 0, 960, 1080); Exp("1 P3 columns", o[2], 2880, 0, 960, 1080);
        MonitorRegions(m, 2, 0, 0, 3840, 1080, 3840, 1080, 1, true, true, o);
        Exp("1 P2 rows", o[1], 1920, 0, 1920, 540); Exp("1 P3 rows", o[2], 1920, 540, 1920, 540);
        MonitorRegions(m, 2, 0, 0, 3840, 1080, 3840, 1080, 0, true, false, o);
        Exp("1 P2 alone", o[1], 1920, 0, 1920, 1080); Exp("1 P3 off", o[2], 0, 0, 0, 0);
        MonitorRegions(m, 2, 0, 0, 3840, 1080, 3840, 1080, 0, false, true, o);
        Exp("1 P3 alone", o[2], 1920, 0, 1920, 1080); Exp("1 P2 off", o[1], 0, 0, 0, 0);
    }
    {   // 2: main monitor on the RIGHT (the left one at -1920)
        MonRect m[2] = {{-1920, 0, 1920, 1080, false}, {0, 0, 1920, 1080, true}};
        MonitorRegions(m, 2, -1920, 0, 3840, 1080, 3840, 1080, 0, true, true, o);
        Exp("2 P1", o[0], 1920, 0, 1920, 1080); Exp("2 P2", o[1], 0, 0, 960, 1080); Exp("2 P3", o[2], 960, 0, 960, 1080);
    }
    {   // 3: three monitors, main in the middle
        MonRect m[3] = {{0, 0, 1920, 1080, true}, {1920, 0, 1920, 1080, false}, {-1920, 0, 1920, 1080, false}};
        int u = MonitorRegions(m, 3, -1920, 0, 5760, 1080, 5760, 1080, 0, true, true, o);
        if (u != 3) { ++fails; printf("FAIL 3 used %d\n", u); }
        Exp("3 P1 middle", o[0], 1920, 0, 1920, 1080); Exp("3 P2 left", o[1], 0, 0, 1920, 1080); Exp("3 P3 right", o[2], 3840, 0, 1920, 1080);
        MonitorRegions(m, 3, -1920, 0, 5760, 1080, 5760, 1080, 0, true, false, o);
        Exp("3 P3 off", o[2], 0, 0, 0, 0); Exp("3 P2 still left", o[1], 0, 0, 1920, 1080);
    }
    {   // 4: the game renders at a smaller canvas (render scale): regions scale with it
        MonRect m[2] = {{0, 0, 1920, 1080, true}, {1920, 0, 1920, 1080, false}};
        MonitorRegions(m, 2, 0, 0, 3840, 1080, 2560, 720, 0, true, false, o);
        Exp("4 P1 scaled", o[0], 0, 0, 1280, 720); Exp("4 P2 scaled", o[1], 1280, 0, 1280, 720);
    }
    {   // 5: the window on one monitor only -> no monitors layout
        MonRect m[2] = {{0, 0, 1920, 1080, true}, {1920, 0, 1920, 1080, false}};
        int u = MonitorRegions(m, 2, 0, 0, 1920, 1080, 1920, 1080, 0, true, true, o);
        if (u != 1) { ++fails; printf("FAIL 5 used %d (want 1)\n", u); }
    }
    {   // 6: main monitor not covered by the window (window over the two others) -> the leftmost covered is player 1's
        MonRect m[3] = {{0, 0, 1920, 1080, true}, {1920, 0, 1920, 1080, false}, {3840, 0, 1920, 1080, false}};
        MonitorRegions(m, 3, 1920, 0, 3840, 1080, 3840, 1080, 0, true, true, o);
        Exp("6 P1 leftmost", o[0], 0, 0, 1920, 1080); Exp("6 P2", o[1], 1920, 0, 960, 1080);
    }
    {   // 7: different heights (a 1440p main + a 1080p second, tops aligned): regions clipped to the drawing area
        MonRect m[2] = {{0, 0, 2560, 1440, true}, {2560, 0, 1920, 1080, false}};
        MonitorRegions(m, 2, 0, 0, 4480, 1440, 4480, 1440, 0, true, false, o);
        Exp("7 P1", o[0], 0, 0, 2560, 1440); Exp("7 P2", o[1], 2560, 0, 1920, 1080);
    }
    {   // 8 (d1.9, the reported setup): an ultrawide 3440x1440 main in the middle, a 1080p monitor each side, bottoms lined up
        // (side monitors 360 lower). The window covers the box around all three: -1920,0 7280x1440.
        MonRect m[3] = {{0, 0, 3440, 1440, true}, {-1920, 360, 1920, 1080, false}, {3440, 360, 1920, 1080, false}};
        int u = MonitorRegions(m, 3, -1920, 0, 7280, 1440, 7280, 1440, 0, true, true, o);
        if (u != 3) { ++fails; printf("FAIL 8 used %d\n", u); }
        Exp("8 P1 ultrawide", o[0], 1920, 0, 3440, 1440); Exp("8 P2 left", o[1], 0, 360, 1920, 1080); Exp("8 P3 right", o[2], 5360, 360, 1920, 1080);
        int a[3] = {-1, 2, 1};   // picked: player 2 right, player 3 left
        MonitorRegions(m, 3, -1920, 0, 7280, 1440, 7280, 1440, 0, true, true, o, a);
        Exp("8 P2 picked right", o[1], 5360, 360, 1920, 1080); Exp("8 P3 picked left", o[2], 0, 360, 1920, 1080);
        int b[3] = {1, -1, -1};   // player 1 on the left 1080p monitor, 2 / 3 Auto
        MonitorRegions(m, 3, -1920, 0, 7280, 1440, 7280, 1440, 0, true, true, o, b);
        Exp("8 P1 picked left", o[0], 0, 360, 1920, 1080); Exp("8 P2 auto = ultrawide", o[1], 1920, 0, 3440, 1440); Exp("8 P3 auto = right", o[2], 5360, 360, 1920, 1080);
        int c[3] = {-1, 1, 1};   // players 2 and 3 both picked the left monitor -> they share it (rows)
        MonitorRegions(m, 3, -1920, 0, 7280, 1440, 7280, 1440, 1, true, true, o, c);
        Exp("8 P2 share top", o[1], 0, 360, 1920, 540); Exp("8 P3 share bottom", o[2], 0, 900, 1920, 540);
        MonitorRegions(m, 3, -1920, 0, 7280, 1440, 7280, 1440, 1, false, true, o, c);   // only player 3 in: the whole monitor
        Exp("8 P3 alone on shared pick", o[2], 0, 360, 1920, 1080); Exp("8 P2 off", o[1], 0, 0, 0, 0);
        int d[3] = {-1, 0, 7};   // player 2 picked player 1's monitor, player 3 a monitor not connected -> both Auto
        MonitorRegions(m, 3, -1920, 0, 7280, 1440, 7280, 1440, 0, true, true, o, d);
        Exp("8 P2 bad pick -> auto left", o[1], 0, 360, 1920, 1080); Exp("8 P3 bad pick -> auto right", o[2], 5360, 360, 1920, 1080);
    }
    {   // 9: stacked - a 1080p monitor above the main one
        MonRect m[2] = {{0, 0, 1920, 1080, true}, {0, -1080, 1920, 1080, false}};
        MonitorRegions(m, 2, 0, -1080, 1920, 2160, 1920, 2160, 0, true, true, o);
        Exp("9 P1 bottom", o[0], 0, 1080, 1920, 1080); Exp("9 P2 top left half", o[1], 0, 0, 960, 1080); Exp("9 P3 top right half", o[2], 960, 0, 960, 1080);
    }
    {   // 10: four monitors, players 2 / 3 Auto - the fourth stays empty (black cover); a pick for player 3 on the fourth
        MonRect m[4] = {{0, 0, 1920, 1080, true}, {1920, 0, 1920, 1080, false}, {3840, 0, 1920, 1080, false}, {5760, 0, 1920, 1080, false}};
        int u = MonitorRegions(m, 4, 0, 0, 7680, 1080, 7680, 1080, 0, true, true, o);
        if (u != 4) { ++fails; printf("FAIL 10 used %d\n", u); }
        Exp("10 P2", o[1], 1920, 0, 1920, 1080); Exp("10 P3", o[2], 3840, 0, 1920, 1080);
        int a[3] = {-1, -1, 3};
        MonitorRegions(m, 4, 0, 0, 7680, 1080, 7680, 1080, 0, true, true, o, a);
        Exp("10 P2 auto", o[1], 1920, 0, 1920, 1080); Exp("10 P3 picked 4th", o[2], 5760, 0, 1920, 1080);
    }
    {   // 11: monitor names (MonitorByName)
        MonRect m[2] = {{0, 0, 1920, 1080, true, L"\\\\.\\DISPLAY1"}, {1920, 0, 1920, 1080, false, L"\\\\.\\DISPLAY2"}};
        if (MonitorByName(m, 2, L"\\\\.\\display2") != 1 || MonitorByName(m, 2, L"\\\\.\\DISPLAY3") != -1 || MonitorByName(m, 2, L"") != -1)
        { ++fails; printf("FAIL 11 MonitorByName\n"); }
    }
    {   // 12 (d1.9): the window spans only the monitors the players use - 4 monitors in a row: monitor 4 left out
        MonRect m[4] = {{0, 0, 1920, 1080, true}, {1920, 0, 1920, 1080, false}, {3840, 0, 1920, 1080, false}, {5760, 0, 1920, 1080, false}};
        int sp[4], u = MonitorSpanUsed(m, 4, nullptr, 0, sp);
        if (u != 3 || sp[0] != 0 || sp[1] != 0 || sp[2] != 5760 || sp[3] != 1080) { ++fails; printf("FAIL 12 auto span %d: %d,%d,%d,%d\n", u, sp[0], sp[1], sp[2], sp[3]); }
        int a[3] = {3, 2, -1};   // P1 on the far right, P2 the 3rd, P3 Auto = the first free left to right = monitor 1 -> spans everything
        u = MonitorSpanUsed(m, 4, a, 0, sp);
        if (u != 3 || sp[0] != 0 || sp[2] != 7680) { ++fails; printf("FAIL 12 picked span %d: %d,%d,%d,%d\n", u, sp[0], sp[1], sp[2], sp[3]); }
        int b[3] = {2, 3, 3};    // P1 3rd, P2 + P3 share the 4th -> monitors 3 + 4 only
        u = MonitorSpanUsed(m, 4, b, 0, sp);
        if (u != 2 || sp[0] != 3840 || sp[2] != 7680 || sp[3] != 1080) { ++fails; printf("FAIL 12 shared span %d: %d,%d,%d,%d\n", u, sp[0], sp[1], sp[2], sp[3]); }
    }
    {   // 13: ultrawide main + two 1080p side by side + a 1080p ABOVE the ultrawide (the author's dad's kind of setup)
        MonRect m[4] = {{0, 0, 3440, 1440, true}, {-1920, 360, 1920, 1080, false}, {3440, 360, 1920, 1080, false}, {760, -1080, 1920, 1080, false}};
        int sp[4], u = MonitorSpanUsed(m, 4, nullptr, 0, sp);
        // Auto: P2 / P3 = the next free left to right (then top to bottom): left 1080p (-1920), then the one above (x 760)
        if (u != 3 || sp[0] != -1920 || sp[1] != -1080 || sp[2] != 3440 || sp[3] != 1440) { ++fails; printf("FAIL 13 auto span %d: %d,%d,%d,%d\n", u, sp[0], sp[1], sp[2], sp[3]); }
        int a[3] = {0, 1, 2};    // picked: the three in a row -> the one above is left out
        u = MonitorSpanUsed(m, 4, a, 0, sp);
        if (u != 3 || sp[0] != -1920 || sp[1] != 0 || sp[2] != 5360 || sp[3] != 1440) { ++fails; printf("FAIL 13 picked span %d: %d,%d,%d,%d\n", u, sp[0], sp[1], sp[2], sp[3]); }
    }
    printf(fails ? "%d FAILED\n" : "ALL OK\n", fails);
    return fails != 0;
}
