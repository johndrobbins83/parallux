#include "World.h"
#include "UserSettings.h"
#include "Console.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace px::ui {

namespace {
namespace P = px::param;
using juce::Colour;

// The column (design/zones): six tiles of 160 x 104, Heaven at the top, Hell or Deep Sea at the
// foot. The ground line is 70 pixels into the fourth tile. These are wireframe 1's numbers.
// The window is 104 art pixels tall, or 120 with the dialogue box folded (wireframe 1, setTips).
constexpr int TW = 160, TH = 104, COLH = TH * 6, FIG = 29;
constexpr float GROUND = TH * 3 + 70, SCROLL0 = GROUND - 74, DEEP = -70;
constexpr int CRUST = TH * 5;          // the crust over Hell, at the join of the last two tiles (D-151)
constexpr float pi = juce::MathConstants<float>::pi;

// The wireframe's seeded random, number for number, so the flocks and the fire fall the same.
struct Rnd
{
    explicit Rnd (std::uint32_t seed) : s (seed) {}
    float operator()() { s = s * 1664525u + 1013904223u; return float (double (s) / 4294967296.0); }
    std::uint32_t s;
};

float ease (float x) { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3 - 2 * x); }
int round (float x) { return int (std::floor (x + 0.5f)); }     // as Math.round

juce::Image picture (const char* name)
{
    int size = 0;
    if (auto* data = resource (name, size))
        return juce::ImageFileFormat::loadFrom (data, size_t (size)).convertedToFormat (juce::Image::ARGB);
    jassertfalse;
    return juce::Image (juce::Image::ARGB, 1, 1, true);
}

} // namespace

float World::scrollAt (float a, int VIEW)
{
    const float ENTER = TH * 5 - VIEW / 2.0f;
    // Piecewise, not linear (design/zones): 0 stands him on the ground line, +100 is the top of
    // Heaven, -70 brings the window's centre into the bottom tile and -100 is at its foot.
    if (a >= 0) return SCROLL0 * (1 - a / 100);
    if (a >= DEEP) return SCROLL0 + (ENTER - SCROLL0) * (a / DEEP);
    return ENTER + (COLH - VIEW - ENTER) * ((a - DEEP) / (-100 - DEEP));
}

int World::zoneAt (float a, int VIEW)
{
    if (a == 0.0f) return 3;
    return juce::jlimit (0, 5, int (std::floor ((scrollAt (a, VIEW) + VIEW / 2.0f) / TH)));
}

juce::String World::zoneName (float a, bool wet, int rows)
{
    static const char* const names[] { "Heaven", "Space", "Sky", "Land", "Underground", "Underworld" };   // not Hell (John, 2026-12-07)
    const int z = zoneAt (a, rows);
    if (wet && z == 4) return "Underwater";
    if (wet && z == 5) return "Deep Sea";
    return names[z];
}

World::World (ParalluxProcessor& p) : proc (p)
{
    setOpaque (true);
    setTitle (P::world.name);
    setDescription (P::world.description);
    setHelpText (P::world.description);

    earth = picture ("column_earth_x1.png");
    water0 = picture ("column_water_x1.png");
    // A column with no see-through pixel, as wide as the frame, is copied, not blended: the same
    // pixels for less work (D-123).
    auto opaque = [] (juce::Image& im)
    {
        if (! im.isValid() || im.getWidth() != artWidth) return false;
        im = im.convertedToFormat (juce::Image::ARGB);
        const juce::Image::BitmapData px (im, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < im.getHeight(); ++y)
            for (int x = 0; x < im.getWidth(); ++x)
                if (px.getPixelColour (x, y).getAlpha() != 255) return false;
        return true;
    };
    earthOpaque = opaque (earth);
    waterOpaque = opaque (water0);
    for (const char* n : { "land", "sky", "sky2", "space", "heaven", "underground", "underwater", "hell", "deepsea", "deepsea2" })
        sprites[n] = picture ((juce::String ("char_") + n + "_x1.png").toRawUTF8());
    for (const char* n : { "angel", "bird", "fish", "sat", "ufo" })
        for (int f = 0; f < 2; ++f)
            sprites[juce::String (n) + "_" + juce::String (f)] = picture ((juce::String ("npc_") + n + "_" + juce::String (f) + ".png").toRawUTF8());
    for (int f = 0; f < 3; ++f)
        sprites["splash_" + juce::String (f)] = picture (("npc_splash_" + juce::String (f) + ".png").toRawUTF8());

    // Each form as a white shape, for the flash of a change, and where it blinks: the dark pixels
    // inside its head, not its outline, each covered by the colour just above it (D-151).
    for (const char* n : { "land", "sky", "sky2", "space", "heaven", "underground", "underwater", "hell", "deepsea", "deepsea2" })
    {
        const auto& im = sprites[n];
        juce::Image white (juce::Image::ARGB, im.getWidth(), im.getHeight(), true, juce::SoftwareImageType());
        std::vector<Eye> found;
        {
            const juce::Image::BitmapData from (im, juce::Image::BitmapData::readOnly);
            juce::Image::BitmapData to (white, juce::Image::BitmapData::writeOnly);
            auto alpha = [&] (int x, int y) { return x < 0 || y < 0 || x >= im.getWidth() || y >= im.getHeight() ? 0 : int (from.getPixelColour (x, y).getAlpha()); };
            for (int y = 0; y < im.getHeight(); ++y)
                for (int x = 0; x < im.getWidth(); ++x)
                {
                    const auto c = from.getPixelColour (x, y);
                    to.setPixelColour (x, y, Colour (0xfffffbe8).withAlpha (c.getAlpha()));
                    const bool dark = c.getRed() + c.getGreen() + c.getBlue() < 140;
                    if (y >= 3 && y < 12 && dark && alpha (x, y) > 200 && alpha (x - 1, y) > 200 && alpha (x + 1, y) > 200
                        && alpha (x, y - 1) > 200 && alpha (x, y + 1) > 200 && juce::String (n) != "underground")
                        found.push_back ({ x, y, from.getPixelColour (x, y - 1) });
                }
        }
        whites[n] = white;
        eyes[n] = found;
    }

    auto flock = [] (int n, std::uint32_t seed, float y0, float y1, float v)
    {
        Rnd r (seed);
        std::vector<Mover> o;
        for (int i = 0; i < n; ++i)
        {
            const float x = r() * TW, y = y0 + r() * (y1 - y0);
            const float speed = 0.6f + r() * 0.8f, sign = r() < 0.5f ? -1.0f : 1.0f;
            o.push_back ({ x, y, v * speed * sign, r() * 10 });
        }
        return o;
    };
    birds = flock (5, 7, 14, 70, 0.22f);   fish = flock (7, 13, 20, 80, 0.16f);  ufos = flock (2, 29, 18, 60, 0.1f);
    sats = flock (2, 41, 10, 70, 0.05f);   angels = flock (3, 53, 20, 70, 0.07f); fish2 = flock (5, 67, 10, 80, 0.12f);

    // Opened, it shows where the sound already is, with no glide to get there.
    if (auto* a = p.state().getRawParameterValue (P::axis.id)) axis = a->load();
    if (auto* m = p.state().getRawParameterValue (P::belowMode.id)) water = m->load() > 0.5f;
    // Already through, if it opens in Hell: no fall to watch.
    update (false);
    render();
    startTimerHz (30);
}

void World::timerCallback()
{
    // Stopped while the window is hidden, as the plan's budget asks.
    if (isShowing()) advance();
}

void World::advance()
{
    // The Axis glides to where the parameter is, fast enough to feel joined to the slider and slow
    // enough that a preset's jump reads as a journey: most of the way in about a quarter second.
    const float target = proc.state().getRawParameterValue (P::axis.id)->load();
    // Reduced motion: no glide and no time passing; a still frame of where the Axis is (D-129).
    const bool still = reducedMotion();
    axis += (target - axis) * 0.38f;
    if (std::abs (target - axis) < 0.05f || still) axis = target;
    const bool wet = proc.state().getRawParameterValue (P::belowMode.id)->load() > 0.5f;
    // A clean cut from one underworld to the other, on the next frame (John, 2026-12-06: a dissolve
    // showed both at once and looked awkward).
    water = wet;
    update (! still);

    // Two of the wireframe's 60 Hz steps per 30 Hz frame, so everything moves at the approved speed.
    for (int step = 0; step < (still ? 0 : 2); ++step)
    {
        ++t;
        for (auto* l : { &angels, &ufos, &sats, &birds, &fish, &fish2 })
            for (auto& o : *l)
            {
                o.x += o.v;
                if (o.x < -20) o.x = TW + 12;
                if (o.x > TW + 20) o.x = -12;
            }
        for (auto& b : bits) { b.vy += 0.06f; b.x += b.vx; b.y += b.vy; }
    }
    bits.erase (std::remove_if (bits.begin(), bits.end(), [] (const Bit& b) { return b.y > CRUST + 80; }), bits.end());
    if (still) bits.clear();
    render();
    // Held for mono, the world goes grey and a little darker while what is heard is the fold.
    if (proc.monoHolding())
    {
        juce::Image::BitmapData px (frame, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < frame.getHeight(); ++y)
            for (int x = 0; x < artWidth; ++x)
            {
                const auto c = px.getPixelColour (x, y);
                const auto v = juce::uint8 (juce::jlimit (0.0f, 255.0f, 0.8f * (0.299f * c.getRed() + 0.587f * c.getGreen() + 0.114f * c.getBlue())));
                px.setPixelColour (x, y, Colour (v, v, v));
            }
    }
    repaintChanged();
}

void World::repaintChanged()
{
    // Only the blocks of art that changed since the last frame are painted again: with the Axis
    // still, that is what moves (the flocks, the fire, the lights), not the whole screen. The
    // block is 8 art pixels square; a block is repainted with a pixel's margin all round, so the
    // smoothing at its edge never leaves a seam.
    constexpr int B = 8;
    const int w = frame.getWidth(), h = frame.getHeight();
    if (! before.isValid() || before.getWidth() != w || before.getHeight() != h)
    {
        before = frame.createCopy();
        repaintShare = 1.0f;
        repaint();
        return;
    }
    juce::RectangleList<int> changed;
    int blocks = 0, total = 0;
    {
        const juce::Image::BitmapData now (frame, juce::Image::BitmapData::readOnly), was (before, juce::Image::BitmapData::readOnly);
        for (int by = 0; by < h; by += B)
            for (int bx = 0; bx < w; bx += B)
            {
                ++total;
                bool differs = false;
                for (int y = by; y < juce::jmin (h, by + B) && ! differs; ++y)
                    differs = std::memcmp (now.getPixelPointer (bx, y), was.getPixelPointer (bx, y), size_t (juce::jmin (B, w - bx) * now.pixelStride)) != 0;
                if (differs) { ++blocks; changed.addWithoutMerging ({ bx, by, B, B }); }
            }
    }
    repaintShare = total > 0 ? float (blocks) / float (total) : 0.0f;
    if (blocks == 0) return;
    before = frame.createCopy();
    if (repaintShare > 0.5f) { repaint(); return; }
    changed.consolidate();
    // On Direct2D each separate area costs about as much again as a frame of a small one, whatever
    // its size, and a full-screen area costs little more than a small one (D-123 part 5: 120 small
    // areas a frame, 8.3% of a core; one, 2.0%). So past a few, one area round all of them.
    const float sx = float (getWidth()) / float (w), sy = float (getHeight()) / float (h);
    auto scaled = [&] (juce::Rectangle<int> r)
    {
        return juce::Rectangle<float> (float (r.getX()) * sx, float (r.getY()) * sy, float (r.getWidth()) * sx, float (r.getHeight()) * sy)
                   .getSmallestIntegerContainer().expanded (1);
    };
    if (changed.getNumRectangles() > kMostAreas) { repaint (scaled (changed.getBounds())); return; }
    for (const auto& r : changed)
        repaint (scaled (r));
}

void World::setRows (int r)
{
    r = juce::jlimit (artHeight, 120, r);
    if (r == rows()) return;
    frame = juce::Image (juce::Image::ARGB, artWidth, r, true, juce::SoftwareImageType());
    before = {};
    render();
    repaint();
}

// Breaking through (D-151), with two points of give so a parked Axis never flickers. Shown, it
// throws up the crust's pieces and starts his fall; opened already in Hell, or with Reduce Motion
// on, he is simply through.
void World::update (bool show)
{
    if (water) { broken = holeOpen = false; bits.clear(); return; }
    if (! broken && axis <= kBreakAt)
    {
        broken = holeOpen = true;
        breakAt = show ? t : t - 10000;
        bits.clear();
        if (show)
        {
            Rnd r (std::uint32_t (t + 3));
            for (int i = 0; i < 22; ++i)
            {
                const float x = 70 + r() * 20, y = float (CRUST) + r() * 5, vx = (r() - 0.5f) * 1.6f, vy = -0.4f - r() * 1.2f;
                const bool hot = r() < 0.35f;
                bits.push_back ({ x, y, vx, vy, hot, r() < 0.5f ? 2 : 1 });
            }
        }
    }
    if (broken && axis > kMendAt) broken = false;
    // Bones again, he stands on the crust once more, so it closes under him: left open, he stood on
    // nothing over the hole.
    if (! broken) holeOpen = false;
}

// One form, a pixel or so of motion each: standing, a breath and now and then a blink; the bones
// rattle; the tail and the tentacles sway; in the air, a slow bob; the devil's tail flicks (D-151).
void World::figure (juce::Graphics& g, const juce::String& key, int x, int y, bool idle, bool white)
{
    const auto found = (white ? whites : sprites).find (key);
    if (found == (white ? whites : sprites).end()) return;
    const auto& im = found->second;
    const int w = im.getWidth(), h = im.getHeight();
    auto part = [&] (int sx, int sy0, int sw, int sh, int dx, int dy) { g.drawImage (im, x + dx, y + dy, sw, sh, sx, sy0, sw, sh); };
    auto blink = [&] (int dy)
    {
        for (const auto& e : eyes[key]) { g.setColour (e.under); g.fillRect (x + e.x, y + e.y + dy, 1, 1); }
    };
    const juce::String base = key.startsWith ("sky") ? juce::String ("sky") : key.startsWith ("deepsea") ? juce::String ("deepsea") : key;
    if (! idle) { g.drawImageAt (im, x, y); return; }
    if (base == "underwater")
    {
        const int waist = 17;
        part (0, 0, w, waist, 0, 0);
        for (int r = waist; r < h; ++r)
            part (0, r, w, 1, round (std::sin (float (t) / 9 + float (r) / 3) * float (r - waist) / float (h - waist) * 1.6f), r);
    }
    else if (base == "deepsea")
        g.drawImageAt (im, x, y);      // standing on the floor; his wings flap, a change of frame (D-155)
    else if (base == "underground")
    {
        const int k = t % 140, jit = k < 10 ? ((k % 4) < 2 ? 1 : -1) : 0;
        part (0, h - 5, w, 5, 0, h - 5);
        part (0, 0, w, h - 5, jit, 0);
    }
    else if (base == "land" || base == "hell")
    {
        const int breath = (t % 110) < 55 ? 0 : 1;
        part (0, h - 4, w, 4, 0, h - 4);
        if (base == "hell" && (t % 70) < 8)
        {
            part (0, 0, w, h - 12, 0, breath);
            part (0, h - 12, w - 5, 8, 0, h - 12 + breath);
            part (w - 5, h - 12, 5, 8, 1, h - 13 + breath);
        }
        else part (0, 0, w, h - 4, 0, breath);
        if ((t % 200) > 192) blink (breath);
    }
    else
    {
        const int dy = round (std::sin (float (t) / 22));
        g.drawImageAt (im, x, y + dy);
        if ((t % 230) > 222) blink (dy);
    }
}

// The crust over Hell: dark rock with the lava showing under it, cracking as he presses on it,
// with a ragged hole once he is through (D-151).
void World::crust (juce::Graphics&, int sy, float press, int shake)
{
    static const std::vector<std::vector<juce::Point<int>>> cracks = []
    {
        Rnd r (91);
        std::vector<std::vector<juce::Point<int>>> out;
        for (int i = 0; i < 9; ++i)
        {
            const float dir = i % 2 ? 1.0f : -1.0f;
            float x = 80 + dir * (2 + r() * 4);
            int y = CRUST + 1 + round (r() * 3);
            std::vector<juce::Point<int>> pts;
            for (int k = 0; k < 6 + i * 2; ++k)
            {
                pts.push_back ({ round (x), y });
                x += dir * (1 + r() * 2.2f);
                y = juce::jlimit (CRUST, CRUST + 5, y + round ((r() - 0.5f) * 2.4f));
            }
            out.push_back (pts);
        }
        return out;
    }();
    juce::Image::BitmapData px (frame, juce::Image::BitmapData::readWrite);
    const int H = frame.getHeight();
    auto dot = [&] (int x, int y, juce::uint32 c) { if (x >= 0 && y >= 0 && x < artWidth && y < H) px.setPixelColour (x, y, Colour (c)); };
    for (int y = CRUST - 1; y <= CRUST + 6; ++y)
    {
        const int at = y - sy;
        if (at < 0 || at >= H) continue;
        Rnd r (std::uint32_t (y * 13 + 5));
        for (int x = 0; x < TW; ++x)
        {
            if (holeOpen && std::abs (x - 80) < 11 + round ((Rnd (std::uint32_t (x * 3 + y)) () - 0.5f) * 3)) continue;
            const float v = r();
            const juce::uint32 c = y == CRUST + 6 ? (v < 0.5f ? 0xffe86020 : 0xff7a2810)
                                 : y == CRUST - 1 ? (v < 0.6f ? 0xff3a2a20 : 0xff281c14)
                                 : v < 0.12f ? 0xff3a2a20 : v < 0.2f ? 0xff100a08 : 0xff1c1310;
            dot (x + shake, at, c);
        }
    }
    if (! holeOpen && press > 0)
    {
        const size_t n = size_t (std::ceil (press * float (cracks.size())));
        const juce::uint32 glow = press > 0.75f && (t % 6) < 3 ? 0xfffff4be : 0xffffce60;
        for (size_t i = 0; i < n; ++i)
        {
            const auto& pts = cracks[i];
            const size_t len = size_t (std::ceil (float (pts.size()) * std::min (1.0f, press * 1.4f)));
            for (size_t k = 0; k < len; ++k) dot (pts[k].x + shake, pts[k].y - sy, k < 2 ? glow : 0xffe86020);
        }
    }
}


// The critters (John, 2026-12-11, D-154), as web-proto/character.html draws them: under the earth,
// the rabbit's tunnel and burrow, three worms digging and the rabbit going round; in the deep sea,
// the two jellyfish swimming. Numbers are the page's, in the same 60 Hz steps.
void World::critters (juce::Graphics& g, int sy)
{
    juce::Image::BitmapData px (frame, juce::Image::BitmapData::readWrite);
    const int H = frame.getHeight();
    auto dot = [&] (int x, int y, juce::uint32 c) { if (x >= 0 && y >= 0 && x < artWidth && y < H) px.setPixelColour (x, y, Colour (c)); };
    auto span = [&] (int x, int y, int w, juce::uint32 c) { for (int i = 0; i < w; ++i) dot (x + i, y, c); };
    (void) g;

    if (water)
    {
        struct Jelly { int x, y; juce::uint32 c; float ph; };
        static constexpr Jelly kJellies[] { { 28, CRUST + 44, 0xff60f0dc, 0.0f }, { 134, CRUST + 60, 0xffec78c8, 0.45f } };
        for (const auto& j : kJellies)
        {
            const float p = std::fmod (float (t) / 150 + j.ph, 1.0f);
            const bool squeeze = p < 0.18f;
            const int y = j.y - round (5 * (squeeze ? p / 0.18f : 1 - (p - 0.18f) / 0.82f)) - sy;
            const int x = j.x + round (2 * std::sin (float (t) / 300 + j.ph * 9));
            const int half = squeeze ? 3 : 4, tall = squeeze ? 4 : 3;
            for (int dx = -half; dx <= half; ++dx)
            {
                const float q = float (dx) / float (half + 1);
                const int top = y - round (float (tall) * std::sqrt (std::max (0.0f, 1 - q * q)));
                dot (x + dx, top, j.c);
                if (std::abs (dx) == half) for (int yy = top; yy <= y; ++yy) dot (x + dx, yy, j.c);
            }
            for (int dx = -3; dx <= 3; dx += 2)
                for (int s = 1; s < 8; ++s)
                    if ((s + dx) % 3)
                        dot (x + dx + round (std::sin (float (t) / 20 + float (s) / 2 + float (dx)) * (float (s) / 7) * 1.4f), y + s + (squeeze ? 1 : 0), 0xff289696);
        }
        return;
    }

    if (sy > CRUST || sy + H < int (GROUND) - 12) return;      // none of it in sight

    // The burrow: a hole in the grass at x 40, a tunnel down and to the left, a chamber in the soil.
    static const std::vector<juce::Point<int>> tunnel = []
    {
        std::vector<juce::Point<int>> v;
        int x = kHoleX, y = int (GROUND);
        while (y < 446) { v.push_back ({ x, y }); ++y; x -= (y % 3 == 0) ? 1 : 0; }
        return v;
    }();
    const auto chamber = tunnel.back();
    for (const auto& q : tunnel) span (q.x - 5, q.y - sy, 11, 0xff281c14);
    for (int dy = -6; dy <= 2; ++dy)
    {
        const float q = float (dy) / 7;
        const int w = round (9 * std::sqrt (std::max (0.0f, 1 - q * q)));
        span (chamber.x - w, chamber.y + dy - sy, w * 2 + 1, 0xff281c14);
    }
    span (kHoleX - 6, int (GROUND) - sy, 13, 0xff4a3420);

    // The worms: pink, seven pixels, wriggling, a short tunnel of darker soil behind.
    struct Worm { float y, ph, v, x; };
    static constexpr Worm kWorms[] { { 432, 0, 0.05f, 20 }, { 470, 2, -0.04f, 120 }, { 500, 4, 0.035f, 60 } };
    for (const auto& w : kWorms)
    {
        const float hx = std::fmod (std::fmod (w.x + w.v * float (t), 175.0f) + 175.0f, 175.0f) - 8;
        const float dir = w.v > 0 ? 1.0f : -1.0f;
        auto pathY = [&] (int x) { return int (w.y) + round (4 * std::sin (float (x) / 11 + w.ph)); };
        for (int s = 7; s < 26; ++s) { const int x = round (hx - dir * float (s)); dot (x, pathY (x) - sy, 0xff3a2a20); dot (x, pathY (x) + 1 - sy, 0xff3a2a20); }
        for (int s = 6; s >= 0; --s)
        {
            const int x = round (hx - dir * float (s)), wig = (s > 0 && ((t >> 3) + s) % 4 == 0) ? -1 : 0;
            dot (x, pathY (x) + wig - sy, s == 0 ? 0xfff0a8a8 : s % 2 ? 0xffd07878 : 0xffb86060);
        }
    }

    // The rabbit, facing right, as its fill (w fur, l its white tail and belly, e its eye), outlined
    // one pixel all round as the other sprites are; 11 x 9 with the outline.
    static const auto outlined = [] (std::initializer_list<const char*> rows)
    {
        std::vector<juce::String> fill (rows.begin(), rows.end()), out;
        const int fh = int (fill.size()), fw = fill[0].length();
        auto at = [&] (int x, int y) { return y >= 1 && y <= fh && x >= 1 && x <= fw ? fill[size_t (y - 1)][x - 1] : juce::juce_wchar ('.'); };
        for (int y = 0; y < fh + 2; ++y)
        {
            juce::String row;
            for (int x = 0; x < fw + 2; ++x)
            {
                const auto k = at (x, y);
                if (k != '.') { row << juce::String::charToString (k); continue; }
                const bool edge = at (x - 1, y) != '.' || at (x + 1, y) != '.' || at (x, y - 1) != '.' || at (x, y + 1) != '.';
                row << (edge ? "o" : ".");
            }
            out.push_back (row);
        }
        return out;
    };
    static const auto sit = outlined ({ ".....w.w.", ".....w.w.", ".....www.", "..wwwwwew", "lwwwwwwww", "lwwwlwww.", ".ww..ww.." });
    static const auto hop = outlined ({ ".....w.w.", ".....w.w.", ".....www.", "..wwwwwew", "lwwwwwwww", "lwwwwwww.", "w.....ww." });
    auto bunny = [&] (const std::vector<juce::String>& rows, float x, float y, bool flip, int clipBelow)
    {
        for (int r = 0; r < int (rows.size()); ++r)
            for (int c = 0; c < rows[size_t (r)].length(); ++c)
            {
                const auto k = rows[size_t (r)][c];
                const int yy = round (y) + r;
                if (k == '.' || yy >= clipBelow) continue;
                const juce::uint32 col = k == 'w' ? 0xffb8a898 : k == 'l' ? 0xfff4f0e8 : 0xff18141c;
                dot (round (flip ? x + float (rows[size_t (r)].length() - 1 - c) : x + float (c)), yy, col);
            }
    };
    const int k = t % 1500, none = 1 << 20, ground = int (GROUND) - sy;
    const float top = GROUND - 9 - float (sy);
    if (k < 60) bunny (sit, kHoleX - 5, top + 9 * (1 - float (k) / 60), false, ground);
    else if (k < 560)
    {
        const float e = float (k - 60) / 500, x = kHoleX - 5 + 80 * std::sin (pi * e);
        const bool up = (k % 40) < 20;
        bunny (up ? hop : sit, x, top - (up ? float (round (3 * std::sin (pi * float (k % 40) / 20))) : 0.0f), e > 0.5f, none);
    }
    else if (k < 680)
    {
        bunny (sit, kHoleX - 5, top + 9 * float (k - 560) / 120, false, ground);
        Rnd r { std::uint32_t (k) };
        for (int i = 0; i < 4; ++i) { const float a = r(), b = r(), c = r(); dot (round (kHoleX + 3 + b * 8), round (GROUND - 1 - c * 6 - float (sy)), a < 0.5f ? 0xff6a4a2c : 0xff8a6a44); }
    }
    else if (k < 900 || (k >= 1200 && k < 1440))
    {
        const float e = k < 900 ? float (k - 680) / 220 : 1 - float (k - 1200) / 240;
        const auto q = tunnel[size_t (std::min (int (tunnel.size()) - 1, int (e * float (tunnel.size() - 1))))];
        bunny ((k % 20) < 10 ? hop : sit, float (q.x - 5), float (q.y - 8 - sy), k >= 1200, none);
    }
    else if (k < 1200) bunny (sit, float (chamber.x - 5), float (chamber.y - 6 - sy), (k % 180) > 170, none);
    else bunny (sit, kHoleX - 5, top + 9, false, ground);
}

void World::render()
{
    const int VIEW = rows();
    const float a = axis, scrollY = scrollAt (a, VIEW);
    const int sy = round (scrollY);
    // The column: copied row by row when it has no see-through pixel, as drawImageAt would leave it.
    const juce::Image& column = water ? water0 : earth;
    if (water ? waterOpaque : earthOpaque)
    {
        const juce::Image::BitmapData from (column, juce::Image::BitmapData::readOnly), to (frame, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < VIEW; ++y)
            if (const int src = y + sy; src >= 0 && src < column.getHeight())
                std::memcpy (to.getLinePointer (y), from.getLinePointer (src), size_t (artWidth) * size_t (to.pixelStride));
    }
    juce::Graphics g (frame);
    if (! (water ? waterOpaque : earthOpaque)) g.drawImageAt (column, 0, -sy);

    auto sprite = [&] (const juce::String& k, float x, float y)
    {
        auto it = sprites.find (k);
        if (it != sprites.end()) g.drawImageAt (it->second, round (x), round (y));
    };
    // A single opaque pixel, written where it goes (what a 1 x 1 fillRect does, for less work).
    juce::Image::BitmapData pixels (frame, juce::Image::BitmapData::readWrite);
    auto dot = [&] (int x, int y, Colour c) { if (x >= 0 && y >= 0 && x < frame.getWidth() && y < frame.getHeight()) pixels.setPixelColour (x, y, c); };
    auto draw = [&] (const std::vector<Mover>& l, const char* base, float top)
    {
        // The two frames of the flock looked up once, not a name built for every one in it.
        const juce::Image* look[2] {};
        for (int f = 0; f < 2; ++f)
            if (auto it = sprites.find (juce::String (base) + "_" + juce::String (f)); it != sprites.end()) look[f] = &it->second;
        for (const auto& o : l)
        {
            const float y = top + o.y - float (sy);
            if (y > -20 && y < VIEW + 20)
            {
                // A negative frame number names no sprite, so nothing was drawn; nor is it here.
                const int f = int (std::floor (float (t) / 6 + o.p)) % 2;
                if (f >= 0 && look[f] != nullptr) g.drawImageAt (*look[f], round (o.x), round (y));
            }
        }
    };
    draw (angels, "angel", 0); draw (ufos, "ufo", TH); draw (sats, "sat", TH); draw (birds, "bird", TH * 2);
    if (water) { draw (fish, "fish", TH * 4); draw (fish2, "fish", TH * 5); }
    critters (g, sy);

    // The figure. Up, he lifts off over the first steps and rides in the window's middle; down, he
    // is pushed into the hole, or hops off the island into the sea. His feet never jump.
    const float stand = water ? GROUND - 9 : GROUND;
    float feet;
    bool under = false;
    if (a >= 0) feet = stand + (scrollY + VIEW / 2.0f + FIG / 2.0f - stand) * ease (a / 8);
    else
    {
        feet = stand + (scrollY + 80 + FIG - stand) * ease (-a / 10);
        if (water) feet -= 12 * std::sin (pi * std::min (1.0f, -a / 10));
        under = water ? feet - FIG / 2.0f > GROUND : a < -2;
    }
    // Under the earth his feet stop on the crust over Hell, which cracks as the Axis pushes on,
    // until it breaks; then he falls to where he belongs (D-151).
    float press = 0.0f;
    int shake = 0;
    const bool still = reducedMotion();
    if (! water && a < 0)
    {
        if (! broken)
        {
            if (feet > CRUST)
            {
                press = std::min (1.0f, (feet - CRUST) / (scrollAt (DEEP, VIEW) + 80 + FIG - CRUST));
                feet = float (CRUST);
            }
            if (press > 0.6f && ! still) shake = (t % 4) < 2 ? 1 : 0;
        }
        else if (! still)
        {
            const float e = float (t - breakAt);
            feet = std::min (feet, CRUST + 0.09f * e * e);
        }
    }
    // The sea god stands on the floor of the deep, 96 rows into its tile under him (D-155).
    if (water && a <= DEEP) feet = std::min (feet, float (CRUST + 96));
    const int zi = zoneAt (a, VIEW);
    const juce::String below = water ? "underwater" : "underground";
    static const char* const keys[] { "heaven", "space", "sky", "land", "", "" };
    juce::String key = a < 0 ? (under ? below : juce::String ("land")) : (zi >= 4 ? below : juce::String (keys[zi]));
    // The devil once he has broken through, or the sea god (John, 2026-12-06 and 2026-12-11).
    if (water ? a <= DEEP : broken) key = water ? "deepsea" : "hell";
    // A change of form: a white flash of the old one, then the new with a burst of sparks (D-151).
    if (key != form)
    {
        if (form.isNotEmpty() && ! still) { changeFrom = form; changeTo = key; changeAt = t; }
        form = key;
    }
    if (key == "sky") key = (t / 10) % 2 ? "sky2" : "sky";
    // The sea god's wings flap, two frames, about two beats a second (John, 2026-12-11, D-155).
    if (key == "deepsea" && ! still) key = (t / 14) % 2 ? "deepsea2" : "deepsea";
    const auto& im = sprites[key];
    const float figY = feet - float (im.getHeight()) - float (sy) + (a >= 0 && key != "land" ? float (im.getHeight() - FIG) / 2 : 0.0f);

    // The shaft he is pushed down, its edges crumbling the same way every time, as far as the crust.
    if (! water && a < -2)
    {
        const int top = round (GROUND - float (sy)), bot = std::min (round (figY) + im.getHeight() - 4, CRUST - sy);
        g.setColour (Colour (0xff281c14));
        for (int y = std::max (top, -2); y < std::min (bot, VIEW + 2); ++y)
        {
            Rnd r (std::uint32_t (y * 7 + 3));
            const int w = 11 + round ((r() - 0.5f) * 3);
            g.fillRect (80 - w, y, w * 2, 1);
        }
    }
    if (! water && CRUST - sy < VIEW + 2 && CRUST + 7 - sy > -2) crust (g, sy, press, shake);

    // Celestial fire: about 30 sparks just off the ground, 200 at the top, scattered afresh every
    // few frames so it flickers rather than pulses.
    if (a > 2)
    {
        Rnd r (std::uint32_t (1 + t / 4));
        const float amt = a / 100, rad = 13 + amt * 34, cy = figY + float (im.getHeight()) / 2;
        const int n = int (30 + amt * 170);
        for (int i = 0; i < n; ++i)
        {
            const float an = r() * 2 * pi, d = rad * (0.55f + r() * 0.6f), k = r();
            dot (round (80 + std::cos (an) * d * 0.8f), round (cy + std::sin (an) * d - amt * 4),
                 k < 0.3f ? Colour (0xfffff4be) : k < 0.7f ? Colour (0xffffce60) : Colour (0xfff89640));
        }
    }
    const int figX = round (80.0f - float (im.getWidth()) / 2) + shake;
    const int since = t - changeAt;
    if (changeAt > -999 && since < kChangeSteps && ! still)
    {
        if (since < 5)
        {
            const auto& old = sprites[changeFrom];
            figure (g, changeFrom, round (80.0f - float (old.getWidth()) / 2), round (figY + float (im.getHeight() - old.getHeight())), false, true);
        }
        else figure (g, key, figX, round (figY), since >= 9, since < 9);
        // Sparks flying out, coloured for where he is going.
        static const std::map<juce::String, std::array<juce::uint32, 3>> sparkColours {
            { "hell", { 0xfffff4be, 0xffffce60, 0xffe86020 } }, { "underground", { 0xffd8c8a8, 0xff8a7458, 0xfffff4be } },
            { "underwater", { 0xffa8fff0, 0xff60f0dc, 0xffffffff } }, { "deepsea", { 0xff60f0dc, 0xffec78c8, 0xffa8fff0 } },
            { "heaven", { 0xffffffff, 0xfffff4be, 0xffffce60 } }, { "space", { 0xffffffff, 0xffb8c8ff, 0xfffff4be } },
            { "sky", { 0xffffffff, 0xfffff4be, 0xffa8d8ff } }, { "land", { 0xffffffff, 0xff9ad860, 0xfffff4be } } };
        const auto found = sparkColours.find (changeTo);
        const auto& cols = found != sparkColours.end() ? found->second : sparkColours.at ("land");
        Rnd r (std::uint32_t (changeAt * 7 + 1));
        const float cy = figY + float (im.getHeight()) / 2;
        for (int i = 0; i < 16; ++i)
        {
            const float an = r() * 2 * pi, sp = 0.6f + r() * 1.1f, c = r(), d = 4 + sp * float (since) * 0.9f;
            if (since > 20 && c > 0.5f) continue;
            dot (round (80 + std::cos (an) * d), round (cy + std::sin (an) * d * 0.8f), Colour (cols[size_t (std::min (2, int (c * 3)))]));
        }
    }
    else figure (g, key, figX, round (figY), ! still, false);

    // What fell when the crust broke, and the flash of it.
    for (const auto& b : bits)
    {
        const int y = round (b.y - float (sy));
        const Colour c = b.hot ? ((t % 8) < 4 ? Colour (0xffffce60) : Colour (0xffe86020)) : Colour (0xff3a2a20);
        for (int dy = 0; dy < b.size; ++dy) for (int dx = 0; dx < b.size; ++dx) dot (round (b.x) + dx, y + dy, c);
    }
    if (broken && ! water && t - breakAt < 4 && ! still)
    {
        g.setColour (Colour (0xfffff4be).withAlpha (0.35f));
        g.fillRect (0, 0, TW, VIEW);
    }

    // Crossing the surface in water throws up a three-frame splash.
    if (water && under != wasUnder) splashAt = t;
    wasUnder = under;
    if (water && t - splashAt < 24 && ! still)
    {
        const auto f = "splash_" + juce::String (std::min (2, (t - splashAt) / 8));
        const float y = GROUND - 3 - float (sy);
        sprite (f, 75, y); sprite (f, 63, y + 1); sprite (f, 87, y + 1);
    }

    // The depths: embers rising off Hell's lava, or a few cold lights in the deep sea.
    const float deepTop = float (TH * 5 - sy);
    if (deepTop < VIEW)
    {
        Rnd r (7);
        for (int i = 0; i < 26; ++i)
        {
            const float x0 = r() * TW, sp = 0.15f + r() * 0.35f, ph = r() * 200, k = r(), tt = float (t);
            if (! water)
            {
                const float y = deepTop + 90 - std::fmod (tt * sp + ph, 90.0f);
                if (y > deepTop)
                    dot (round (x0 + 2 * std::sin ((tt + ph) / 17)), round (y), k < 0.3f ? Colour (0xfffff4be) : k < 0.7f ? Colour (0xffffce60) : Colour (0xffe86020));
            }
            else if (i < 12 && std::sin ((tt + ph * 7) / 23) > -0.2f)
            {
                const float y = deepTop + 30 + std::fmod (ph + 40 * std::sin ((tt * sp + ph) / 90), 56.0f);
                const int x = round (std::fmod (x0 + tt * sp * 0.2f, float (TW)));
                if (std::abs (x - 80) > 14) dot (x, round (y), k < 0.75f ? Colour (0xff60f0dc) : Colour (0xffec78c8));
            }
        }
    }
}

void World::paint (juce::Graphics& g)
{
    // Four times as big, every pixel a hard square.
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.drawImageTransformed (frame, juce::AffineTransform::scale (float (getWidth()) / artWidth, float (getHeight()) / float (rows())));
    // The glass over it.
    juce::ColourGradient glass (juce::Colours::white.withAlpha (0.07f), 0, 0, juce::Colours::transparentWhite, float (getWidth()) * 0.6f, float (getHeight()), false);
    glass.addColour (0.4, juce::Colours::transparentWhite);
    g.setGradientFill (glass);
    g.fillAll();

    // And the tag that says so.
    if (proc.monoHolding())
    {
        g.setColour (Colour (0xfff0862c));
        g.fillRoundedRectangle (12, 12, 92, 30, 15);
        g.setColour (Colour (0xff111111));
        g.drawRoundedRectangle (12, 12, 92, 30, 15, 3);
        g.setColour (Colour (0xffe8e8f0));
        g.drawRoundedRectangle (10, 10, 96, 34, 17, 1.5f);
        g.setFont (plex (15, 700, 2));
        g.setColour (Colour (0xff111111));
        g.drawText ("MONO", juce::Rectangle<float> (12, 12, 92, 32), juce::Justification::centred, false);
    }
}

std::unique_ptr<juce::AccessibilityHandler> World::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityTextValueInterface
    {
        explicit Value (World& w) : world (w) {}
        bool isReadOnly() const override { return true; }
        juce::String getCurrentValueAsString() const override { return world.shownZone(); }
        void setValueAsString (const juce::String&) override {}
        World& world;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::image, juce::AccessibilityActions {},
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

} // namespace px::ui
