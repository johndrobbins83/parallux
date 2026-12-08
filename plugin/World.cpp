#include "World.h"
#include "UserSettings.h"
#include "Console.h"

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
    for (const char* n : { "land", "sky", "sky2", "space", "heaven", "underground", "underwater", "hell", "deepsea" })
        sprites[n] = picture ((juce::String ("char_") + n + "_x1.png").toRawUTF8());
    for (const char* n : { "angel", "bird", "fish", "sat", "ufo" })
        for (int f = 0; f < 2; ++f)
            sprites[juce::String (n) + "_" + juce::String (f)] = picture ((juce::String ("npc_") + n + "_" + juce::String (f) + ".png").toRawUTF8());
    for (int f = 0; f < 3; ++f)
        sprites["splash_" + juce::String (f)] = picture (("npc_splash_" + juce::String (f) + ".png").toRawUTF8());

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
    }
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
    const int zi = zoneAt (a, VIEW);
    const juce::String below = water ? "underwater" : "underground";
    static const char* const keys[] { "heaven", "space", "sky", "land", "", "" };
    juce::String key = a < 0 ? (under ? below : juce::String ("land")) : (zi >= 4 ? below : juce::String (keys[zi]));
    if (a <= DEEP) key = water ? "deepsea" : "hell";   // the devil, or the sea god (John, 2026-12-06)
    if (key == "sky") key = (t / 10) % 2 ? "sky2" : "sky";
    const auto& im = sprites[key];
    const float figY = feet - float (im.getHeight()) - float (sy) + (a >= 0 && key != "land" ? float (im.getHeight() - FIG) / 2 : 0.0f);

    // The shaft he is pushed down, its edges crumbling the same way every time.
    if (! water && a < -2)
    {
        const int top = round (GROUND - float (sy)), bot = round (figY) + im.getHeight() - 4;
        g.setColour (Colour (0xff281c14));
        for (int y = std::max (top, -2); y < std::min (bot, VIEW + 2); ++y)
        {
            Rnd r (std::uint32_t (y * 7 + 3));
            const int w = 11 + round ((r() - 0.5f) * 3);
            g.fillRect (80 - w, y, w * 2, 1);
        }
    }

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
    sprite (key, 80.0f - float (im.getWidth()) / 2, figY);

    // Crossing the surface in water throws up a three-frame splash.
    if (water && under != wasUnder) splashAt = t;
    wasUnder = under;
    if (water && t - splashAt < 24 && ! reducedMotion())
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
