/*
  ==============================================================================
    PluginEditor.cpp
    Null Reverb - the window, and the void in the middle of it

    The light really is bent round the hole: rays are traced through a gravity
    field once, when the first window opens. After that each frame only has to
    move the glowing gas along paths that are already known, which is cheap.
  ==============================================================================
*/

#include "PluginEditor.h"
#include <thread>

namespace
{
    constexpr float innerEdge = 2.3f, farthest = 9.0f;
    constexpr int ringCount = 1024, turnCount = 1024;

    // Where one ray crosses the disc of gas
    struct Crossing { float radius = 0.0f, angle = 0.0f, boost = 0.0f; };
    struct Ray { Crossing cross[2]; int count = 0; bool swallowed = false; };

    struct Traced
    {
        static constexpr int w = 1440, h = 720;
        static constexpr float spanX = 1.74f, spanY = 0.87f;
        std::vector<Ray> rays = std::vector<Ray> ((size_t) (w * h));

        struct V
        {
            float x, y, z;
            V operator+ (V o) const { return { x + o.x, y + o.y, z + o.z }; }
            V operator* (float s) const { return { x * s, y * s, z * s }; }
            float dot (V o) const { return x * o.x + y * o.y + z * o.z; }
            V cross (V o) const { return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x }; }
            V unit() const { return *this * (1.0f / std::sqrt (dot (*this))); }
        };

        static Ray trace (float ux, float uy)
        {
            Ray ray;
            const float tilt = -0.17f, c = std::cos (tilt), s = std::sin (tilt);
            const float x = c * ux + s * uy, y = -s * ux + c * uy;
            const V eye { 0.0f, 2.1f, -15.0f }, ahead = (eye * -1.0f).unit();
            const V right = V { 0, 1, 0 }.cross (ahead).unit(), up = ahead.cross (right);
            V v = (ahead + right * (x * 0.62f) + up * (y * 0.62f)).unit();
            V p = eye + v * 7.0f;
            const V spin = p.cross (v);
            const float spin2 = spin.dot (spin);

            float closest = 100.0f;
            for (int i = 0; i < 220; ++i)
            {
                const float d2 = p.dot (p), d = std::sqrt (d2);
                closest = juce::jmin (closest, d);
                if (d < 1.02f) { ray.swallowed = true; break; }
                if (d > 17.0f && p.dot (v) > 0.0f) break;
                const float step = juce::jlimit (0.03f, 0.5f, d * 0.06f);
                v = v + p * (-1.5f * spin2 / (d2 * d2 * d) * step);
                const V next = p + v * step;
                // (light that has almost circled the hole makes a ring too thin to draw)
                if (p.y * next.y < 0.0f && ray.count < 2 && closest > 1.75f)
                {
                    const float k = p.y / (p.y - next.y);
                    const float mx = p.x + (next.x - p.x) * k, mz = p.z + (next.z - p.z) * k;
                    const float r = std::sqrt (mx * mx + mz * mz);
                    if (r > innerEdge && r < farthest)
                    {
                        // The side turning towards you looks brighter
                        const float speed = V { -mz / r, 0.0f, mx / r }.dot (v.unit() * -1.0f);
                        ray.cross[ray.count++] = { r, std::atan2 (mz, mx), std::pow (1.0f + 0.42f * speed, 3.0f) * glass::smoothstep (1.75f, 2.35f, closest) };
                    }
                }
                p = next;
            }
            return ray;
        }

        Traced()
        {
            const int workers = juce::jlimit (1, 4, juce::SystemStats::getNumCpus() / 2);
            std::vector<std::thread> threads;
            for (int t = 0; t < workers; ++t)
                threads.emplace_back ([this, t, workers]
                {
                    for (int y = t; y < h; y += workers)
                        for (int x = 0; x < w; ++x)
                            rays[(size_t) (y * w + x)] = trace (((float) x / (w - 1) * 2.0f - 1.0f) * spanX, (1.0f - (float) y / (h - 1) * 2.0f) * spanY);
                });
            for (auto& t : threads) t.join();
        }
    };

    const Traced& traced() { static const Traced t; return t; }

    // Streaks of gas, by ring and by angle
    struct Gas
    {
        std::vector<float> density = std::vector<float> ((size_t) (ringCount * turnCount));

        static float hash (int x, int y)
        {
            auto n = (juce::uint32) (x * 374761393 + y * 668265263);
            n = (n ^ (n >> 13)) * 1274126177u;
            return (float) ((n ^ (n >> 16)) & 0xffff) / 65535.0f;
        }
        static float noise (float x, float y)
        {
            const float fx = std::floor (x), fy = std::floor (y);
            const int ix = (int) fx, iy = (int) fy;
            float u = x - fx, v = y - fy;
            u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
            const float a = hash (ix, iy) + u * (hash (ix + 1, iy) - hash (ix, iy));
            const float b = hash (ix, iy + 1) + u * (hash (ix + 1, iy + 1) - hash (ix, iy + 1));
            return a + v * (b - a);
        }
        Gas()
        {
            for (int r = 0; r < ringCount; ++r)
            {
                const float rr = innerEdge + (farthest - innerEdge) * (float) r / ringCount;
                for (int a = 0; a < turnCount; ++a)
                {
                    const float th = juce::MathConstants<float>::twoPi * (float) a / turnCount;
                    const float c = std::cos (th), s = std::sin (th);
                    density[(size_t) (r * turnCount + a)] = 0.55f * noise (rr * 7.0f + c * 1.6f + 40.0f, 3.0f + s * 1.6f + 40.0f)
                                                          + 0.45f * noise (rr * 19.0f + c * 2.6f + 90.0f, 9.0f + s * 2.6f + 90.0f);
                }
            }
        }
    };

    const Gas& gas() { static const Gas g; return g; }

    //==============================================================================
    class VoidPicture : public glass::Picture
    {
    public:
        VoidPicture (NullReverbAudioProcessor& p, glass::Editor& e) : processor (p), editor (e)
        {
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            for (auto* id : { "bloom", "darkness", "drift", "damp", "mix", "freezeOn" })
                values.push_back (p.getParameters().getRawParameterValue (id));
        }
        ~VoidPicture() override { stop(); }

        void mouseDown (const juce::MouseEvent& e) override { lastY = e.position.y; }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            editor.nudge ("bloom", (lastY - e.position.y) / (float) getHeight() * 0.8f);
            lastY = e.position.y;
        }

        void draw (glass::Field& f, double, float dt) override
        {
            const auto& source = traced();
            const auto& streaks = gas();

            const auto ease = [dt] (float& now, float target, float rate) { now += (target - now) * juce::jmin (1.0f, dt * rate); };
            const auto target = [this] (size_t i) { return values[i]->load(); };
            if (! started) { size = target (0); attack = target (1); drift = target (2); damp = target (3); mix = target (4); started = true; }
            ease (size, target (0), 9.0f); ease (attack, target (1), 9.0f); ease (drift, target (2), 5.0f); ease (damp, target (3), 9.0f); ease (mix, target (4), 9.0f);
            const float level = juce::jmin (1.0f, processor.currentAmplitude.load() * 2.4f);
            ease (energy, level, level > energy ? 14.0f : 3.0f);

            if (f.w != mapW || f.h != mapH || std::abs (size - mapSize) > 0.0008f) remap (f, source);

            // The gas nearer the middle goes round faster, which would wind it into ever finer
            // threads, so two copies take turns and each starts again while it cannot be seen
            clock += dt * (0.25f + drift * 1.4f) / 26.0f;
            clock -= std::floor (clock);
            const float second = clock < 0.5f ? clock + 0.5f : clock - 0.5f;
            const float weight = 1.0f - std::abs (clock * 2.0f - 1.0f);
            for (int r = 0; r < ringCount; ++r)
            {
                const float rr = innerEdge + (farthest - innerEdge) * (float) r / ringCount;
                const float turns = 26.0f * 6.4f / std::pow (rr, 1.5f) / juce::MathConstants<float>::twoPi;
                offsetA[(size_t) r] = (int) ((clock - 0.5f) * turns * turnCount) + turnCount * 64;
                offsetB[(size_t) r] = (int) ((second - 0.5f) * turns * turnCount) + turnCount * 64 + 377;
            }

            const float outer = 6.0f + 3.0f * size, soft = 3.4f - 2.3f * attack;
            const float gain = (0.9f + energy * 3.6f) * (0.35f + mix * 1.1f);
            for (int i = 0; i < 256; ++i) contrast[(size_t) i] = std::pow ((float) i / 255.0f, soft);
            for (int r = 0; r < ringCount; ++r)
            {
                const float rr = innerEdge + (farthest - innerEdge) * (float) r / ringCount, x = (rr - innerEdge) / (outer - innerEdge);
                shade[(size_t) r] = x < 1.0f ? glass::smoothstep (0.0f, 0.06f, x) * std::pow (1.0f - x, 1.0f + damp * 2.6f) : 0.0f;
                blueness[(size_t) r] = glass::smoothstep (0.0f, 0.75f, x + damp * 0.18f);
            }

            const float haze = (0.030f + energy * 0.10f) * (0.4f + mix);
            for (size_t i = 0; i < map.size(); ++i)
            {
                const auto& m = map[i];
                float open = 1.0f, white = 0.0f, blue = 0.0f;
                for (int k = 0; k < m.count; ++k)
                {
                    const auto ring = (size_t) m.ring[k];
                    if (shade[ring] <= 0.0f) continue;
                    const auto* row = streaks.density.data() + ring * turnCount;
                    const float g = row[(m.turn[k] + offsetA[ring]) & (turnCount - 1)] * weight
                                  + row[(m.turn[k] + offsetB[ring]) & (turnCount - 1)] * (1.0f - weight);
                    // Mixing two copies flattens them, so put the contrast back
                    const float full = 0.5f + (g - 0.5f) / std::sqrt (weight * weight + (1.0f - weight) * (1.0f - weight));
                    const float density = shade[ring] * contrast[(size_t) juce::jlimit (0, 255, (int) (full * 255.0f))];
                    const float light = open * density * m.boost[k] * gain;
                    white += light * (1.0f - blueness[ring]) * 1.25f;
                    blue += light * blueness[ring];
                    open *= 1.0f - juce::jmin (0.9f, density * 0.75f);
                }
                f.white[i] = f.white[i] * m.clear * open + white;
                f.blue[i] = blue + haze * m.haze * m.clear;
            }
        }

    private:
        struct Pixel { juce::uint16 ring[2], turn[2]; float boost[2]; float haze, clear; int count; };

        // Works out what each pixel sees for this size of void
        void remap (const glass::Field& f, const Traced& source)
        {
            mapW = f.w; mapH = f.h; mapSize = size;
            map.resize ((size_t) (f.w * f.h));
            const float zoom = (0.98f + (0.56f - 0.98f) * size) * 1.72f;

            for (int y = 0; y < f.h; ++y)
                for (int x = 0; x < f.w; ++x)
                {
                    const float ux = ((float) x + 0.5f - 0.5f * (float) f.w) / (float) f.h * zoom;
                    const float uy = (0.5f - ((float) y + 0.5f) / (float) f.h - 0.045f) * zoom;
                    const float sx = juce::jlimit (0.0f, (float) Traced::w - 1.01f, (ux / Traced::spanX + 1.0f) * 0.5f * (Traced::w - 1));
                    const float sy = juce::jlimit (0.0f, (float) Traced::h - 1.01f, (1.0f - uy / Traced::spanY) * 0.5f * (Traced::h - 1));
                    const int ix = (int) sx, iy = (int) sy;
                    const float fx = sx - (float) ix, fy = sy - (float) iy;
                    const Ray* near[] = { &source.rays[(size_t) (iy * Traced::w + ix)], &source.rays[(size_t) (iy * Traced::w + ix + 1)],
                                          &source.rays[(size_t) ((iy + 1) * Traced::w + ix)], &source.rays[(size_t) ((iy + 1) * Traced::w + ix + 1)] };
                    const float share[] = { (1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy };

                    auto& m = map[(size_t) (y * f.w + x)];
                    int best = 0;
                    float seen = 0.0f;
                    for (int i = 0; i < 4; ++i)
                    {
                        if (share[i] > share[best]) best = i;
                        if (! near[i]->swallowed) seen += share[i];
                    }
                    m.count = near[best]->count;
                    m.clear = seen;
                    m.haze = std::exp (-std::sqrt (ux * ux + uy * uy) * 1.1f);

                    for (int k = 0; k < m.count; ++k)
                    {
                        const auto& centre = near[best]->cross[k];
                        float r = 0, a = 0, b = 0, total = 0;
                        for (int i = 0; i < 4; ++i)
                        {
                            // Find the same strand of gas in the neighbouring ray
                            const Crossing* match = nullptr;
                            float da = 0.0f;
                            for (int j = 0; j < near[i]->count && match == nullptr; ++j)
                            {
                                const auto& other = near[i]->cross[j];
                                da = std::remainder (other.angle - centre.angle, juce::MathConstants<float>::twoPi);
                                if (std::abs (other.radius - centre.radius) < 0.6f && std::abs (da) < 0.5f) match = &other;
                            }
                            if (match == nullptr) continue;
                            const auto& c = *match;
                            r += c.radius * share[i]; a += da * share[i]; b += c.boost * share[i]; total += share[i];
                        }
                        r /= total; a = centre.angle + a / total; b /= total;
                        m.ring[k] = (juce::uint16) juce::jlimit (0, ringCount - 1, (int) ((r - innerEdge) / (farthest - innerEdge) * ringCount));
                        m.turn[k] = (juce::uint16) ((int) ((a / juce::MathConstants<float>::twoPi + 1.0f) * turnCount) & (turnCount - 1));
                        // Rings too thin to draw fade out instead of breaking into dots
                        m.boost[k] = b * glass::smoothstep (0.4f, 0.95f, total);
                    }
                }
        }

        NullReverbAudioProcessor& processor;
        glass::Editor& editor;
        std::vector<std::atomic<float>*> values;
        std::vector<Pixel> map;
        std::array<int, ringCount> offsetA {}, offsetB {};
        std::array<float, ringCount> shade {}, blueness {};
        std::array<float, 256> contrast {};
        int mapW = 0, mapH = 0;
        float mapSize = -1.0f, size = 0, attack = 0, drift = 0, damp = 0, mix = 0, energy = 0, clock = 0.3f, lastY = 0;
        bool started = false;
    };
}

//==============================================================================
NullReverbAudioProcessorEditor::NullReverbAudioProcessorEditor (NullReverbAudioProcessor& p)
    : glass::Editor (p, p.getParameters(), "Null Reverb", 562.0f)
{
    setPicture (std::make_unique<VoidPicture> (p, *this));

    addDial ("bloom", "Void");
    addDial ("darkness", "Attack");
    addDial ("drift", "Drift");
    addDial ("damp", "Damp");
    addDial ("width", "Width");
    addDial ("mix", "Mix");
    addWord ("Freeze", "freezeOn");

    reading = [this] () -> std::pair<juce::String, juce::String>
    {
        if (value ("freezeOn") > 0.5f) return { "Held", "until you let go" };
        const float seconds = SpectralBlur::tailSeconds (value ("bloom"));
        return { (seconds < 10.0f ? juce::String (seconds, 1) : juce::String (juce::roundToInt (seconds))) + " s", "tail" };
    };
    open();
}
