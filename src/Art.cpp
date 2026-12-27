/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SUPERLOVA) */
#include "Art.h"
#include <cmath>
#include <map>
#include <thread>
#include "../common/SwtdPicture.h"

using juce::Colour;
using juce::Image;

namespace {
constexpr float PI = 3.14159265f;

inline juce::uint32 hash2(int x, int y, juce::uint32 seed)
{
    juce::uint32 h = (juce::uint32)x * 374761393u + (juce::uint32)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float hf(juce::uint32 h) { return (float)(h & 0xffffff) / 16777216.0f; }
float vnoise(float x, float y, juce::uint32 seed)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
    float a = hf(hash2(xi, yi, seed)), b = hf(hash2(xi + 1, yi, seed)), c = hf(hash2(xi, yi + 1, seed)), d = hf(hash2(xi + 1, yi + 1, seed));
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
inline float smooth(float a, float b, float x) { float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline juce::uint8 c8(float v) { return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v)); }

struct Rng {
    juce::uint32 s;
    explicit Rng(juce::uint32 seed) : s(seed | 1u) {}
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }
    float bi() { return next() * 2.0f - 1.0f; }
};

std::map<juce::uint64, Image> &cache() { static std::map<juce::uint64, Image> c; return c; }
} // namespace

namespace sn_art {

void releaseCaches() { cache().clear(); }

/* -------------------------------------------------------------------------------- the coat --- */
/* the lamp: over the panel's top right, a little in front of it; the eye: in front of the middle */
const Light LAMP = { 2380.0f, -120.0f, 820.0f, 1500.0f, 520.0f, 3000.0f };

namespace {
struct V3 { float x, y, z; };
inline V3 norm3(V3 a) { float l = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); return { a.x / l, a.y / l, a.z / l }; }
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

/* the coat's height at a point (units): orange peel in three sizes - the finest only shows close up */
inline float peel(float fx, float fy, juce::uint32 seed)
{
    return 0.55f * vnoise(fx * 1.3f, fy * 1.3f, seed) + 0.3f * vnoise(fx * 3.1f, fy * 3.1f, seed + 11)
         + 0.15f * vnoise(fx * 7.3f, fy * 7.3f, seed + 17);
}
}

Image paint(int w, int h, float scale, Colour base, juce::uint32 seed, Light L,
            const std::vector<juce::Rectangle<float>> &wear, const std::vector<Print> &prints, const std::atomic<bool> *abort,
            float grain, float flake, juce::Rectangle<float> part)
{
    /* (part: only that piece of the w x h coat, at this scale - the same grain, oil and dust as the whole has there) */
    const float px0 = part.isEmpty() ? 0.0f : part.getX(), py0 = part.isEmpty() ? 0.0f : part.getY();
    const int fullW = w, fullH = h;
    if (!part.isEmpty()) { w = (int)std::ceil(part.getWidth()); h = (int)std::ceil(part.getHeight()); }
    const int W = (int)std::lround((float)w * scale), H = (int)std::lround((float)h * scale);
    Image img = swtd::picture(Image::RGB, W, H, false);
    const float br = base.getFloatRed() * 255, bg = base.getFloatGreen() * 255, bb = base.getFloatBlue() * 255;
    const V3 lampP = { L.lx, L.ly, L.lz }, eyeP = { L.vx, L.vy, L.vz };
    const float lampD0 = std::sqrt(L.lz * L.lz);
    /* the rows in bands, one band per core */
    int threads = juce::jlimit(1, 16, (int)std::thread::hardware_concurrency());
    std::vector<std::vector<juce::PixelRGB>> out((size_t)threads);
    auto band = [&](int t) {
        int y0 = H * t / threads, y1 = H * (t + 1) / threads;
        auto &px = out[(size_t)t];
        px.resize((size_t)W * (size_t)(y1 - y0));
        const float e = 0.5f / scale;                      /* (the step for the slope: half a pixel) */
        for (int y = y0; y < y1; y++) {
            if (abort && abort->load()) return;
            for (int x = 0; x < W; x++) {
                float fx = px0 + ((float)x + 0.5f) / scale, fy = py0 + ((float)y + 0.5f) / scale;
                /* how much hands polished it here (the grain flattened, a little gloss) */
                float pol = 0;
                for (auto &r : wear) {
                    if (fx < r.getX() - 40 || fx > r.getRight() + 40 || fy < r.getY() - 40 || fy > r.getBottom() + 40) continue;
                    float dx = std::max({ r.getX() - fx, 0.0f, fx - r.getRight() }), dy = std::max({ r.getY() - fy, 0.0f, fy - r.getBottom() });
                    pol = std::max(pol, 1.0f - smooth(0.0f, 40.0f, std::sqrt(dx * dx + dy * dy)));
                }
                if (pol > 0) pol *= 0.5f * vnoise(fx * 0.05f, fy * 0.05f, seed + 5) + 0.25f * vnoise(fx * 0.2f, fy * 0.2f, seed + 6);
                float amp = 0.055f * grain * (1.0f - 0.65f * pol);
                float h0 = peel(fx, fy, seed);
                float hx = (peel(fx + e, fy, seed) - h0) / e, hy = (peel(fx, fy + e, seed) - h0) / e;
                V3 n = norm3({ -hx * amp, -hy * amp, 1.0f });
                /* the coat's gloss: smoother in places (the lamp's reflection shows only there), oil where fingers were */
                /* (the noise turned against the grid, three sizes: no blocks, no edges - a coat is smoother here and there) */
                float gu = fx * 0.8f + fy * 0.6f, gv = -fx * 0.6f + fy * 0.8f;
                float gloss = 0.5f * vnoise(gu * 0.012f, gv * 0.017f, seed + 21) + 0.3f * vnoise(gu * 0.031f + 7.3f, gv * 0.029f, seed + 22)
                            + 0.2f * vnoise(gu * 0.083f, gv * 0.077f + 3.1f, seed + 23);
                gloss = 0.3f + 0.6f * smooth(0.25f, 0.8f, gloss) + 0.5f * pol;
                float oil = 0, dark = 0;
                for (auto &pr : prints) {
                    float dx = fx - pr.at.x, dy = fy - pr.at.y;
                    if (dx * dx + dy * dy > pr.size * pr.size * 2.2f) continue;
                    float ca = std::cos(pr.angle), sa = std::sin(pr.angle);
                    float u = (dx * ca + dy * sa) / pr.size, v = (-dx * sa + dy * ca) / (pr.size * 1.3f);
                    float rr = u * u + v * v;
                    if (rr > 1.2f) continue;
                    float m = (1.0f - smooth(0.55f, 1.15f, rr)) * (0.6f + 0.4f * vnoise(fx * 0.4f, fy * 0.4f, pr.seed));
                    float rad = std::sqrt(u * u + v * v * 0.8f) * pr.size;
                    float ridge = 0.5f + 0.5f * std::sin(rad * 12.0f + 1.2f * vnoise(fx * 0.6f, fy * 0.6f, pr.seed + 1) + std::atan2(v, u) * 0.3f);
                    oil = std::max(oil, m * ridge);
                    dark = std::max(dark, m * 0.03f);
                }
                /* the light */
                V3 p = { fx, fy, 0 };
                V3 toL = { lampP.x - p.x, lampP.y - p.y, lampP.z };
                float dist = std::sqrt(dot3(toL, toL));
                V3 l = { toL.x / dist, toL.y / dist, toL.z / dist };
                V3 v = norm3({ eyeP.x - p.x, eyeP.y - p.y, eyeP.z });
                V3 hv = norm3({ l.x + v.x, l.y + v.y, l.z + v.z });
                float att = (lampD0 * lampD0) / (dist * dist) * 0.65f + 0.35f;    /* (and the room's light) */
                float diff = std::max(0.0f, dot3(n, l));
                float nh = std::max(0.0f, dot3(n, hv));
                float shin = 18.0f + 90.0f * gloss + 300.0f * oil;
                float spec = (0.03f + 0.13f * gloss * gloss + 0.5f * oil) * std::pow(nh, shin) * att + 0.05f * std::pow(nh, 7.0f) * att;
                float slow = (vnoise(fx * 0.006f, fy * 0.006f, seed + 3) - 0.5f) * 0.05f;
                float k = (0.6f + 0.5f * diff * att) * (1.0f + slow - dark) + (h0 - 0.5f) * 0.04f;
                /* the metallic flake in the lacquer: each speck tilted its own way, a few catch the lamp */
                if (flake > 0.0f) {
                    int cx = (int)std::floor(fx * 1.6f), cy = (int)std::floor(fy * 1.6f);
                    juce::uint32 hh = hash2(cx, cy, seed + 77);
                    float tx = (hf(hh) - 0.5f) * 0.9f, ty = (hf(hh * 2654435761u) - 0.5f) * 0.9f;
                    V3 nf = norm3({ n.x + tx, n.y + ty, n.z });
                    float fl = std::max(0.0f, dot3(nf, hv));
                    spec += flake * (0.25f + 0.75f * gloss) * std::pow(fl, 90.0f) * att * 0.9f;
                    k += flake * (hf(hh * 7u) - 0.5f) * 0.05f;
                }
                float s255 = spec * 255.0f;
                px[(size_t)(y - y0) * (size_t)W + (size_t)x] = juce::PixelRGB();
                auto &q = px[(size_t)(y - y0) * (size_t)W + (size_t)x];
                q.setARGB(255, c8(br * k + s255), c8(bg * k + s255 * 0.96f), c8(bb * k + s255 * 0.88f));   /* (a warm lamp) */
            }
        }
    };
    std::vector<std::thread> pool;
    for (int t = 1; t < threads; t++) pool.emplace_back(band, t);
    band(0);
    for (auto &th : pool) th.join();
    if (abort && abort->load()) return {};
    {
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        for (int t = 0; t < threads; t++) {
            int y0 = H * t / threads, y1 = H * (t + 1) / threads;
            for (int y = y0; y < y1; y++)
                for (int x = 0; x < W; x++) {
                    auto &q = out[(size_t)t][(size_t)(y - y0) * (size_t)W + (size_t)x];
                    bd.setPixelColour(x, y, Colour(q.getRed(), q.getGreen(), q.getBlue()));
                }
        }
    }
    /* dust: specks, lint, a hair or two; brighter where the lamp catches them; under the controls (drawn later) */
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::translation(-px0, -py0).scaled(scale));
        Rng r(seed * 31u + 7u);
        int n = fullW * fullH / 2400;
        for (int k = 0; k < n; k++) {
            float x = r.next() * (float)fullW, y = r.next() * (float)fullH, s = 0.2f + r.next() * r.next() * 1.0f;
            float d2 = (x - L.lx) * (x - L.lx) + (y - L.ly) * (y - L.ly);
            float lit = 0.5f + 0.5f * std::exp(-d2 / (900.0f * 900.0f));
            g.setColour(Colour::greyLevel(0.55f + 0.35f * r.next()).withAlpha((0.14f + 0.32f * r.next()) * lit + 0.05f));
            g.fillEllipse(x, y, s, s * (0.7f + 0.5f * r.next()));
        }
        for (int k = 0; k < n / 40; k++) {
            float x = r.next() * (float)fullW, y = r.next() * (float)fullH, a = r.next() * 2 * PI, len = 3.0f + r.next() * 9.0f;
            juce::Path p;
            p.startNewSubPath(x, y);
            p.quadraticTo(x + std::cos(a) * len * 0.5f + r.bi() * 2, y + std::sin(a) * len * 0.5f + r.bi() * 2,
                          x + std::cos(a + r.bi() * 0.6f) * len, y + std::sin(a + r.bi() * 0.6f) * len);
            g.setColour(Colour::greyLevel(0.7f).withAlpha(0.14f + 0.14f * r.next()));
            g.strokePath(p, juce::PathStrokeType(0.18f + 0.15f * r.next()));
        }
    }
    return img;
}

/* ----------------------------------------------------------------------- hardware details --- */
void screw(juce::Graphics &g, juce::Point<float> c, float r, juce::uint32 seed, bool black)
{
    Rng rn(seed);
    g.setColour(Colour(0x90000000)); g.fillEllipse(c.x - r - 0.6f, c.y - r + 0.9f, r * 2 + 1.2f, r * 2 + 1.2f);
    juce::ColourGradient body(Colour(black ? 0xff4a4b4e : 0xffc9cbcd), c.x + r * 0.5f, c.y - r * 0.6f,
                              Colour(black ? 0xff0c0c0d : 0xff4a4c50), c.x - r * 0.6f, c.y + r * 0.8f, true);
    g.setGradientFill(body); g.fillEllipse(c.x - r, c.y - r, r * 2, r * 2);
    g.setColour(Colour(0x60000000)); g.drawEllipse(c.x - r, c.y - r, r * 2, r * 2, 0.6f);
    float a = rn.next() * PI;
    for (int k = 0; k < 2; k++) {
        float aa = a + (float)k * PI * 0.5f, sx = std::cos(aa) * r * 0.62f, sy = std::sin(aa) * r * 0.62f;
        g.setColour(Colour(0xe0050506)); g.drawLine(c.x - sx, c.y - sy, c.x + sx, c.y + sy, r * 0.28f);
        g.setColour(Colour(black ? 0x30ffffff : 0x40ffffff)); g.drawLine(c.x - sx + 0.3f, c.y - sy + 0.4f, c.x + sx + 0.3f, c.y + sy + 0.4f, r * 0.08f);
    }
    /* the lamp on its dome, a little; a scratch now and then */
    g.setColour(Colour(0x38fff6e8)); g.fillEllipse(c.x + r * 0.1f, c.y - r * 0.75f, r * 0.6f, r * 0.35f);
    if (rn.next() > 0.5f) {
        g.setColour(Colour(0x30ffffff));
        float a2 = rn.next() * 2 * PI;
        g.drawLine(c.x + std::cos(a2) * r * 0.3f, c.y + std::sin(a2) * r * 0.3f, c.x + std::cos(a2) * r * 0.9f, c.y + std::sin(a2) * r * 0.9f, 0.3f);
    }
}

void recess(juce::Graphics &g, juce::Rectangle<float> r, float corner, float depth)
{
    for (int i = 0; i < 6; i++) {
        float t = (float)i / 5.0f;
        g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.16f * (1.0f - t)));
        g.drawRoundedRectangle(r.expanded(depth * t * 0.6f).translated(0, -depth * 0.25f * (1 - t)), corner + depth * t * 0.5f, 1.0f);
    }
    g.setColour(Colour(0x22ffffff));
    g.drawLine(r.getX() + corner, r.getBottom() + 0.8f, r.getRight() - corner, r.getBottom() + 0.8f, 0.8f);
}

void jack(juce::Graphics &g, juce::Point<float> c, float r)
{
    juce::ColourGradient nut(Colour(0xffe2e3e5), c.x + r * 0.4f, c.y - r * 0.6f, Colour(0xff55575b), c.x - r * 0.5f, c.y + r * 0.7f, true);
    g.setColour(Colour(0x80000000)); g.fillEllipse(c.x - r - 1.5f, c.y - r + 2.0f, r * 2 + 3, r * 2 + 3);
    juce::Path hex;
    for (int i = 0; i < 6; i++) {
        float a = PI / 6 + (float)i * PI / 3;
        juce::Point<float> p(c.x + std::cos(a) * r, c.y + std::sin(a) * r);
        if (i == 0) hex.startNewSubPath(p); else hex.lineTo(p);
    }
    hex.closeSubPath();
    g.setGradientFill(nut); g.fillPath(hex);
    g.setColour(Colour(0x60000000)); g.strokePath(hex, juce::PathStrokeType(0.6f));
    /* the chrome sleeve, the hole */
    float s = r * 0.72f;
    juce::ColourGradient sl(Colour(0xfff2f2f3), c.x + s * 0.5f, c.y - s * 0.5f, Colour(0xff6a6c70), c.x - s * 0.6f, c.y + s * 0.6f, true);
    g.setGradientFill(sl); g.fillEllipse(c.x - s, c.y - s, s * 2, s * 2);
    float h = r * 0.46f;
    g.setColour(Colour(0xff0b0b0c)); g.fillEllipse(c.x - h, c.y - h, h * 2, h * 2);
    g.setColour(Colour(0x30ffffff)); g.drawEllipse(c.x - h, c.y - h, h * 2, h * 2, 0.6f);
}

void led(juce::Graphics &g, juce::Point<float> c, float r, Colour col, float on)
{
    on = juce::jlimit(0.0f, 1.0f, on);
    if (on > 0.02f) {
        juce::ColourGradient glow(col.withAlpha(0.42f * on), c.x, c.y, col.withAlpha(0.0f), c.x + r * 4.0f, c.y, true);
        glow.addColour(0.45, col.withAlpha(0.12f * on));
        g.setGradientFill(glow); g.fillEllipse(c.x - r * 4.0f, c.y - r * 4.0f, r * 8, r * 8);
    }
    g.setColour(Colour(0xc0000000)); g.fillEllipse(c.x - r - 0.8f, c.y - r - 0.6f, r * 2 + 1.6f, r * 2 + 1.6f);
    Colour off = col.withMultipliedBrightness(0.28f).withMultipliedSaturation(0.7f);
    Colour lit = off.interpolatedWith(col.brighter(0.25f), on);
    juce::ColourGradient body(lit.brighter(0.3f), c.x + r * 0.3f, c.y - r * 0.4f, lit.darker(0.5f), c.x - r * 0.5f, c.y + r * 0.7f, true);
    g.setGradientFill(body); g.fillEllipse(c.x - r, c.y - r, r * 2, r * 2);
    g.setColour(Colour(0x90ffffff).withAlpha(0.35f + 0.4f * on));
    g.fillEllipse(c.x + r * 0.05f, c.y - r * 0.62f, r * 0.55f, r * 0.4f);
}

void scratch(juce::Graphics &g, juce::Point<float> a, float angle, float length, float bend, float deep, juce::uint32 seed)
{
    Rng rn(seed);
    /* the line: never quite straight - it skips where the tool lifted, it wavers */
    const int N = std::max(8, (int)(length / 1.5f));
    std::vector<juce::Point<float>> pts;
    float ca = std::cos(angle), sa = std::sin(angle);
    for (int i = 0; i <= N; i++) {
        float t = (float)i / (float)N;
        float off = bend * 4.0f * t * (1 - t) * length * 0.15f + 0.35f * vnoise(t * 9.0f, 0.5f, seed) - 0.17f;
        pts.push_back({ a.x + ca * t * length - sa * off, a.y + sa * t * length + ca * off });
    }
    for (int pass = 0; pass < 3; pass++)
        for (int i = 0; i < N; i++) {
            float t = (float)i / (float)N;
            /* deepest in its middle, fading at both ends; gaps where it skipped */
            float w = std::sin(t * PI);
            w = std::pow(w, 0.6f) * (0.35f + 0.65f * vnoise(t * 6.0f, 1.5f, seed + 7));
            if (vnoise(t * 14.0f, 3.0f, seed + 9) < 0.22f) continue;
            float d = deep * w;
            if (d < 0.03f) continue;
            if (pass == 0) { g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.35f * d)); g.drawLine(pts[(size_t)i].x - 0.4f, pts[(size_t)i].y + 0.6f, pts[(size_t)i + 1].x - 0.4f, pts[(size_t)i + 1].y + 0.6f, 0.4f + 1.1f * d); }
            else if (pass == 1) { g.setColour(Colour(0xff9da1a7).withAlpha(0.25f + 0.6f * d)); g.drawLine(juce::Line<float>(pts[(size_t)i], pts[(size_t)i + 1]), 0.25f + 0.7f * d); }
            else if (d > 0.4f && rn.next() > 0.35f) { g.setColour(Colour(0xfff4f2ee).withAlpha(0.25f * d)); g.drawLine(juce::Line<float>(pts[(size_t)i], pts[(size_t)i + 1]), 0.2f); }
        }
    /* a few hairlines beside it (the same knock) */
    for (int k = 0; k < 2; k++) {
        float t0 = 0.2f + 0.5f * rn.next(), off = (rn.next() > 0.5f ? 1.0f : -1.0f) * (1.5f + rn.next() * 2.0f);
        juce::Point<float> p0(a.x + ca * t0 * length - sa * off, a.y + sa * t0 * length + ca * off);
        float l2 = length * (0.1f + 0.2f * rn.next());
        g.setColour(Colour(0xff9da1a7).withAlpha(0.15f + 0.15f * deep));
        g.drawLine(p0.x, p0.y, p0.x + ca * l2, p0.y + sa * l2, 0.2f);
    }
}

void chip(juce::Graphics &g, juce::Rectangle<float> r, int corner, juce::uint32 seed)
{
    /* the outline: from the corner, a ragged edge (paint flakes off in bites) */
    float cx = corner & 1 ? r.getRight() : r.getX(), cy = corner & 2 ? r.getBottom() : r.getY();
    float sx = corner & 1 ? -1.0f : 1.0f, sy = corner & 2 ? -1.0f : 1.0f;
    juce::Path p;
    p.startNewSubPath(cx, cy);
    const int N = 48;
    for (int i = 0; i <= N; i++) {
        float a = (float)i / (float)N * PI * 0.5f;
        /* (big, soft bites, a little jagged only at their rims) */
        float rr = (0.6f + 0.4f * vnoise((float)i * 0.12f, 0.3f, seed)) * (0.93f + 0.07f * vnoise((float)i * 0.9f, 2.1f, seed + 3));
        p.lineTo(cx + sx * std::cos(a) * r.getWidth() * rr, cy + sy * std::sin(a) * r.getHeight() * rr);
    }
    p.closeSubPath();
    juce::Graphics::ScopedSaveState clipToPanel(g);
    g.reduceClipRegion(r.toNearestInt());
    /* the paint's broken edge: raised, light on the lamp side; under it the bare metal, brushed and dull */
    g.setColour(Colour(0x70000000)); g.strokePath(p, juce::PathStrokeType(1.6f));
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(p);
    juce::ColourGradient al(Colour(0xffa9acb0), r.getRight(), r.getY(), Colour(0xff5d6064), r.getX(), r.getBottom(), false);
    g.setGradientFill(al); g.fillRect(r.expanded(2));
    Rng rn(seed);
    for (int k = 0; k < 60; k++) {
        float y = r.getY() + rn.next() * r.getHeight();
        g.setColour(rn.next() > 0.5f ? Colour(0x22ffffff) : Colour(0x20000000));
        g.drawLine(r.getX(), y, r.getRight(), y + rn.bi() * 0.8f, 0.3f);
    }
    /* grime worked into it, a little oxidised */
    for (int k = 0; k < 30; k++) {
        float x = r.getX() + rn.next() * r.getWidth(), y = r.getY() + rn.next() * r.getHeight(), s = 0.5f + rn.next() * 2.5f;
        g.setColour(Colour(0xff2b2a27).withAlpha(0.15f + 0.25f * rn.next())); g.fillEllipse(x, y, s, s * 0.7f);
    }
    g.setColour(Colour(0x60e8e6e0)); g.strokePath(p, juce::PathStrokeType(0.6f), juce::AffineTransform::translation(0.5f, -0.6f));
}

void glassScratch(juce::Graphics &g, juce::Point<float> a, juce::Point<float> b, float bend, juce::uint32 seed)
{
    const int N = 60;
    juce::Point<float> n(-(b.y - a.y), b.x - a.x);
    float len = n.getDistanceFromOrigin();
    n = n / len;
    for (int i = 0; i < N; i++) {
        float t0 = (float)i / N, t1 = (float)(i + 1) / N;
        auto at = [&](float t) { float o = bend * 4.0f * t * (1 - t) * len * 0.1f + 0.3f * (vnoise(t * 11.0f, 0.2f, seed) - 0.5f); return a + (b - a) * t + n * o; };
        /* glass shows a scratch only where it throws the light back: brighter in a stretch, all but gone elsewhere */
        float catchL = std::pow(std::max(0.0f, std::sin((t0 * 1.6f + 0.15f) * PI)), 3.0f) * (0.5f + 0.5f * vnoise(t0 * 8.0f, 1.0f, seed + 2));
        if (vnoise(t0 * 18.0f, 4.0f, seed + 5) < 0.18f) continue;
        g.setColour(Colour(0xffeef4ff).withAlpha(0.05f + 0.5f * catchL));
        g.drawLine(juce::Line<float>(at(t0), at(t1)), 0.35f + 0.25f * catchL);
        if (catchL > 0.5f) { g.setColour(Colour(0xffeef4ff).withAlpha(0.08f * catchL)); g.drawLine(juce::Line<float>(at(t0), at(t1)), 2.2f); }
    }
}

/* ------------------------------------------------------------------------------------- knobs --- */
Image knob(float d, juce::uint32 seed, float scale)
{
    juce::uint64 key = (6ull << 60) ^ ((juce::uint64)(int)(scale * 4) << 52) ^ ((juce::uint64)(int)(d * 10) << 32) ^ seed;
    auto it = cache().find(key);
    if (it != cache().end()) return it->second;
    Rng rn(seed);
    float size = d + 30.0f;
    Image img(Image::ARGB, (int)(size * scale), (int)(size * scale), true, juce::SoftwareImageType());   /* (pixels written below: never on the GPU) */
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(scale));
    float c = size * 0.5f, R = d * 0.5f;
    for (int i = 0; i < 8; i++) {
        float t = (float)i / 7.0f;
        g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.12f * (1 - t)));
        float rr = R + 2.0f + t * 10.0f;
        g.fillEllipse(c - rr - 3.0f, c - rr + 4.0f, rr * 2, rr * 2);
    }
    /* the Supernova knob, rendered like the caps: per pixel from its shape, lit by the lamp (above right), seen from
       straight above. A short skirt with fine knurling (the ribs catch the lamp on one side), a gap, then the big flat
       cap barely domed, its edge rounded. Satin black plastic: a soft wide highlight like a softbox, never a hot spot;
       the surface never perfectly smooth. Each its own: a shade of the black, a thumb-polished patch, dust. */
    {   /* the contact shadow: tight and dark right at its foot */
        juce::ColourGradient ao(Colour(0x90000000), c - 1.0f, c + 1.5f, Colour(0x00000000), c - 1.0f + R + 5.0f, c + 1.5f, true);
        ao.addColour((double)(R - 1.0f) / (R + 5.0f), Colour(0x90000000));
        g.setGradientFill(ao); g.fillEllipse(c - 1.0f - R - 5.0f, c + 1.5f - R - 5.0f, (R + 5.0f) * 2, (R + 5.0f) * 2);
    }
    const V3 l = norm3({ 0.42f, -0.55f, 0.72f }), eye = { 0, 0, 1 };
    const V3 hv = norm3({ l.x, l.y, l.z + 1.0f });
    const float T = R * 0.81f, tone = 0.88f + 0.24f * rn.next(), polish = rn.next() > 0.45f ? 0.5f + 0.5f * rn.next() : 0.0f;
    const float px = (rn.next() - 0.5f) * T * 0.5f, py = (rn.next() - 0.3f) * T * 0.4f;
    const juce::uint32 ns = seed * 13u + 5u;
    const int NR = 64;
    {
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::readWrite);
    const int IW = img.getWidth(), SS = scale >= 1.9f ? 2 : 3;
    for (int yy = 0; yy < IW; yy++)
        for (int xx = 0; xx < IW; xx++) {
            float cr = 0, cgr = 0, cb = 0, cov = 0;
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++) {
                    float x = ((float)xx + ((float)sx + 0.5f) / SS) / scale - c, y = ((float)yy + ((float)sy + 0.5f) / SS) / scale - c;
                    float r = std::sqrt(x * x + y * y);
                    if (r > R) continue;
                    float ux = r > 0 ? x / r : 0, uy = r > 0 ? y / r : 0;
                    float a = std::atan2(x, -y);
                    V3 n; float alb, rough, ao = 1.0f;
                    if (r > T + 1.4f) {
                        /* the skirt: sloping out and down, ribbed; its outer edge rolls away */
                        float rib = std::sin(a * (float)NR);
                        float slope = 0.55f + 1.6f * smooth(R - 2.2f, R, r);
                        n = norm3({ ux * slope + rib * 0.45f * uy, uy * slope - rib * 0.45f * ux, 1.0f });
                        alb = 0.07f * tone * (0.9f + 0.1f * rib);
                        rough = 0.75f;
                        ao = 0.55f + 0.45f * smooth(T + 1.4f, T + 4.0f, r);
                        if (vnoise(a * 30.0f, r * 0.8f, ns + 3) > 0.83f) alb += 0.05f;   /* (dust in the ribs) */
                    } else if (r > T) {
                        n = { ux * 0.3f, uy * 0.3f, 1.0f }; n = norm3(n);
                        alb = 0.02f; rough = 1.0f; ao = 0.35f;
                    } else {
                        /* the cap: barely domed, its rim rounded over */
                        float e = T - r, bev = 1.0f - smooth(0.0f, 2.6f, e);
                        float k = 0.20f * r / T + 1.8f * bev * bev;
                        float nx = ux * k + 0.012f * (vnoise(x * 2.5f, y * 2.5f, ns) - 0.5f), ny = uy * k + 0.012f * (vnoise(x * 2.5f + 9.0f, y * 2.5f, ns) - 0.5f);
                        n = norm3({ nx, ny, 1.0f });
                        alb = 0.085f * tone * (0.96f + 0.08f * vnoise(x * 0.9f, y * 0.9f, ns + 7));
                        float pd = std::sqrt((x - px) * (x - px) + (y - py) * (y - py) * 1.6f);
                        rough = 0.62f - 0.25f * polish * (1.0f - smooth(0.0f, T * 0.5f, pd));
                        ao = 0.92f + 0.08f * smooth(0.0f, 3.0f, e);
                    }
                    float diff = std::max(0.0f, dot3(n, l));
                    /* the softbox: how close the mirrored view comes to the lamp, wide and soft for satin */
                    float nv = dot3(n, eye);
                    V3 rv = { 2 * nv * n.x - eye.x, 2 * nv * n.y - eye.y, 2 * nv * n.z - eye.z };
                    float rl = dot3(rv, l);
                    float box = smooth(0.62f + 0.2f * (1.0f - rough), 0.995f, rl);
                    float spec = (0.10f + 0.30f * (1.0f - rough)) * box + 0.10f * std::pow(std::max(0.0f, dot3(n, hv)), 6.0f + 30.0f * (1.0f - rough));
                    float fres = 0.05f * std::pow(1.0f - std::max(0.0f, nv), 3.0f);
                    float lv = alb * (0.30f + 0.95f * diff) * ao;
                    float sp = (spec + fres) * ao;
                    cr += lv + sp * 1.0f; cgr += lv + sp * 0.98f; cb += lv * 1.05f + sp * 0.95f; cov += 1.0f;
                }
            if (cov <= 0) continue;
            float al = cov / (float)(SS * SS);
            Colour col = Colour::fromFloatRGBA(juce::jlimit(0.0f, 1.0f, cr / cov), juce::jlimit(0.0f, 1.0f, cgr / cov), juce::jlimit(0.0f, 1.0f, cb / cov), 1.0f);
            Colour under = bd.getPixelColour(xx, yy);
            bd.setPixelColour(xx, yy, under.interpolatedWith(col, al).withAlpha(juce::jmax(under.getFloatAlpha(), al)));
        }
    }
    /* specks of dust on the cap */
    for (int k = 0; k < 3; k++)
        if (rn.next() > 0.4f) {
            float a = rn.next() * 2 * PI, d = rn.next() * T * 0.9f;
            g.setColour(Colour(0x60c8c4bc)); g.fillEllipse(c + std::sin(a) * d, c - std::cos(a) * d, 0.5f + rn.next() * 0.5f, 0.4f + rn.next() * 0.4f);
        }
    cache()[key] = img;
    return img;
}

void powerButton(juce::Graphics &g, juce::Rectangle<float> r)
{
    recess(g, r.expanded(3.0f), 4.0f, 3.5f);
    g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(r.expanded(3.0f), 4.0f);
    juce::ColourGradient body(Colour(0xff2a2b2e), r.getRight(), r.getY(), Colour(0xff0b0b0c), r.getX(), r.getBottom(), false);
    g.setGradientFill(body); g.fillRoundedRectangle(r, 3.0f);
    auto in = r.reduced(r.getWidth() * 0.12f);
    juce::ColourGradient dish(Colour(0xff0e0e0f), in.getX(), in.getY(), Colour(0xff222326), in.getX(), in.getBottom(), false);
    g.setGradientFill(dish); g.fillRoundedRectangle(in, 2.0f);
    g.setColour(Colour(0x30ffffff)); g.drawLine(r.getX() + 3, r.getY() + 1, r.getRight() - 3, r.getY() + 1, 0.8f);
}


/* the Supernova's buttons: a round rubber cap in a dark collar, a red lamp under it (lit, the whole cap glows) */
/* a button's cap, per pixel from its shape: soft matte plastic, a rounded edge, a shallow dish on top where the finger
   goes, lit by the same lamp as the knobs; switched on, red light comes through it from below (brightest over the LED),
   the surface still catching the lamp */
static Image buttonCap(float r, float lit, bool down, juce::uint32 seed, float scale)
{
    seed = seed % 12u + 1u;
    const int lq = (int)std::lround(lit * 8.0f);
    lit = (float)lq / 8.0f;
    juce::uint64 key = (12ull << 60) ^ ((juce::uint64)(int)(scale * 4) << 48) ^ ((juce::uint64)(int)(r * 10) << 32) ^ ((juce::uint64)lq << 16) ^ ((juce::uint64)down << 24) ^ seed;
    auto &cc = cache();
    if (auto it = cc.find(key); it != cc.end()) return it->second;
    Rng rn(seed * 977u);
    const float size = r * 2 + 4.0f, c = size * 0.5f, tone = 0.88f + 0.22f * rn.next(), wear = rn.next();
    const V3 l = norm3({ 0.42f, -0.55f, 0.72f }), hv = norm3({ l.x, l.y, l.z + 1.0f });
    const int N = (int)std::ceil(size * scale), SS = scale >= 1.9f ? 2 : 3;
    Image img(Image::ARGB, N, N, true, juce::SoftwareImageType());
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    for (int yy = 0; yy < N; yy++)
        for (int xx = 0; xx < N; xx++) {
            float cr = 0, cg = 0, cb = 0, cov = 0;
            for (int q = 0; q < SS * SS; q++) {
                float x = ((float)xx + ((float)(q % SS) + 0.5f) / (float)SS) / scale - c, y = ((float)yy + ((float)(q / SS) + 0.5f) / (float)SS) / scale - c;
                float d = std::sqrt(x * x + y * y);
                if (d > r) continue;
                float ux = d > 0 ? x / d : 0, uy = d > 0 ? y / d : 0, e = r - d;
                float bev = 1.0f - smooth(0.0f, 4.6f, e);
                float k = 2.1f * bev * bev - 0.20f * smooth(0.0f, r * 0.75f, d) * (1.0f - bev);
                float n1 = vnoise(x * 3.2f, y * 3.2f, seed), n2 = vnoise(x * 3.2f + 9.0f, y * 3.2f, seed);
                V3 n = norm3({ ux * k + 0.05f * (n1 - 0.5f), uy * k + 0.05f * (n2 - 0.5f), 1.0f });
                float diff = std::max(0.0f, dot3(n, l)), nh = std::max(0.0f, dot3(n, hv));
                float ao = 0.45f + 0.55f * smooth(0.0f, 2.2f, e);
                float gl = wear * (1.0f - smooth(0.0f, r * 0.6f, d));
                float spec = 0.10f * std::pow(nh, 9.0f) + (0.05f + 0.07f * gl) * std::pow(nh, 40.0f);
                float lv = 0.115f * tone * (0.28f + 0.95f * diff) * ao, sp = spec * ao * (down ? 0.6f : 1.0f);
                /* the light through it: a hot middle over the LED, the thick edge darker and deeper */
                float t = d / r, hot = std::exp(-t * t * 3.2f), body = 1.0f - 0.62f * smooth(0.35f, 1.0f, t);
                float em = lit * body * (0.93f + 0.07f * n1);
                cr += lv * (1 - 0.5f * lit) + sp + em * (0.80f + 0.35f * hot);
                cg += lv * (1 - 0.7f * lit) + sp * 0.98f + em * (0.075f + 0.52f * hot * hot);
                cb += lv * 1.05f * (1 - 0.7f * lit) + sp * 0.95f + em * (0.045f + 0.34f * hot * hot);
                cov += 1.0f;
            }
            if (cov <= 0) continue;
            auto v = [&](float a) { return juce::jlimit(0.0f, 1.0f, a / cov); };
            bd.setPixelColour(xx, yy, Colour::fromFloatRGBA(v(cr), v(cg), v(cb), cov / (float)(SS * SS)));
        }
    cc[key] = img;
    return img;
}

void rubberButton(juce::Graphics &g, juce::Point<float> c, float r, float lit, bool down, juce::uint32 seed)
{
    Rng rn(seed);
    /* the pilot LED beside the cap ("in use": a route, a source that is heard): lit < 0 the LED alone, lit >= 2 the
       cap (lit - 2) and the LED */
    const bool pilot = lit < -0.5f || lit > 1.5f;
    if (lit > 1.5f) lit -= 2.0f;
    lit = juce::jlimit(0.0f, 1.0f, lit);
    /* the glow on the panel round it */
    if (lit > 0.02f) {
        juce::ColourGradient halo(Colour(0xffff3a1c).withAlpha(0.22f * lit), c.x, c.y, Colour(0x00ff2a12), c.x + r * 2.0f, c.y, true);
        g.setGradientFill(halo); g.fillEllipse(c.x - r * 2.0f, c.y - r * 2.0f, r * 4.0f, r * 4.0f);
    }
    /* the hole in the panel (its far edge catching the lamp), the cap standing in it, its shadow away from the lamp */
    {
        const float h = down ? 0.4f : 1.0f;
        juce::ColourGradient sh(Colour(0x78000000), c.x - 2.5f * h, c.y + 3.5f * h, Colour(0x00000000), c.x - 2.5f * h + r + 7.0f, c.y + 3.5f * h, true);
        sh.addColour((double)(r - 1.0f) / (r + 7.0f), Colour(0x78000000));
        g.setGradientFill(sh); g.fillEllipse(c.x - 2.5f * h - r - 7.0f, c.y + 3.5f * h - r - 7.0f, (r + 7.0f) * 2, (r + 7.0f) * 2);
    }
    g.setColour(Colour(0xff060709)); g.fillEllipse(c.x - r - 1.5f, c.y - r - 1.5f, r * 2 + 3.0f, r * 2 + 3.0f);
    {
        juce::Path e; e.addCentredArc(c.x, c.y, r + 1.7f, r + 1.7f, 0, 2.6f, 5.2f, true);
        g.setColour(Colour(0x38d0dcff)); g.strokePath(e, juce::PathStrokeType(0.7f));
    }
    {
        float sc = juce::jlimit(1.0f, 3.0f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
        auto img = buttonCap(r, lit, down, seed, sc);
        const float size = (float)img.getWidth() / sc, mid = r + 2.0f;
        g.setOpacity(1.0f); g.drawImage(img, juce::Rectangle<float>(c.x - mid, c.y - mid + (down ? 0.6f : 0.0f), size, size));
    }
    juce::ignoreUnused(rn);
    if (pilot) {
        /* a 3 mm LED in a black bezel, up and right of the cap: clearly not the button itself */
        juce::Point<float> p(c.x + r + 10.0f, c.y - r - 1.0f);
        juce::ColourGradient halo(Colour(0x55ff2a12), p.x, p.y, Colour(0x00ff2a12), p.x + 9.0f, p.y, true);
        g.setGradientFill(halo); g.fillEllipse(p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f);
        g.setColour(Colour(0xff0a0a0b)); g.fillEllipse(p.x - 4.2f, p.y - 4.2f, 8.4f, 8.4f);
        juce::ColourGradient led(Colour(0xffffb08a), p.x + 0.8f, p.y - 1.0f, Colour(0xffc0180c), p.x - 2.6f, p.y + 2.8f, true);
        g.setGradientFill(led); g.fillEllipse(p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
        g.setColour(Colour(0xb0ffffff)); g.fillEllipse(p.x + 0.2f, p.y - 2.0f, 1.6f, 1.1f);
    }
}

/* the VFD: its glass (smoked, a band of the room in it) */
void vfdGlass(juce::Graphics &g, juce::Rectangle<float> r)
{
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    juce::Path band;
    float x0 = r.getX() + r.getWidth() * 0.58f;
    band.startNewSubPath(x0, r.getY());
    band.lineTo(x0 + r.getWidth() * 0.22f, r.getY());
    band.lineTo(x0 + r.getWidth() * 0.02f, r.getBottom());
    band.lineTo(x0 - r.getWidth() * 0.2f, r.getBottom());
    band.closeSubPath();
    juce::ColourGradient fade(Colour(0x12ffffff), x0, r.getY(), Colour(0x00ffffff), x0 - r.getWidth() * 0.1f, r.getBottom(), false);
    g.setGradientFill(fade); g.fillPath(band);
    juce::ColourGradient top(Colour(0x14ffffff), r.getX(), r.getY(), Colour(0x00ffffff), r.getX(), r.getY() + r.getHeight() * 0.35f, false);
    g.setGradientFill(top); g.fillRect(r.withHeight(r.getHeight() * 0.35f));
    Rng rn(0x0F0Du);
    for (int k = 0; k < 40; k++) {
        float x = r.getX() + rn.next() * r.getWidth(), y = r.getY() + rn.next() * r.getHeight();
        g.setColour(Colour(0xffffffff).withAlpha(0.03f + 0.06f * rn.next()));
        g.fillEllipse(x, y, 0.5f + rn.next(), 0.5f + rn.next() * 0.6f);
    }
}

/* a rack ear's slot: through the panel (the dark behind it), its edge catching the light */
void rackSlot(juce::Graphics &g, juce::Rectangle<float> r)
{
    float rad = r.getHeight() * 0.5f;
    g.setColour(Colour(0x40ffffff)); g.drawRoundedRectangle(r.translated(0.6f, 1.0f), rad, 1.0f);
    g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(r, rad);
    juce::ColourGradient in(Colour(0xff000000), r.getX(), r.getY(), Colour(0xff1a1b1d), r.getX(), r.getBottom(), false);
    g.setGradientFill(in); g.fillRoundedRectangle(r.reduced(1.5f), rad - 1.5f);
    g.setColour(Colour(0x90000000)); g.drawRoundedRectangle(r, rad, 1.2f);
}

/* a rack screw with its nylon washer, in a slot */
void rackScrew(juce::Graphics &g, juce::Point<float> c, float r, juce::uint32 seed)
{
    g.setColour(Colour(0x60000000)); g.fillEllipse(c.x - r * 1.35f - 1.0f, c.y - r * 1.35f + 2.0f, r * 2.7f + 2.0f, r * 2.7f + 2.0f);
    juce::ColourGradient w(Colour(0xffe9e6dc), c.x + r, c.y - r, Colour(0xff9c978a), c.x - r, c.y + r, false);
    g.setGradientFill(w); g.fillEllipse(c.x - r * 1.35f, c.y - r * 1.35f, r * 2.7f, r * 2.7f);
    screw(g, c, r, seed, false);
}

/* ------------------------------------------------------------------- the fader palette (as on SCHULTZ, JD-NEIN) --- */
Image cap(juce::uint32 seed, float scale, float px0, float py0)
{
    juce::uint64 key = (9ull << 60) ^ ((juce::uint64)(int)(scale * 4) << 48) ^ seed;
    auto &cc = cache();
    if (auto it = cc.find(key); it != cc.end()) return it->second;
    Rng rn(seed);
    const int IW = (int)std::ceil(CAP_W * scale), IH = (int)std::ceil(CAP_H * scale);
    Image img(Image::ARGB, IW, IH, true, juce::SoftwareImageType());
    /* the shadow on the panel: soft, away from the lamp */
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(scale));
        for (int i = 0; i < 10; i++) {
            float t = (float)i / 9.0f;
            g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.085f * (1.0f - t)));
            g.fillRoundedRectangle(juce::Rectangle<float>(CAP_CX - 13.5f - 3.5f, CAP_CY - 18.0f + 6.0f, 27.0f, 38.0f).expanded(t * 5.0f), 3.0f + t * 4.0f);
        }
        g.setColour(Colour(0x98000000));
        g.fillRoundedRectangle(juce::Rectangle<float>(CAP_CX - 13.5f - 1.0f, CAP_CY - 18.0f + 2.0f, 27.5f, 38.0f), 3.0f);
    }
    /* the lamp seen from the cap's place, the eye (px0, py0: where it stands, in the panel's units) */
    const Light LAMP = sn_art::LAMP;
    V3 l = norm3({ LAMP.lx - px0, LAMP.ly - py0, LAMP.lz });
    V3 eye = norm3({ LAMP.vx - px0, LAMP.vy - py0, LAMP.vz });
    V3 hv = norm3({ l.x + eye.x, l.y + eye.y, l.z + eye.z });
    const float tilt = rn.bi() * 0.012f, ca = std::cos(tilt), sa = std::sin(tilt);
    const float tint = rn.bi() * 0.018f, wear = rn.next(), polish = 0.3f + 0.5f * rn.next();
    const float A = 13.5f, B = 18.0f, R = 2.4f, FRONT = 3.4f;    /* half width, half depth of the top, its corner; the front face */
    const juce::uint32 ns = seed * 7u + 3u;
    /* the rounded box's signed distance (negative inside) */
    auto sdBox = [](float x, float y, float a, float b, float r) {
        float qx = std::abs(x) - a + r, qy = std::abs(y) - b + r;
        float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
        return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
    };
    auto height = [&](float x, float y) {
        float d = sdBox(x, y, A, B, R);
        float dy = y / B;
        float z = 4.0f + 4.6f * dy * dy;                                        /* the dish the fingertip lies in */
        float ady = std::abs(dy);
        if (ady > 0.30f && ady < 0.90f) {                                       /* the grip: fine ridges across */
            float r0 = std::sin((ady - 0.30f) / 0.60f * 5.0f * PI);
            z += 0.34f * r0 * r0 * smooth(0.0f, 1.6f, -d);
        }
        if (-d < 1.6f) { float t = 1.6f - std::max(0.0f, -d); z -= t * t * 0.55f; }   /* the rounded edge */
        z += 0.015f * vnoise(x * 6.0f, y * 6.0f, ns);                          /* (moulded: never perfectly smooth) */
        return z;
    };
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::readWrite);
    const int SS = 2;                                                           /* (2 x 2 samples a pixel) */
    for (int yy = 0; yy < IH; yy++)
        for (int xx = 0; xx < IW; xx++) {
            float cr = 0, cg = 0, cb = 0, ca2 = 0;
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++) {
                    float ux = ((float)xx + ((float)sx + 0.5f) / SS) / scale - CAP_CX, uy = ((float)yy + ((float)sy + 0.5f) / SS) / scale - CAP_CY;
                    float x = ux * ca + uy * sa, y = -ux * sa + uy * ca;       /* (how it sits: a hair askew) */
                    float r, g2, b2;
                    float dTop = sdBox(x, y, A, B, R);
                    if (dTop <= 0) {
                        const float e = 0.08f;
                        float h0 = height(x, y);
                        V3 n = norm3({ -(height(x + e, y) - h0) / e, -(height(x, y + e) - h0) / e, 1.0f });
                        float alb = 0.15f + tint;
                        bool line = std::abs(y) < 0.95f && std::abs(x) < A - 0.6f;
                        float gl = polish * (1.0f - smooth(0.0f, 0.8f, std::abs(y) / B));   /* (thumbs polish the middle) */
                        if (line) {
                            /* the paint: thinner in the middle where thumbs pass, here and there a little gone */
                            float thin = wear * (1.0f - smooth(2.0f, 9.0f, std::abs(x))) * smooth(0.55f, 0.85f, vnoise(x * 0.7f, 0.5f, ns + 9));
                            alb = (0.90f - 0.08f * vnoise(x * 3.0f, y * 3.0f, ns + 2)) * (1.0f - 0.35f * thin) + (0.15f + tint) * 0.35f * thin;
                        }
                        float diff = std::max(0.0f, dot3(n, l));
                        float nh = std::max(0.0f, dot3(n, hv));
                        float fres = std::pow(1.0f - std::max(0.0f, dot3(n, eye)), 4.0f);
                        float bevel = 1.0f - smooth(0.0f, 1.6f, -dTop);                 /* (the rounded edge: catches the lamp) */
                        float spec = (0.22f + 0.4f * gl) * std::pow(nh, 22.0f + 70.0f * gl) + 0.06f * std::pow(nh, 5.0f) + 0.12f * fres
                                   + 0.55f * bevel * std::pow(nh, 14.0f);
                        if (line) spec *= 0.5f;
                        float lv = alb * (line ? 0.38f + 0.85f * diff : 0.24f + 2.0f * diff * diff);   /* (the dish: its lower slope towards the lamp, the upper one away) */
                        r = lv + spec; g2 = lv + spec * 0.97f; b2 = lv * 1.04f + spec * 0.9f;
                    } else if (std::abs(x) < A && y > 0 && y < B + FRONT && sdBox(x, y - FRONT * 0.5f, A, B + FRONT * 0.5f, 2.0f) <= 0) {
                        /* the front face: facing the eye and down - in its own shadow, a sheen along it */
                        V3 n = norm3({ 0.0f, 0.85f, 0.5f });
                        float t = (y - B) / FRONT;
                        float diff = std::max(0.0f, dot3(n, l));
                        float side = std::abs(x) > A - 2.0f ? (std::abs(x) - (A - 2.0f)) / 2.0f : 0.0f;
                        float lv = (0.12f + tint) * (0.32f + 0.6f * diff) * (1.0f - 0.35f * t) * (1.0f - 0.4f * side);
                        float spec = 0.05f * (1.0f - t) + 0.08f * std::pow(std::max(0.0f, dot3(n, hv)), 8.0f);
                        r = lv + spec; g2 = lv + spec; b2 = lv * 1.04f + spec * 0.92f;
                    } else continue;
                    cr += r; cg += g2; cb += b2; ca2 += 1.0f;
                }
            if (ca2 <= 0) continue;
            float a = ca2 / (float)(SS * SS);
            Colour c = Colour::fromFloatRGBA(juce::jlimit(0.0f, 1.0f, cr / ca2), juce::jlimit(0.0f, 1.0f, cg / ca2), juce::jlimit(0.0f, 1.0f, cb / ca2), 1.0f);
            Colour under = bd.getPixelColour(xx, yy);
            bd.setPixelColour(xx, yy, under.interpolatedWith(c, a).withAlpha(juce::jmax(under.getFloatAlpha(), a)));
        }
    /* a speck of dust on some caps */
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(scale));
        if (rn.next() > 0.45f) {
            float x = CAP_CX + rn.bi() * 14.0f, y = CAP_CY + rn.bi() * 7.0f;
            g.setColour(Colour(0x70c8c8c4)); g.fillEllipse(x, y, 0.35f + rn.next() * 0.4f, 0.3f + rn.next() * 0.3f);
        }
    }
    cc[key] = img;
    return img;
}

void sliderSlot(juce::Graphics &g, juce::Rectangle<float> r)
{
    /* a slit milled through the panel: black inside, the sheet's cut edge showing where the lamp (above right) reaches
       it - the left wall and the lower end -, a thin rounded-over lip */
    const float k = r.getWidth() * 0.5f;
    g.setColour(Colour(0x48000000)); g.drawRoundedRectangle(r.expanded(0.9f), k + 0.9f, 1.4f);
    juce::ColourGradient in(Colour(0xff39435f), r.getX(), 0, Colour(0xff020203), r.getX() + r.getWidth() * 0.45f, 0, false);
    g.setGradientFill(in); g.fillRoundedRectangle(r, k);
    juce::ColourGradient top(Colour(0xf0000000), 0, r.getY(), Colour(0x00000000), 0, r.getY() + 16.0f, false);
    g.setGradientFill(top); g.fillRoundedRectangle(r, k);
    juce::Path e; e.addCentredArc(r.getCentreX(), r.getBottom() - k, k + 0.7f, k + 0.7f, 0, PI * 0.5f, PI * 1.5f, true);
    g.setColour(Colour(0x50c8d6ff)); g.strokePath(e, juce::PathStrokeType(0.8f));
    g.setColour(Colour(0x2cc8d6ff)); g.drawLine(r.getX() - 0.7f, r.getY() + k, r.getX() - 0.7f, r.getBottom() - k, 0.7f);
}

void stripe(juce::Graphics &g, juce::Rectangle<float> r, Colour c, juce::uint32 seed)
{
    Rng rn(seed);
    g.setColour(c.withAlpha(0.92f)); g.fillRect(r);
    juce::ColourGradient sh(Colour(0x18ffffff), r.getX(), r.getY(), Colour(0x14000000), r.getX(), r.getBottom(), false);
    g.setGradientFill(sh); g.fillRect(r);
    /* the print worn: little gaps and scuffs where the coat shows through */
    for (int k = 0; k < (int)(r.getWidth() / 9.0f); k++) {
        float x = r.getX() + rn.next() * r.getWidth(), y = r.getY() + rn.next() * r.getHeight();
        g.setColour(Colour(0xff2b2c2f).withAlpha(0.25f + 0.4f * rn.next()));
        g.fillEllipse(x, y, 0.5f + rn.next() * 1.6f, 0.4f + rn.next() * 0.8f);
    }
}

void ink(Image &layer, float scale, juce::uint32 seed)
{
    {
        juce::Image::BitmapData bd(layer, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < bd.height; y++) {
            auto *row = bd.getLinePointer(y);
            for (int x = 0; x < bd.width; x++) {
                auto *px = (juce::PixelARGB *)(row + x * bd.pixelStride);
                if (px->getAlpha() == 0) continue;
                float u = (float)x / scale, v = (float)y / scale;
                float dens = 0.95f + 0.05f * vnoise(u * 1.3f, v * 1.3f, seed) - 0.06f * vnoise(u * 0.03f, v * 0.03f, seed + 5);
                if (vnoise(u * 3.1f, v * 3.1f, seed + 9) > 0.93f) dens *= 0.7f;   /* (a pinhole) */
                px->multiplyAlpha(juce::jlimit(0.0f, 1.0f, dens));
            }
        }
    }
    juce::ImageConvolutionKernel k(3);
    k.createGaussianBlur(juce::jmax(0.2f, 0.2f * scale));
    k.applyToImage(layer, layer, layer.getBounds());
}

Image photo(float w, float h)
{
    juce::uint64 key = (11ull << 60) ^ ((juce::uint64)(int)w << 24) ^ (juce::uint64)(int)h;
    auto &cc = cache();
    if (auto it = cc.find(key); it != cc.end()) return it->second;
    /* (all of it soft: an eighth of the size is plenty, stretched when drawn) */
    const int IW = (int)std::lround(w / 8.0f), IH = (int)std::lround(h / 8.0f);
    Image img(Image::ARGB, IW, IH, true, juce::SoftwareImageType());
    {
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < IH; y++)
            for (int x = 0; x < IW; x++) {
                float u = ((float)x + 0.5f) / (float)IW, v = ((float)y + 0.5f) / (float)IH;
                float dx = (u - 0.5f) * 2.0f, dy = (v - 0.5f) * 2.0f;
                float vig = smooth(0.55f, 1.6f, std::sqrt(dx * dx * 0.85f + dy * dy * 0.55f));
                float ldx = (u * w - LAMP.lx) / 1400.0f, ldy = (v * h - LAMP.ly) / 1400.0f;
                float fall = smooth(0.15f, 1.6f, std::sqrt(ldx * ldx + ldy * ldy));
                float aD = 0.20f * vig + 0.07f * fall, aL = 0.05f * (1.0f - fall);
                float a = aD + aL * (1.0f - aD), lum = a > 0 ? aL * (1.0f - aD) / a : 0.0f;
                bd.setPixelColour(x, y, Colour::fromFloatRGBA(lum, lum * 0.96f, lum * 0.89f, a));
            }
    }
    cc[key] = img;
    return img;
}

} // namespace sn_art
