// Saves the standby tuning and auto-dim as one short string in NVS. Pure, so the host tests cover it.
// Format: "1;<enabled>;<pace*100>;<look>;<drift>;<glance>;<home>;<lookAround>;<gesture>;<face>;<autoDim>[;<nightDim>[;<quiet>]]"
#pragma once
#include "idle_params.h"
#include <cstdio>
#include <string>

namespace stackchan {

struct Behaviour {
    IdleParams idle;
    bool autoDim = true;
    bool nightDim = true;  // dim the screen between 21:00 and 07:00
    bool quiet = false;    // no-talking mode after 2 minutes without interaction
};

inline std::string encodeBehaviour(const Behaviour& b)
{
    char s[120];
    snprintf(s, sizeof s, "1;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d", b.idle.enabled ? 1 : 0, (int)(b.idle.pace * 100.0f + 0.5f),
             b.idle.look, b.idle.drift, b.idle.glance, b.idle.home, b.idle.lookAround, b.idle.gesture, b.idle.face,
             b.autoDim ? 1 : 0, b.nightDim ? 1 : 0, b.quiet ? 1 : 0);
    return s;
}

// A bad or foreign string gives the defaults, never a half-read mix.
inline Behaviour decodeBehaviour(const std::string& s)
{
    int v, en, pace, l, d, g, h, la, ge, f, ad, nd = 1, qu = 0;
    char tail;
    int n = sscanf(s.c_str(), "%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d%c", &v, &en, &pace, &l, &d, &g, &h, &la, &ge, &f,
                   &ad, &nd, &qu, &tail);
    if (n != 13) {  // older forms: without the quiet option, then also without the night option
        qu = 0;
        n  = sscanf(s.c_str(), "%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d%c", &v, &en, &pace, &l, &d, &g, &h, &la, &ge, &f,
                    &ad, &nd, &tail);
        if (n != 12) {
            nd = 1;
            if (sscanf(s.c_str(), "%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d%c", &v, &en, &pace, &l, &d, &g, &h, &la, &ge, &f,
                       &ad, &tail) != 11)
                return Behaviour{};
        }
    }
    if (v != 1) return Behaviour{};
    Behaviour b;
    b.idle.enabled    = en != 0;
    b.idle.pace       = clampPace(pace / 100.0f);
    b.idle.look       = clampWeight(l);
    b.idle.drift      = clampWeight(d);
    b.idle.glance     = clampWeight(g);
    b.idle.home       = clampWeight(h);
    b.idle.lookAround = clampWeight(la);
    b.idle.gesture    = clampWeight(ge);
    b.idle.face       = clampWeight(f);
    b.autoDim         = ad != 0;
    b.nightDim        = nd != 0;
    b.quiet           = qu != 0;
    return b;
}

}  // namespace stackchan
