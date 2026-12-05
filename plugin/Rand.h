#pragma once

// Rand (D-98): a random setting within musical ranges. It starts from Init, every control at its
// default, and moves only what shapes the space, each within its range below and only some of the
// time, so that one press is one idea rather than everything at once. Levels, safety and routing
// are never touched: the trims, Dry/Wet, the ceiling, the guard, bass mono, Keep Level, Field
// Select, solo, and what starts the envelopes. Proposed ranges, for John's ears.
//
// Values are in each control's own units, as its text box shows them; menus by their place in
// the list, from 0 (as in Presets.h).

namespace px::rand {

struct Range
{
    const char* id;
    float lo, hi;
    float chance;       // how often it is moved from its default, 0 to 1
    bool whole;         // a menu or a step: a whole number
};

inline constexpr Range kAll[] {
    // Where: the Axis, more often than not.
    { "macro.axis",         -100.0f, 100.0f, 0.6f, false },
    { "below.mode",            0.0f,   1.0f, 0.5f, true  },

    // The field: width, the decorrelator, the bands and where they sit.
    { "width.mode",            0.0f,   2.0f, 0.3f, true  },
    { "width.low",            70.0f, 120.0f, 0.4f, false },
    { "width.mid",            80.0f, 170.0f, 0.7f, false },
    { "width.high",           90.0f, 180.0f, 0.7f, false },
    { "decorr.low",            0.0f,  30.0f, 0.3f, false },
    { "decorr.mid",            0.0f,  80.0f, 0.5f, false },
    { "decorr.high",           0.0f, 100.0f, 0.5f, false },
    { "decorr.haas",           0.0f,  12.0f, 0.2f, false },
    { "split.lowMid",        100.0f, 300.0f, 0.3f, false },
    { "split.midHigh",      2000.0f, 6000.0f, 0.3f, false },
    { "pan.low",             -20.0f,  20.0f, 0.2f, false },
    { "pan.mid",             -40.0f,  40.0f, 0.3f, false },
    { "pan.high",            -50.0f,  50.0f, 0.3f, false },
    { "pan.lfoDepth.low",      0.0f,  30.0f, 0.2f, false },
    { "pan.lfoDepth.mid",      0.0f,  70.0f, 0.25f, false },
    { "pan.lfoDepth.high",     0.0f,  80.0f, 0.25f, false },
    { "pan.lfoRate",           2.0f,   6.0f, 0.4f, true  },
    { "pan.lfoShape",          0.0f,   2.0f, 0.3f, true  },

    // Distance and the room.
    { "dist.low",              0.0f,  50.0f, 0.3f, false },
    { "dist.mid",              0.0f,  50.0f, 0.35f, false },
    { "dist.high",             0.0f,  50.0f, 0.35f, false },
    { "dist.air",             50.0f, 200.0f, 0.3f, false },
    { "space.send.low",        0.0f,  40.0f, 0.4f, false },
    { "space.send.mid",        0.0f,  50.0f, 0.5f, false },
    { "space.send.high",       0.0f,  50.0f, 0.5f, false },
    { "space.size.a",         10.0f,  90.0f, 0.5f, false },
    { "space.size.b",         10.0f,  90.0f, 0.5f, false },
    { "space.decay.a",         0.5f,   5.0f, 0.5f, false },
    { "space.decay.b",         0.5f,   5.0f, 0.5f, false },
    { "space.damp.a",       3000.0f, 12000.0f, 0.4f, false },
    { "space.damp.b",       3000.0f, 12000.0f, 0.4f, false },
    { "space.predelay.a",      0.0f,  60.0f, 0.4f, false },
    { "space.predelay.b",      0.0f,  60.0f, 0.4f, false },
    { "space.link",            0.0f, 100.0f, 0.3f, false },
    { "space.morph",         -60.0f,  60.0f, 0.3f, false },
    { "space.width",          60.0f, 180.0f, 0.3f, false },

    // The delay and the shimmer, from the left, the centre and the right.
    { "delay.left",            0.0f,  50.0f, 0.2f, false },
    { "delay.centre",          0.0f,  40.0f, 0.2f, false },
    { "delay.right",           0.0f,  50.0f, 0.2f, false },
    { "delay.time",            3.0f,   9.0f, 0.5f, true  },
    { "delay.feedback",       10.0f,  60.0f, 0.5f, false },
    { "delay.tone",         3000.0f, 12000.0f, 0.4f, false },
    { "delay.width",          60.0f, 180.0f, 0.3f, false },
    { "shimmer.left",          0.0f,  40.0f, 0.15f, false },
    { "shimmer.centre",        0.0f,  40.0f, 0.15f, false },
    { "shimmer.right",         0.0f,  40.0f, 0.15f, false },
    { "shimmer.interval",      4.0f,   5.0f, 0.3f, true  },
    { "shimmer.amount",       20.0f,  70.0f, 0.4f, false },
    { "shimmer.feedback",     20.0f,  60.0f, 0.4f, false },

    // The duck and the transient shaper.
    { "duck.amount",           0.0f,  50.0f, 0.25f, false },
    { "trans.attack",        -40.0f,  40.0f, 0.2f, false },
    { "trans.sustain",       -40.0f,  40.0f, 0.2f, false },

    // The texture bed, now and then, and quietly.
    { "tex.level",           -45.0f, -25.0f, 0.2f, false },
    { "tex.type",              0.0f,   3.0f, 0.5f, true  },
    { "tex.band",              0.0f,   4.0f, 0.4f, true  },
    { "tex.width",            80.0f, 200.0f, 0.5f, false },
    { "tex.duck",              0.0f,  60.0f, 0.5f, false },

    // The granular cloud, now and then; its pitch and Freeze stay as they are.
    { "grain.mix",            20.0f,  60.0f, 0.2f, false },
    { "grain.size",           40.0f, 400.0f, 0.5f, false },
    { "grain.density",         4.0f,  30.0f, 0.5f, false },
    { "grain.spread",          0.0f,  80.0f, 0.5f, false },
    { "grain.scale",           0.0f,   4.0f, 0.5f, true  },
    { "grain.position",        0.0f,  80.0f, 0.5f, false },
    { "grain.panSpread",      20.0f, 100.0f, 0.5f, false },
    { "grain.reverse",         0.0f,  60.0f, 0.5f, false },
    { "grain.shape",           0.0f,   1.0f, 0.5f, true  },
    { "grain.timing",          0.0f, 100.0f, 0.5f, false },
    { "grain.room",            0.0f,  60.0f, 0.4f, false },

    // The field envelopes, now and then, on the sound's own hits.
    { "env.width.amount",    -60.0f,  80.0f, 0.15f, false },
    { "env.pan.amount",      -50.0f,  50.0f, 0.1f, false },
    { "env.dist.amount",     -40.0f,  60.0f, 0.1f, false },
    { "env.tex.amount",      -60.0f,  60.0f, 0.1f, false },
    { "env.width.a",           1.0f, 200.0f, 0.5f, false },
    { "env.width.d",          50.0f, 800.0f, 0.5f, false },
    { "env.width.s",           0.0f, 100.0f, 0.5f, false },
    { "env.width.r",         100.0f, 2000.0f, 0.5f, false },
    { "env.pan.a",             1.0f, 200.0f, 0.5f, false },
    { "env.pan.d",            50.0f, 800.0f, 0.5f, false },
    { "env.pan.s",             0.0f, 100.0f, 0.5f, false },
    { "env.pan.r",           100.0f, 2000.0f, 0.5f, false },
    { "env.dist.a",            1.0f, 200.0f, 0.5f, false },
    { "env.dist.d",           50.0f, 800.0f, 0.5f, false },
    { "env.dist.s",            0.0f, 100.0f, 0.5f, false },
    { "env.dist.r",          100.0f, 2000.0f, 0.5f, false },
    { "env.tex.a",             1.0f, 200.0f, 0.5f, false },
    { "env.tex.d",            50.0f, 800.0f, 0.5f, false },
    { "env.tex.s",             0.0f, 100.0f, 0.5f, false },
    { "env.tex.r",           100.0f, 2000.0f, 0.5f, false },
};

// Never moved by Rand: levels, safety and routing.
inline constexpr const char* kNever[] {
    "in.trim", "out.trim", "out.mix", "out.limit", "out.corrGuard", "out.bassMono", "axis.level",
    "out.parallel", "split.solo", "env.trigger", "env.sens",
};

} // namespace px::rand
