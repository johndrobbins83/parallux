#pragma once

// One line per parameter: permanent ID, display name, and the one-line
// description that feeds the hover help, the screen-reader label and later the
// manual (playbook, "Parameter list"). IDs never change once a build has been
// shared (session rule 4); display names and descriptions may.

namespace px::param {

struct Info { const char* id; const char* name; const char* description; };

inline constexpr Info axis      { "macro.axis",    "Axis",
    "Where the sound is. Below 0 it goes under, into the Below Place. 0 is Land, as set. Above, Sky at +33, Space at +66 and Heaven at +100. Moved to or past Land by hand, it puts Shimmer/Texture, Grains and Brightness back." };
// The front panel's macros (Stage F-1, from wireframe 1). Each scales what the Advanced pages set,
// so at its default the plugin sounds exactly as those pages say.
inline constexpr Info macroWidth   { "macro.width",   "Width",
    "Widens or narrows all three bands at once, from where the Field page sets them. 100% leaves them as they are, 0% is mono, 200% twice as wide." };
inline constexpr Info macroDepth   { "macro.depth",   "Depth",
    "Moves all three bands farther away at once, from where the Field page sets them. 0% leaves them where they are; 100% is as far as they go." };
inline constexpr Info macroShimTex { "macro.shimtex", "Shimmer/Texture Scale",
    "Scales the shimmer and the texture bed the Advanced pages set. 100% is as set, 0% is neither." };
inline constexpr Info bright { "tone.bright", "Brightness",
    "Turns the top of the whole sound up or down, above about 2.5 kHz: +100% is 8 dB brighter, -100% 8 dB darker, 0% untouched." };
inline constexpr Info shine { "macro.shine", "Shimmer/Texture",
    "Brings in a wide, climbing shimmer and a faint bed of texture; 0% adds nothing. The Advanced dials it moves show how much, and one you turn there stays put." };
inline constexpr Info inTrim    { "in.trim",       "Input Trim",
    "Level into the plugin, in dB." };
inline constexpr Info outTrim   { "out.trim",      "Output Trim",
    "Level out of the plugin, in dB." };
inline constexpr Info parallel  { "out.parallel",  "Field Select",
    "Which half of the field the main output carries: both, the left only or the right only. Two copies on two mixer tracks, one Left and one Right, split the field where a host will not route OUT 2 and OUT 3, which always carry the left and the right." };
inline constexpr Info mix       { "out.mix",       "Dry/Wet",
    "Blend between the untouched input and the processed sound." };

// Phase 1, and the bands from Phase 2. In Phase 1 the mid band's IDs drove the
// whole signal, so a project saved then loads with low and high copied from mid
// (D-36).
inline constexpr Info widthMode { "width.mode",    "Width Mode",
    "Classic scales the width already there; 180 lifts it to full left-right separation; Ultra adds new width to mono sources." };
inline constexpr Info width     { "width.mid",     "Mid Width",
    "Stereo width of the middle band. 100% leaves it as it is, 0% is mono, 200% is twice as wide. The mono fold keeps its level." };
inline constexpr Info widthLow  { "width.low",     "Low Width",
    "Stereo width of the low band, below the low-mid crossover. 100% leaves it as it is, 0% is mono." };
inline constexpr Info widthHigh { "width.high",    "High Width",
    "Stereo width of the high band, above the mid-high crossover. 100% leaves it as it is, 0% is mono." };
inline constexpr Info decorr    { "decorr.mid",    "Mid Decorr",
    "Ultra mode only. Makes width in the middle band out of a mono source, with a phase-shifted copy that only reaches the sides." };
inline constexpr Info decorrLow { "decorr.low",    "Low Decorr",
    "Ultra mode only. Makes width in the low band out of a mono source." };
inline constexpr Info decorrHigh{ "decorr.high",   "High Decorr",
    "Ultra mode only. Makes width in the high band out of a mono source." };
inline constexpr Info lowMid    { "split.lowMid",  "Low-Mid Split",
    "Where the low band ends and the middle band begins. Heard only when the bands are set differently." };
inline constexpr Info midHigh   { "split.midHigh", "Mid-High Split",
    "Where the middle band ends and the high band begins. Heard only when the bands are set differently." };
inline constexpr Info solo      { "split.solo",    "Solo",
    "Plays one band alone, as it is being processed, so it can be set by ear. Saved with the project, so turn it off when done." };
inline constexpr Info haas      { "decorr.haas",   "Haas Offset",
    "Ultra mode only. Delays the added side signal by up to 25 ms, for a wider, roomier image." };
// The panner.
inline constexpr Info panLow    { "pan.low",       "Low Pan",
    "Moves the low band left or right. Panned fully to one side it is 3 dB quieter in mono." };
inline constexpr Info pan       { "pan.mid",       "Mid Pan",
    "Moves the middle band left or right. Panned fully to one side it is 3 dB quieter in mono." };
inline constexpr Info panHigh   { "pan.high",      "High Pan",
    "Moves the high band left or right. Panned fully to one side it is 3 dB quieter in mono." };
inline constexpr Info depthLow  { "pan.lfoDepth.low",  "Low Auto-Pan",
    "How far the auto-pan swings the low band either side of where it is panned." };
inline constexpr Info depth     { "pan.lfoDepth.mid",  "Mid Auto-Pan",
    "How far the auto-pan swings the middle band either side of where it is panned." };
inline constexpr Info depthHigh { "pan.lfoDepth.high", "High Auto-Pan",
    "How far the auto-pan swings the high band either side of where it is panned." };
inline constexpr Info lfoRate   { "pan.lfoRate",   "Auto-Pan Rate",
    "How long one auto-pan swing takes, in bars, when it is synced to the host." };
inline constexpr Info lfoHz     { "pan.lfoHz",     "Auto-Pan Speed",
    "How fast the auto-pan swings, in swings per second, when sync is off." };
inline constexpr Info lfoShape  { "pan.lfoShape",  "Auto-Pan Shape",
    "The auto-pan's movement: a smooth sine, a straight triangle, or random. Random repeats the same way every time the song plays." };
inline constexpr Info lfoSync   { "pan.lfoSync",   "Auto-Pan Sync",
    "On: the auto-pan follows the host's song position and tempo. Off: it runs at its own speed." };
inline constexpr Info bassMono  { "out.bassMono",  "Bass Mono",
    "Sums everything below this frequency to the centre. Off, the Axis does it at 120 Hz as it leaves Land, so the width stays out of the bass." };
inline constexpr Info corrGuard { "out.corrGuard", "Correlation Guard",
    "Pulls the width back when the mono fold starts to cancel. Soft allows more, Hard less." };
inline constexpr Info ceiling   { "out.limit",     "Output Ceiling",
    "No sample goes out above this level, in dB, though the wave between samples can. Does nothing while every other control is at its default." };

// Distance and the space engine. A is the left ear's room and B the right's.
inline constexpr Info distLow   { "dist.low", "Low Distance",
    "How far away the low band is, from in front of you to the horizon: it fades, dulls, and the room takes over. 0% leaves it untouched." };
inline constexpr Info dist      { "dist.mid", "Mid Distance",
    "How far away the middle band is, from in front of you to the horizon: it fades, dulls, and the room takes over. 0% leaves it untouched." };
inline constexpr Info distHigh  { "dist.high", "High Distance",
    "How far away the high band is, from in front of you to the horizon: it fades, dulls, and the room takes over. 0% leaves it untouched." };
inline constexpr Info air       { "dist.air", "Distance Air",
    "How much treble the air takes on the way. 100% is about what air does, 0% none. Does nothing while every Distance is 0%." };
inline constexpr Info horizon   { "dist.horizon", "Horizon",
    "How far away 100% Distance is. Further fades more, and makes the room bigger and longer, so it also changes what a Send sounds like." };
inline constexpr Info sendLow   { "space.send.low", "Low Send",
    "Sends the low band to the room, on top of what its Distance sends. The direct sound keeps its level." };
inline constexpr Info send      { "space.send.mid", "Mid Send",
    "Sends the middle band to the room, on top of what its Distance sends. The direct sound keeps its level." };
inline constexpr Info sendAll   { "", "Send",
    "How much goes to the reverb, all three bands together, on top of what their Distance sends. Each band has its own Send on the Field page." };
inline constexpr Info sendHigh  { "space.send.high", "High Send",
    "Sends the high band to the room, on top of what its Distance sends. The direct sound keeps its level." };
inline constexpr Info sizeA     { "space.size.a", "Size A",
    "How big room A is, the left ear's, at a Horizon of 71 m. With Link at 100% it sets both rooms." };
inline constexpr Info sizeB     { "space.size.b", "Size B",
    "How big room B is, the right ear's. Follows A as far as Link says." };
inline constexpr Info decayA    { "space.decay.a", "Decay A",
    "How long room A takes to fall 60 dB, at a Horizon of 71 m. With Link at 100% it sets both rooms." };
inline constexpr Info decayB    { "space.decay.b", "Decay B",
    "How long room B takes to fall 60 dB. Follows A as far as Link says." };
inline constexpr Info dampA     { "space.damp.a", "Damping A",
    "Above this, room A dies away more than twice as fast. Lower is darker. With Link at 100% it sets both rooms." };
inline constexpr Info dampB     { "space.damp.b", "Damping B",
    "Above this, room B dies away more than twice as fast. Lower is darker. Follows A as far as Link says." };
inline constexpr Info preA      { "space.predelay.a", "Pre-Delay A",
    "The gap before room A answers. With Link at 100% it sets both rooms." };
inline constexpr Info preB      { "space.predelay.b", "Pre-Delay B",
    "The gap before room B answers. Follows A as far as Link says." };
inline constexpr Info link      { "space.link", "Link",
    "How far room B follows room A. 100% is one room for both ears, 0% two of their own." };
inline constexpr Info morph     { "space.morph", "Morph",
    "In the middle each ear hears its own room. Towards A both hear room A, towards B both hear room B." };
inline constexpr Info spacePan  { "space.pan", "Room Pan",
    "Moves the room left or right, and only the room." };
inline constexpr Info spaceWidth{ "space.width", "Room Width",
    "Stereo width of the room alone. Over 100% it loses more in mono." };
inline constexpr Info spaceMix  { "space.mix", "Room Level",
    "How loud the room comes back. Nothing is heard until a Distance or a Send is up." };

// What the left, the centre and the right send to the three, and the delay and shimmer.
inline constexpr Info reverbL       { "reverb.left", "Reverb Left",
    "How much of the left side goes to the reverb, in the left ear. A mono sound has none." };
inline constexpr Info reverbC       { "reverb.centre", "Reverb Centre",
    "How much of what the two sides share goes to the reverb, in both ears. All of a mono sound is this." };
inline constexpr Info reverbR       { "reverb.right", "Reverb Right",
    "How much of the right side goes to the reverb, in the right ear. A mono sound has none." };
inline constexpr Info echoL         { "delay.left", "Delay Left",
    "How much of the left side goes to the delay, starting on the left. A mono sound has none: use Centre." };
inline constexpr Info echoC         { "delay.centre", "Delay Centre",
    "How much of what the two sides share goes to the delay. All of a mono sound is this." };
inline constexpr Info echoR         { "delay.right", "Delay Right",
    "How much of the right side goes to the delay, starting on the right. A mono sound has none: use Centre." };
inline constexpr Info haloL         { "shimmer.left", "Shimmer Left",
    "How much of the left side goes to the shimmer. A mono sound has none: use Centre." };
inline constexpr Info haloC         { "shimmer.centre", "Shimmer Centre",
    "How much of what the two sides share goes to the shimmer. All of a mono sound is this." };
inline constexpr Info haloR         { "shimmer.right", "Shimmer Right",
    "How much of the right side goes to the shimmer. A mono sound has none: use Centre." };
inline constexpr Info delayTime     { "delay.time", "Delay Time",
    "The time between echoes, in notes or bars of the host, when Delay Sync is on. Longer than 8 seconds it is halved until it fits." };
inline constexpr Info delayMs       { "delay.ms", "Delay Speed",
    "The time between echoes, in milliseconds, when Delay Sync is off." };
inline constexpr Info delaySync     { "delay.sync", "Delay Sync",
    "On: the echoes follow the host's tempo. Off: they keep their own time." };
inline constexpr Info delayFeedback { "delay.feedback", "Delay Feedback",
    "How much of each echo comes back as the next one." };
inline constexpr Info delayPing     { "delay.pingpong", "Ping-Pong",
    "How far each echo crosses to the other side. 0% stays where it is, 100% bounces from left to right." };
inline constexpr Info delayTone     { "delay.tone", "Delay Tone",
    "Each echo loses its treble above this, so every one is darker than the last." };
inline constexpr Info delayWidth    { "delay.width", "Delay Width",
    "Stereo width of the echoes alone. Over 100% they lose more in mono." };
inline constexpr Info delayPan      { "delay.pan", "Delay Pan",
    "Moves the echoes left or right, and only the echoes." };
inline constexpr Info shimAmount    { "shimmer.amount", "Shimmer Amount",
    "How much of the shimmer's tail is pitched and put back, so that it climbs. Heard when something is sent to the shimmer." };
inline constexpr Info shimInterval  { "shimmer.interval", "Shimmer Interval",
    "How far each pass is pitched, in semitones. +12, an octave up, stays in harmony; fourths and fifths thicken into a cloud on chords." };
inline constexpr Info shimFeedback  { "shimmer.feedback", "Shimmer Feedback",
    "How much the pitched sound is pitched again, for a longer climb." };
inline constexpr Info shimTone      { "shimmer.tone", "Shimmer Tone",
    "What is pitched is darker above this." };

// Underground and Underwater. All but the amount, the place, the slope and the edge are
// added to the place's own settings, which 0 leaves alone.
inline constexpr Info belowAmount { "below.amount", "Below Amount",
    "How far down the sound goes into the place. 0% is Land, and changes nothing." };
inline constexpr Info belowMode   { "below.mode", "Below Place",
    "Underground: mono, dark, pressed together. Underwater: wide, wet and drifting, with the sub in the middle." };
inline constexpr Info belowCutoff { "below.cutoff", "Below Cutoff",
    "Opens or closes the place's low-pass, in octaves. 0 is the place's own." };
inline constexpr Info belowSlope  { "below.slope", "Below Slope",
    "How steep the low-pass is, per octave. Place's own is 48 dB in both." };
inline constexpr Info belowReso   { "below.reso", "Below Resonance",
    "Added to the place's own resonance at the cutoff." };
inline constexpr Info belowWeight { "below.weight", "Below Weight",
    "Added to the place's own low weight, in dB." };
inline constexpr Info belowWeightAt { "below.weightFreq", "Below Weight Pitch",
    "Moves where the weight sits, in octaves." };
inline constexpr Info belowNarrow { "below.narrow", "Below Narrow",
    "Added to how far the place pulls the track's own sides in. Underground is fully mono; turn it down to keep some width." };
inline constexpr Info belowRing   { "below.comb", "Below Ring",
    "Added to the place's own ring, the body that answers on one pitch." };
inline constexpr Info belowRingAt { "below.combTune", "Below Ring Pitch",
    "Moves the pitch of the ring, in octaves." };
inline constexpr Info belowWarble { "below.warble", "Below Warble",
    "Added to the place's own slow drift in pitch. Neither place has any until near the bottom of the Axis." };
inline constexpr Info belowWarbleRate { "below.warbleRate", "Below Warble Speed",
    "Makes the warble slower or faster, in octaves." };
inline constexpr Info belowSmear  { "below.diffuse", "Below Smear",
    "Added to how far the place blurs the edges of the sound." };
inline constexpr Info belowRoom   { "below.room", "Below Room",
    "Added to the small sealed space of the place." };
inline constexpr Info belowDrive  { "below.drive", "Below Drive",
    "Added to the clipping at the end. Underground has a touch. Mono, and its loudness is kept. Underwater has none." };
inline constexpr Info belowEdge   { "below.edge", "Below Edge",
    "How sharp the drive's clipping is. 100% is hard." };
inline constexpr Info belowTone   { "below.tone", "Below Tone",
    "Moves the place's last low-pass, after the drive, in octaves." };
inline constexpr Info belowPress  { "below.press", "Below Press",
    "Added to how far the place squashes the hits down. Underground is pressed, Underwater is not. Nothing is turned up." };
inline constexpr Info belowWide   { "below.wide", "Below Wide",
    "Added to the place's own width, made even from a mono sound. Notes wander to different sides, and in mono none of it is there." };
inline constexpr Info belowChorus { "below.chorus", "Below Chorus",
    "Added to the place's own chorus, which makes water sound wet." };
inline constexpr Info belowChorusRate { "below.chorusRate", "Below Chorus Speed",
    "Makes the chorus slower or faster, in octaves." };
inline constexpr Info belowVast   { "below.vast", "Below Vastness",
    "Added to the place's own large, dark reverb. Underwater has some, Underground none." };
inline constexpr Info belowVastTime { "below.vastTime", "Below Vast Length",
    "Makes the large reverb shorter or longer, in octaves." };
inline constexpr Info belowDrift  { "below.drift", "Below Drift",
    "Added to how far the place's sound wanders from side to side." };
inline constexpr Info belowDriftRate { "below.driftRate", "Below Drift Speed",
    "Makes the drift and the width turn slower or faster, in octaves." };

inline constexpr Info belowSoft   { "below.soft", "Below Soften",
    "Added to how far the place holds back the attacks, before the low-pass. Nothing is turned up." };
inline constexpr Info belowLeak   { "below.leak", "Below Leak",
    "Added to the whisper of the source at 2 to 4 kHz that gets through. Underground has some, Underwater none." };
inline constexpr Info belowBreathe { "below.breathe", "Below Breathe",
    "Added to how far the place's low-pass drifts by itself. Underwater has some, Underground none." };
inline constexpr Info belowBreatheRate { "below.breatheRate", "Below Breathe Speed",
    "Makes the breathing slower or faster, in octaves." };
inline constexpr Info belowScoop  { "below.scoop", "Below Scoop",
    "Finds the notes that being underground makes boom or ring, and turns only those down, 6 dB at most. 0 leaves them." };

// The wet duck and the transient shaper (D-81).
inline constexpr Info duckAmount  { "duck.amount", "Duck Depth",
    "How far the reverb, delay and shimmer are pushed down on every hit of the dry, so a big room stays clear behind a beat. The dry is not touched." };
inline constexpr Info duckRelease { "duck.release", "Duck Release",
    "How quickly the reverb, delay and shimmer come back after a hit." };
inline constexpr Info transAttack { "trans.attack", "Shaper Attack",
    "Sharpens the hits of the dry sound, or softens them below 0. A held note is not changed." };
inline constexpr Info transSustain { "trans.sustain", "Shaper Sustain",
    "Lengthens what follows each hit of the dry sound, or shortens it below 0." };

// The texture field (D-83, D-84). tex.pan, tex.stop and tex.fade are John's additions to the plan's five.
inline constexpr Info texType  { "tex.type", "Texture Source",
    "The noise the bed is made of: white, pink, air (a breath above 5 kHz) or tape (hiss that drifts slowly)." };
inline constexpr Info texLevel { "tex.level", "Texture Level",
    "How loud the bed of noise is beside the sound. Off at the bottom, where it adds nothing at all." };
inline constexpr Info texBand  { "tex.band", "Texture Band",
    "Where the bed sits: low, middle or high at the plugin's crossovers, all of it, or Follow, which matches the sound's own balance." };
inline constexpr Info texWidth { "tex.width", "Texture Width",
    "How wide the bed is. 0 is one noise in the middle, 100% two that share nothing, over that wider still." };
inline constexpr Info texPan   { "tex.pan", "Texture Position",
    "Moves the bed left or right." };
inline constexpr Info texDuck  { "tex.duck", "Texture Duck",
    "Pushes the bed down while the sound plays, so it fills the gaps. 36 dB at most at 100%." };
inline constexpr Info texStop  { "tex.stop", "Texture Stop After",
    "How long the sound has to be silent before the bed stops. Shorter gaps are filled." };
inline constexpr Info texFade  { "tex.fade", "Texture Fade Out",
    "How long the bed takes to stop once it does. 0 is a hard stop." };

// Keep Level (D-87).
inline constexpr Info keepLevel { "axis.level", "Keep Level",
    "Below 0, turns the sound back up by a fixed amount for each step down, so that it ends a little softer than Land instead of far quieter. Off, it gets as quiet as the Below Place makes it." };

// The granular cloud (D-88 to D-90). grain.shape and grain.timing are John's additions to the plan's ten.
inline constexpr Info grainMix      { "grain.mix", "Grain Mix",
    "How loud the cloud of grains is beside the sound. Off at 0, where it adds nothing at all." };
inline constexpr Info grainSize     { "grain.size", "Grain Size",
    "How long each grain is. Short is a buzz or a sparkle; long hears the notes." };
inline constexpr Info grainDensity  { "grain.density", "Grain Density",
    "How many grains start each second." };
inline constexpr Info grainPitch    { "grain.pitch", "Grain Pitch",
    "Every grain moved up or down by this many semitones." };
inline constexpr Info grainSpread   { "grain.spread", "Grain Pitch Scatter",
    "How far each grain wanders from that pitch: up to two octaves either way at 100%, held to the scale." };
inline constexpr Info grainScale    { "grain.scale", "Grain Scale",
    "The steps a scattered grain may land on: off, octaves, fifths and octaves, major, minor, or the notes of a dominant, major or minor 7th chord." };
inline constexpr Info grainPosition { "grain.position", "Grain Reach Back",
    "How far back in the sound a grain may come from: up to a second at 100%." };
inline constexpr Info grainPan      { "grain.panSpread", "Grain Pan Scatter",
    "How far left and right the grains are thrown. 0 keeps them in the middle." };
inline constexpr Info grainReverse  { "grain.reverse", "Grain Backwards",
    "The chance a grain plays backwards." };
inline constexpr Info grainFreeze   { "grain.freeze", "Grain Freeze",
    "Holds the last seconds of the sound, so the grains go on playing them as a pad while the sound moves on." };
inline constexpr Info grainShape    { "grain.shape", "Grain Shape",
    "Smooth grains swell in and out; Clear grains are flat in the middle, with more of the sound in each." };
inline constexpr Info grainTiming   { "grain.timing", "Grain Timing",
    "How the grains come: evenly at 0, at random around the density at 100%." };
inline constexpr Info grainRoom     { "grain.room", "Grain Room",
    "How much of the cloud is sent into the room, the same reverb as the rest of the sound. The Axis sends more toward Heaven and at the bottom." };
inline constexpr Info grainSoften   { "grain.soften", "Grain Soften",
    "Stops the grains ticking: short ones are stretched until they run together, clicks are held down and the top is eased. 0 leaves them as they are." };
inline constexpr Info grainOctave   { "grain.octave", "Grain Octave",
    "Throws two grains in three an octave away, whatever the scatter: up, down, or both ways. Off leaves them where the scatter puts them." };
// The grains' own sends (D-190), beside Grain Room in the L C R page's GRAINS column.
inline constexpr Info grainDelay    { "grain.delay", "Grain Delay",
    "How much of the cloud is sent to the delay, by itself: the grains echo and the rest of the sound does not, unless its own Delay is up." };
inline constexpr Info grainShimmer  { "grain.shimmer", "Grain Shimmer",
    "How much of the cloud is sent to the shimmer, by itself: the grains climb and the rest of the sound does not, unless its own Shimmer is up." };

// The field envelopes (D-95): an envelope for each of four fields, started by each hit of the sound
// or each MIDI note.
inline constexpr Info envTrigger    { "env.trigger", "Env Trigger",
    "What starts the envelopes: each hit of the sound, each MIDI note sent to the plugin, or nothing." };
inline constexpr Info envSens       { "env.sens", "Env Sensitivity",
    "How readily a hit is found: more finds softer hits, less only the hardest. The light blinks on each." };
inline constexpr Info envWidthAmt   { "env.width.amount", "Env Width Amount",
    "How far each hit moves the width: up to 100% wider at the envelope's top, narrower below 0. At 0 it does nothing." };
inline constexpr Info envWidthA     { "env.width.a", "Env Width Attack",
    "How long the width envelope takes to rise to its top." };
inline constexpr Info envWidthD     { "env.width.d", "Env Width Decay",
    "How long the width envelope takes to fall from its top to the sustain." };
inline constexpr Info envWidthS     { "env.width.s", "Env Width Sustain",
    "Where the width envelope stays while the sound or the note lasts, as a share of its top." };
inline constexpr Info envWidthR     { "env.width.r", "Env Width Release",
    "How long the width envelope takes to fall away once the sound or the note ends." };
inline constexpr Info envPanAmt     { "env.pan.amount", "Env Position Amount",
    "How far each hit moves the sound: all the way right at the envelope's top, left below 0. At 0 it does nothing." };
inline constexpr Info envPanA       { "env.pan.a", "Env Position Attack",
    "How long the position envelope takes to rise to its top." };
inline constexpr Info envPanD       { "env.pan.d", "Env Position Decay",
    "How long the position envelope takes to fall from its top to the sustain." };
inline constexpr Info envPanS       { "env.pan.s", "Env Position Sustain",
    "Where the position envelope stays while the sound or the note lasts, as a share of its top." };
inline constexpr Info envPanR       { "env.pan.r", "Env Position Release",
    "How long the position envelope takes to fall away once the sound or the note ends." };
inline constexpr Info envDistAmt    { "env.dist.amount", "Env Distance Amount",
    "How far each hit pushes the sound back: all the way at the envelope's top, nearer below 0. At 0 it does nothing." };
inline constexpr Info envDistA      { "env.dist.a", "Env Distance Attack",
    "How long the distance envelope takes to rise to its top. Distance glides over 20 ms at the fastest." };
inline constexpr Info envDistD      { "env.dist.d", "Env Distance Decay",
    "How long the distance envelope takes to fall from its top to the sustain." };
inline constexpr Info envDistS      { "env.dist.s", "Env Distance Sustain",
    "Where the distance envelope stays while the sound or the note lasts, as a share of its top." };
inline constexpr Info envDistR      { "env.dist.r", "Env Distance Release",
    "How long the distance envelope takes to fall away once the sound or the note ends." };
inline constexpr Info envTexAmt     { "env.tex.amount", "Env Texture Amount",
    "How far each hit moves the texture bed: 36 dB louder at the envelope's top, quieter below 0. A bed set off comes in with it. At 0 it does nothing." };
inline constexpr Info envTexA       { "env.tex.a", "Env Texture Attack",
    "How long the texture envelope takes to rise to its top." };
inline constexpr Info envTexD       { "env.tex.d", "Env Texture Decay",
    "How long the texture envelope takes to fall from its top to the sustain." };
inline constexpr Info envTexS       { "env.tex.s", "Env Texture Sustain",
    "Where the texture envelope stays while the sound or the note lasts, as a share of its top." };
inline constexpr Info envTexR       { "env.tex.r", "Env Texture Release",
    "How long the texture envelope takes to fall away once the sound or the note ends." };
// The four envelopes for any knob (D-191, D-193). What each moves, and its shape, are saved beside these.
inline constexpr Info env1Amt       { "env.1.amount", "Envelope 1 Amount",
    "How far envelope 1 moves the knob it is on: 100% is the knob's whole travel, below 0 the other way. At 0, or on no knob, it does nothing." };
inline constexpr Info env2Amt       { "env.2.amount", "Envelope 2 Amount",
    "How far envelope 2 moves the knob it is on: 100% is the knob's whole travel, below 0 the other way. At 0, or on no knob, it does nothing." };
inline constexpr Info env3Amt       { "env.3.amount", "Envelope 3 Amount",
    "How far envelope 3 moves the knob it is on: 100% is the knob's whole travel, below 0 the other way. At 0, or on no knob, it does nothing." };
inline constexpr Info env4Amt       { "env.4.amount", "Envelope 4 Amount",
    "How far envelope 4 moves the knob it is on: 100% is the knob's whole travel, below 0 the other way. At 0, or on no knob, it does nothing." };
// The output EQ (D-196, D-197): six bands on the finished sound, after Dry/Wet and the trim.
inline constexpr Info eqOn { "eq.on", "EQ",
    "All six bands on or off at once, to hear the sound with and without them." };
inline constexpr Info eqLowCutOn { "eq.lowCut.on", "EQ Low Cut",
    "Takes away everything under its frequency: rumble, or weight that muddies." };
inline constexpr Info eqLowCutHz { "eq.lowCut.freq", "EQ Low Cut Frequency",
    "Where the low cut starts, 20 to 2,000 Hz: 3 dB down there, and falling below it." };
inline constexpr Info eqLowCutSlope { "eq.lowCut.slope", "EQ Low Cut Slope",
    "How steeply the low cut falls below its frequency, in dB an octave." };
inline constexpr Info eqLowShelfOn { "eq.lowShelf.on", "EQ Low Shelf",
    "Turns everything under its frequency up or down together." };
inline constexpr Info eqLowShelfHz { "eq.lowShelf.freq", "EQ Low Shelf Frequency",
    "Where the low shelf is half way, 20 to 2,000 Hz." };
inline constexpr Info eqLowShelfDb { "eq.lowShelf.gain", "EQ Low Shelf Gain",
    "How far the low shelf turns the bottom up or down, up to 15 dB either way." };
inline constexpr Info eqBell1On { "eq.bell1.on", "EQ Bell 1",
    "Turns the sound up or down around one frequency: the first of two bells." };
inline constexpr Info eqBell1Hz { "eq.bell1.freq", "EQ Bell 1 Frequency",
    "The middle of the first bell, 20 Hz to 20 kHz." };
inline constexpr Info eqBell1Db { "eq.bell1.gain", "EQ Bell 1 Gain",
    "How far the first bell turns its frequency up or down, up to 15 dB either way." };
inline constexpr Info eqBell1Oct { "eq.bell1.width", "EQ Bell 1 Width",
    "How wide the first bell is, 0.1 to 4 octaves between the points at half its gain." };
inline constexpr Info eqBell2On { "eq.bell2.on", "EQ Bell 2",
    "Turns the sound up or down around one frequency: the second of two bells." };
inline constexpr Info eqBell2Hz { "eq.bell2.freq", "EQ Bell 2 Frequency",
    "The middle of the second bell, 20 Hz to 20 kHz." };
inline constexpr Info eqBell2Db { "eq.bell2.gain", "EQ Bell 2 Gain",
    "How far the second bell turns its frequency up or down, up to 15 dB either way." };
inline constexpr Info eqBell2Oct { "eq.bell2.width", "EQ Bell 2 Width",
    "How wide the second bell is, 0.1 to 4 octaves between the points at half its gain." };
inline constexpr Info eqHighShelfOn { "eq.highShelf.on", "EQ High Shelf",
    "Turns everything over its frequency up or down together." };
inline constexpr Info eqHighShelfHz { "eq.highShelf.freq", "EQ High Shelf Frequency",
    "Where the high shelf is half way, 500 Hz to 20 kHz." };
inline constexpr Info eqHighShelfDb { "eq.highShelf.gain", "EQ High Shelf Gain",
    "How far the high shelf turns the top up or down, up to 15 dB either way." };
inline constexpr Info eqHighCutOn { "eq.highCut.on", "EQ High Cut",
    "Takes away everything over its frequency: hiss, or an edge that is too bright." };
inline constexpr Info eqHighCutHz { "eq.highCut.freq", "EQ High Cut Frequency",
    "Where the high cut starts, 500 Hz to 20 kHz: 3 dB down there, and falling above it." };
inline constexpr Info eqHighCutSlope { "eq.highCut.slope", "EQ High Cut Slope",
    "How steeply the high cut falls above its frequency, in dB an octave." };
inline constexpr Info envLight      { "", "Env Hit Light",
    "Blinks on each hit or note that starts the envelopes." };

// The band editor's nodes and handles: what they say, rather than parameters.
inline constexpr Info nodeLow     { "", "Low Band Node",
    "Drag up or down for the width of the low band. Double-click for 100%." };
inline constexpr Info nodeMid     { "", "Mid Band Node",
    "Drag up or down for the width of the middle band. Double-click for 100%." };
inline constexpr Info nodeHigh    { "", "High Band Node",
    "Drag up or down for the width of the high band. Double-click for 100%." };
inline constexpr Info gripLowMid  { "", "Low-Mid Handle",
    "Drag left or right to move the crossover between the low and middle bands." };
inline constexpr Info gripMidHigh { "", "Mid-High Handle",
    "Drag left or right to move the crossover between the middle and high bands." };

inline constexpr Info land        { "", "Land",
    "Puts everything back to Init (Land), the Axis at 0 and every Advanced control at its start. The levels, Dry/Wet and the guard stay as they are. To keep what you had, save it as a preset first, or try it on the other of A and B." };
inline constexpr Info rand        { "", "Rand",
    "A random setting within musical ranges, from Init: the space, the field, the room and now and then the texture, the cloud or the envelopes. Levels and the guard stay as they are." };

// The front panel (Stage F-1b): what its controls that are not parameters say.
inline constexpr Info wider       { "", "Wider",
    "Widens all three bands a step, from where the Field page sets them. Hold to keep going." };
inline constexpr Info narrower    { "", "Narrower",
    "Narrows all three bands a step. Hold to keep going; at 0% it is mono." };
inline constexpr Info farther     { "", "Farther",
    "Moves all three bands 10% farther away: every band's Distance on the Field page goes up together. Hold to keep going." };
inline constexpr Info nearer      { "", "Nearer",
    "Brings all three bands 10% nearer: every band's Distance on the Field page comes down together. Hold to keep going." };
inline constexpr Info widthDepth  { "", "Width and Distance",
    "What the D-pad has set: Width, 100% as set, 0% mono, 200% twice as wide; Distance, the mid band's, 0% right here." };
inline constexpr Info advanced    { "", "Advanced",
    "Every other control: the bands, the room, the delay and shimmer, texture, grains, envelopes and the Below controls." };
// A and B (D-126): two quick-save slots.
inline constexpr Info slotA       { "", "A",
    "Quick save A. Double-click to save what you have now into A; click to bring it back. To keep it for good, save it as a preset." };
inline constexpr Info slotB       { "", "B",
    "Quick save B. Double-click to save what you have now into B; click to bring it back. To keep it for good, save it as a preset." };
inline constexpr Info presetMenu  { "", "Presets",
    "Save what you have as your own preset, open one you saved, or pick a factory preset. Yours are kept in Documents, Parallux, Presets. The window's size and Reduce Motion are here too." };
inline constexpr Info windowSize  { "", "Window Size",
    "How big the window is, from 75% to 200%. Drag its bottom-right corner, or pick a size in the presets menu. Kept for you, not the project." };
inline constexpr Info reduceMotion { "", "Reduce Motion",
    "Stops everything that moves for show: the world holds still where the Axis is, and nothing blinks. The meters still move with the sound. Kept for you, not the project." };
inline constexpr Info presetName  { "", "Preset Name",
    "The name to save the settings under. A preset of the same name is replaced, after you say so." };
inline constexpr Info highContrast { "", "High Contrast",
    "Lighter text and lines throughout, and idle controls less dim, for a bright room or low vision. Starts from Windows' own High Contrast; kept for you, not the project." };
inline constexpr Info readableText { "", "Readable Text",
    "Small labels a size larger and without the wide letter spacing, and no text lighter than semibold. Starts on if Windows' text size is above 100%; kept for you, not the project." };
// The welcome (D-141).
inline constexpr Info welcome     { "", "Welcome",
    "What the Axis does, in three sentences, and how to check width. It opens once; Show the Welcome, in the presets menu, brings it back." };
inline constexpr Info welcomeClose { "", "Got It",
    "Closes the welcome. It does not open by itself again; Show the Welcome, in the presets menu, brings it back." };
inline constexpr Info showWelcome { "", "Show the Welcome",
    "Opens the welcome again: what the Axis does, in three sentences, and how to check width." };
// The update notice (D-181).
inline constexpr Info checkUpdates { "", "Check for Updates",
    "About once a day, looks on Buff Terrier Audio's website for a newer version and says so under the name. It sends nothing about you and installs nothing. Off, Parallux never goes online." };
inline constexpr Info getUpdate { "", "New Version",
    "A newer Parallux is out. Opens the testers' page in your web browser, where you can download it. Nothing is installed by itself." };
// The beta's feedback form (Stage G, D-158).
inline constexpr Info feedback { "", "Send Feedback",
    "Opens a form for a bug, a crash or what you think of the sound. It writes an email to Buff Terrier Audio for you to send; nothing is sent without you." };
inline constexpr Info feedbackKind { "", "Kind of Feedback",
    "Whether this is a bug or crash, about how it sounds, an idea, or something else." };
inline constexpr Info feedbackSetup { "", "Listening On",
    "What you were listening on: width sounds different on every system, so it helps to know." };
inline constexpr Info feedbackText { "", "What Happened",
    "What you did, what you heard or saw, and what you expected. For a bug, the steps that bring it back help most." };
inline constexpr Info feedbackEmail { "", "Write Email",
    "Opens your email program, or Gmail if your email links go to a web browser, with all of this filled in for you to read and send. It is also copied, and a copy kept on this computer." };
inline constexpr Info feedbackGmail { "", "Open Gmail",
    "Opens Gmail in your web browser with all of this filled in, for you to read and send. It is also copied, and a copy kept on this computer." };
inline constexpr Info feedbackCopy { "", "Copy",
    "Copies all of it, to paste into an email to buffterrieraudio@gmail.com if nothing opened." };
inline constexpr Info feedbackClose { "", "Close",
    "Closes the form. What you typed is kept until the window closes." };
inline constexpr Info feedbackFormTab { "", "Feedback Form",
    "The form: what kind of feedback, what you listen on, and what happened." };
inline constexpr Info feedbackListTab { "", "Tester Checklist",
    "The checkpoints for this beta, to mark Works, Problem or Skipped as you try each. The marks are kept on this computer and go with every email." };
inline constexpr Info crashReports { "", "Show Crash Reports",
    "Opens the folder where Parallux writes a report if it ever crashes. Nothing is sent anywhere: attach a report to your feedback if you like." };
inline constexpr Info presetPrev  { "", "Previous Preset",
    "Steps to the preset before this one." };
inline constexpr Info presetNext  { "", "Next Preset",
    "Steps to the preset after this one." };
inline constexpr Info correlation { "", "Correlation",
    "How alike left and right are, from -1 to +1. Safe on the right; amber is thinner in mono; red, below 0, cancels. Hold it to hear the mono fold." };
inline constexpr Info grille      { "", "Output Level",
    "The speaker grille lights up with the level going out." };
inline constexpr Info guardLight  { "", "Guard",
    "Lights amber while the correlation guard is pulling the width back so the mono fold does not cancel, and says by how much. Set it to Soft or Hard on the Field page, under ADVANCED." };
inline constexpr Info tips        { "", "Hide or Show",
    "Folds these instructions away to one line and gives the world more room; click again to bring them back." };
inline constexpr Info world       { "", "The World",
    "Where the Axis has taken the sound. Move the Axis and the world moves with it." };

inline constexpr Info drawerClose { "", "Close",
    "Closes the advanced controls and shows the world again. ADVANCED does the same." };
// The drawer's pages (step 4), one tab each.
inline constexpr Info tabField     { "", "Field Page",
    "The bands: where they split, how wide and how decorrelated each is, where it is panned and how it swings, and what keeps it safe in mono." };
inline constexpr Info tabRoom      { "", "Room Page",
    "How far away each band is, how much of it goes to the room, and the room itself: two sides, linked or apart." };
inline constexpr Info tabLcr       { "", "L C R Page",
    "What the left, the centre and the right send to the reverb, the delay and the shimmer; the delay and the shimmer themselves, the duck and the shaper." };
inline constexpr Info tabTexture   { "", "Texture Page",
    "The noise bed under the sound: what it is, how loud, in which band, how wide and where, and how it ducks and stops." };
inline constexpr Info tabGrains    { "", "Grains Page",
    "The grain cloud: how much, how big and how many, their pitch and scale, where they are taken from, pan, backwards, freeze and room." };
inline constexpr Info tabEnvelopes { "", "Envelopes Page",
    "Four envelopes, started by hits or MIDI notes, each drawn dot by dot and put on almost any knob." };
inline constexpr Info tabBelow     { "", "Below Page",
    "Everything the Axis does below Land, one control at a time: the place, the filter, its shape, grit and motion, and the water." };
inline constexpr Info tabMeters    { "", "Meters Page",
    "What Parallux does to the stereo picture, measured: the goniometer, each band's width, the correlation and what mono loses." };
// The EQ page (D-197).
inline constexpr Info tabEq        { "", "EQ Page",
    "Six bands on the finished sound, last of all but the ceiling: cuts at both ends, two shelves and two bells." };
inline constexpr Info eqPanel      { "", "Output EQ",
    "The EQ's curve with a dot for each band, and the chosen band's controls under it." };
inline constexpr Info eqGraph      { "", "EQ Curve",
    "The white line is what the EQ does. Behind it, filled, the sound coming out; the thin line is the sound going in. Drag a dot." };
inline constexpr Info eqDot        { "", "EQ Dot",
    "Drag it: sideways for frequency, up and down for gain. Scroll for width or slope. Double-click puts it back. Arrow keys, Page Up and Down, Enter and Delete do the same." };
inline constexpr Info eqFlat       { "", "Flat",
    "Puts all six bands back where they start: both cuts off, everything else at 0 dB." };
inline constexpr Info eqPick_lowCut { "", "Show EQ Low Cut",
    "Shows the low cut's own controls under the curve." };
inline constexpr Info eqPick_lowShelf { "", "Show EQ Low Shelf",
    "Shows the low shelf's own controls under the curve." };
inline constexpr Info eqPick_bell1 { "", "Show EQ Bell 1",
    "Shows the bell 1's own controls under the curve." };
inline constexpr Info eqPick_bell2 { "", "Show EQ Bell 2",
    "Shows the bell 2's own controls under the curve." };
inline constexpr Info eqPick_highShelf { "", "Show EQ High Shelf",
    "Shows the high shelf's own controls under the curve." };
inline constexpr Info eqPick_highCut { "", "Show EQ High Cut",
    "Shows the high cut's own controls under the curve." };
// The Meters page (Stage F-2, D-131).
inline constexpr Info goniometer   { "", "Goniometer",
    "The output's last few milliseconds, left against right. Straight up is mono; a wide round cloud is wide; flat across is out of phase and cancels in mono." };
inline constexpr Info widthBars    { "", "Measured Width",
    "Each band's side share of its sound over the last third of a second: 0% is mono, 50% as wide as a plain stereo recording, past that wider than life." };
// The Field page (step 4b, wireframe 2).
inline constexpr Info pickLow      { "", "Low Band",
    "Shows the low band's own controls under the curve: width, decorrelation, pan, auto-pan, distance and send." };
inline constexpr Info pickMid      { "", "Mid Band",
    "Shows the middle band's own controls under the curve: width, decorrelation, pan, auto-pan, distance and send." };
inline constexpr Info pickHigh     { "", "High Band",
    "Shows the high band's own controls under the curve: width, decorrelation, pan, auto-pan, distance and send." };
inline constexpr Info panLanes     { "", "Pan Lanes",
    "Where each band is panned, a ring, and where the auto-pan has it now, a dot; the bar is how far it swings. Drag a lane to pan its band." };
// The Below page (step 4c, wireframe 3).
inline constexpr Info placeEarth   { "", "Earth",
    "Underground: mono, dark, pressed together, a little broken. At the bottom of the Axis, the Underworld." };
inline constexpr Info placeWater   { "", "Water",
    "Underwater: wide, wet and drifting, with the sub in the middle. At the bottom of the Axis, the deep sea." };
inline constexpr Info belowCurve   { "", "Below Curve",
    "What the place does to the sound, drawn from its settings, not measured: the solid line where it is, the dashed line at the bottom of the Axis." };
inline constexpr Info dotCutoff    { "", "Cutoff and Resonance",
    "Drag the dot: left and right open or close the place's low-pass, up and down add resonance at the cutoff. Arrow keys: left and right, up and down." };
inline constexpr Info dotWeight    { "", "Weight",
    "Drag the dot: up and down add low weight, in dB; left and right move where it sits. Arrow keys: up and down, left and right." };
inline constexpr Info dotRing      { "", "Ring",
    "Drag the dot: up and down add the ring, the body that answers on one pitch; left and right move its pitch. Arrow keys the same." };
inline constexpr Info handleTone   { "", "Tone",
    "Drag the handle: moves the place's last low-pass, after the drive." };
// The Grains page (step 4h, wireframe 8).
inline constexpr Info grainCloud   { "", "Grain Cloud",
    "Each bar is a grain: up and down is its pitch, on the scale's lines; left and right its place; purple ones play backwards. Drawn from the settings, slowed down to be seen." };
inline constexpr Info grainReach   { "", "Grain Reach",
    "The last second of the sound, newest on the right, with a mark where each grain was taken from." };
// The L C R page (step 4g, wireframe 7).
inline constexpr Info lcrEchoes    { "", "Echoes",
    "Where the echoes land, left or right, as the line runs across three seconds; smaller as they fade with the feedback, darker as the tone takes their treble." };
inline constexpr Info lcrShimmer   { "", "Shimmer Passes",
    "How the shimmer climbs: each pass pitched by the interval, fainter by the feedback." };
// The Envelopes page (D-194); and, behind its FIELD SHAPES button, the four older ones (step 4f, wireframe 6).
inline constexpr Info envPanel     { "", "Envelopes",
    "Four envelopes, one drawn at a time: what each moves, how far, and its shape." };
inline constexpr Info envTab1      { "", "Envelope 1",
    "Shows envelope 1 in the graph. Under its name is the knob it moves; the bar is how high it is now." };
inline constexpr Info envTab2      { "", "Envelope 2",
    "Shows envelope 2 in the graph. Under its name is the knob it moves; the bar is how high it is now." };
inline constexpr Info envTab3      { "", "Envelope 3",
    "Shows envelope 3 in the graph. Under its name is the knob it moves; the bar is how high it is now." };
inline constexpr Info envTab4      { "", "Envelope 4",
    "Shows envelope 4 in the graph. Under its name is the knob it moves; the bar is how high it is now." };
inline constexpr Info envKnob      { "", "Envelope Moves",
    "What this envelope moves: any of 50 knobs, by the page they are on. One that needs something else turned up to be heard gets it." };
inline constexpr Info envSits      { "", "Envelope Sits At",
    "Where that knob is while the envelope rests: the knob itself, turned here or on its own page." };
inline constexpr Info envGraph     { "", "Envelope Shape",
    "Drag a dot to move it, and a ring up or down to bend its line. Double-click a line for a new dot. The white dot runs the shape after each hit." };
inline constexpr Info envDot       { "", "Envelope Dot",
    "Drag it: sideways for how long its line takes, up and down for its level. Double-click removes it. Arrow keys move it, Delete removes it." };
inline constexpr Info envRing      { "", "Envelope Bend",
    "Drag it up or down to bend the line. Double-click makes it straight. Arrow keys bend it." };
inline constexpr Info envPluck     { "", "Shape: Pluck",
    "Straight up at the hit, and away over half a second." };
inline constexpr Info envSwell     { "", "Shape: Swell",
    "Rises slowly after the hit, and falls slowly." };
inline constexpr Info envHold      { "", "Shape: Hold",
    "Up at the hit, down to a level it holds while the sound or the note lasts, then away." };
inline constexpr Info envBackwards { "", "Shape: Backwards",
    "Creeps up over half a second and stops short, like a tape played backwards." };
inline constexpr Info envBounce    { "", "Shape: Bounce",
    "Three hits in one, each smaller than the last." };
inline constexpr Info envHeld      { "", "Hold While It Lasts",
    "Waits at one dot for as long as the sound or the note lasts, then plays the rest." };
inline constexpr Info envOnce      { "", "Play Once",
    "Plays from start to end after each hit, however long the sound lasts." };
inline constexpr Info envHoldHere  { "", "Hold Here",
    "Makes the chosen dot the one it waits at." };
inline constexpr Info envAdd       { "", "Add Dot",
    "Puts a dot half way along the line after the chosen one. Seven at most." };
inline constexpr Info envRemove    { "", "Remove Dot",
    "Takes the chosen dot away. The last one stays, and at least one before it." };
inline constexpr Info envMs        { "", "Dot Time",
    "How long the line to the chosen dot takes, 1 to 8000 ms. Click to type; 1.5 s works too." };
inline constexpr Info envLevel     { "", "Dot Level",
    "How high the chosen dot is, 0 to 100%. The last is always 0. Click to type." };
inline constexpr Info envBend      { "", "Dot Bend",
    "How the line to the chosen dot bends, -100 to 100%; 0 is straight. Click to type." };
inline constexpr Info envFields    { "", "Field Shapes",
    "The four older envelopes, for the width, the position, the distance and the texture. Older projects and Rand use them. Lit while one is moving something." };
inline constexpr Info envShape     { "", "Envelope",
    "The shape each hit plays: up in the attack, down to the sustain in the decay, away in the release. Drag its points; the white dot runs the shape after each hit." };
// The Texture page (step 4e, wireframe 5).
inline constexpr Info texSpectrum  { "", "Texture Noise",
    "The bed across the frequencies: its colour from the source, its height from the level and how open it is now, its place from the band. A drawing, not a measurement." };
inline constexpr Info texHistory   { "", "Texture Last Six Seconds",
    "The last six seconds: grey is the sound coming in, orange the bed, which ducks under the sound and stops when the gaps get long." };
inline constexpr Info texAdds      { "", "Texture Adds",
    "How loud the bed is now, after its duck and its stop." };
// The Room page (step 4d, wireframe 4).
inline constexpr Info roomView     { "", "The Room",
    "The room from above, around your head. Size draws it bigger, Decay adds echoes outside it, Damping turns it from bright to warm; as Link comes down, room B splits off." };
inline constexpr Info drawerHelp   { "", "Advanced",
    "Every control the front panel does not show, a page at a time." };

} // namespace px::param
