#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DX7Envelope.h"
#include "ParamDefs.h"
#include "UIComponents.h"

// EG 拡大パネルの「ALL」: OP1〜6 の EG を同じ時間軸に重ねて表示する（Level 99 としたときの EG だけの形）。
// 曲線にマウスを重ねると強調、クリックでそのオペレーターの編集に移る
class EGOverlayView final : public juce::Component
{
public:
    std::function<void (int)> onSelect;  // クリックしたオペレーター（0〜5）

    explicit EGOverlayView (juce::AudioProcessorValueTreeState& s) : state (s) {}

    // オペレーターごとの色（重ねて見分けるため役割ではなく番号で色分け。キャリアは実線、モジュレーターは破線）
    static juce::Colour colourOf (int op)
    {
        static const juce::Colour c[] = { juce::Colour (0xffe8a33c), juce::Colour (0xff4fb3bf), juce::Colour (0xffd9706b),
                                          juce::Colour (0xff8fc25a), juce::Colour (0xffb48ead), juce::Colour (0xff6f94d6) };
        return c[juce::jlimit (0, 5, op)];
    }

    void setOperatorState (std::uint8_t carrierMask, std::uint8_t enabledMask)
    {
        if (carrierMask != carriers || enabledMask != enabled)
        {
            carriers = carrierMask;
            enabled = enabledMask;
            repaint();
        }
    }

    // パラメーターを読み直し、変わっていれば計算し直す
    void refresh()
    {
        using namespace OpParam;
        const Index ri[] = { r1, r2, r3, r4 }, li[] = { l1, l2, l3, l4 };
        bool changed = false;
        for (int op = 0; op < 6; ++op)
        {
            auto& c = curves[(size_t) op];
            std::array<int, 4> r {}, l {};
            for (size_t i = 0; i < 4; ++i)
            {
                r[i] = juce::roundToInt (state.getRawParameterValue (id (op, ri[i]))->load());
                l[i] = juce::roundToInt (state.getRawParameterValue (id (op, li[i]))->load());
            }
            if (! c.valid || r != c.rates || l != c.levels)
            {
                c.rates = r;
                c.levels = l;
                simulate (c);
                changed = true;
            }
        }
        if (changed)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        auto bounds = getLocalBounds().toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (bounds, 6.0f);

        // 見出しと凡例
        auto header = bounds.reduced (12.0f, 0.0f).removeFromTop (26.0f);
        g.setColour (text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText ("ALL OPERATORS", header, juce::Justification::centredLeft);
        legendBounds.clear();
        {
            auto lg = header.withTrimmedLeft (130.0f);
            g.setFont (juce::FontOptions (11.0f));
            for (int op = 0; op < 6; ++op)
            {
                auto item = lg.removeFromLeft (92.0f);
                legendBounds.push_back (item);
                const bool on = isOn (op);
                const float alpha = on ? (hoverOp < 0 || hoverOp == op ? 1.0f : 0.45f) : 0.3f;
                auto sw = item.removeFromLeft (20.0f).withSizeKeepingCentre (18.0f, 2.5f);
                g.setColour (colourOf (op).withAlpha (alpha));
                if (isCarrier (op))
                    g.fillRect (sw);
                else
                    for (float x = sw.getX(); x < sw.getRight(); x += 6.0f)
                        g.fillRect (juce::Rectangle<float> (x, sw.getY(), juce::jmin (3.5f, sw.getRight() - x), sw.getHeight()));
                g.setColour ((on ? text : textDim).withAlpha (alpha));
                g.drawText ("OP" + juce::String (op + 1) + (on ? (isCarrier (op) ? " CAR" : " MOD") : " OFF"),
                            item.withTrimmedLeft (4.0f), juce::Justification::centredLeft);
            }
        }

        const auto plot = plotArea();
        g.setColour (background);
        g.fillRoundedRectangle (plot.expanded (4.0f, 4.0f), 4.0f);
        const auto L = layout();

        // 目盛り
        g.setFont (juce::FontOptions (9.0f));
        for (int db = -12; db >= -72; db -= 12)
        {
            const float y = yOf ((float) db);
            g.setColour (track.withAlpha (0.5f));
            g.drawHorizontalLine ((int) std::round (y), plot.getX(), plot.getRight());
            g.setColour (textDim);
            g.drawText (juce::String (db) + "dB", juce::Rectangle<float> (plot.getX() - 46.0f, y - 5.0f, 38.0f, 10.0f), juce::Justification::centredRight);
        }
        {
            const std::pair<double, const char*> ticks[] = { { 0.01, "10ms" }, { 0.1, "100ms" }, { 1.0, "1s" }, { 10.0, "10s" } };
            float lastLabelRight = -1.0e9f;
            auto drawTicks = [&] (float x0, float xMax)
            {
                for (const auto& [t, label] : ticks)
                {
                    const float x = x0 + (float) (std::sqrt (t) * L.scale);
                    if (x >= xMax - 2.0f)
                        break;
                    g.setColour (track.withAlpha (0.5f));
                    g.drawVerticalLine ((int) std::round (x), plot.getY(), plot.getBottom());
                    const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label);
                    if (x - w * 0.5f < lastLabelRight + 4.0f)
                        continue;
                    lastLabelRight = x + w * 0.5f;
                    g.setColour (textDim);
                    g.drawText (label, juce::Rectangle<float> (x - 20.0f, plot.getBottom() + 4.0f, 40.0f, 11.0f), juce::Justification::centred);
                }
            };
            drawTicks (plot.getX(), L.xHold);
            drawTicks (L.xOff, plot.getRight());
        }
        {
            juce::Path dashed, line;
            line.startNewSubPath (L.xOff, plot.getY());
            line.lineTo (L.xOff, plot.getBottom());
            const float dash[] = { 3.0f, 3.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, line, dash, 2);
            g.setColour (textDim);
            g.fillPath (dashed);
            g.drawText ("key off", juce::Rectangle<float> (L.xOff + 3.0f, plot.getBottom() - 12.0f, 50.0f, 11.0f), juce::Justification::centredLeft);
        }

        // 曲線（強調するものを最後に）
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (plot.expanded (4.0f, 4.0f).toNearestInt());
        std::vector<int> order;
        for (int op = 5; op >= 0; --op)
            if (isOn (op) && op != hoverOp)
                order.push_back (op);
        if (hoverOp >= 0 && isOn (hoverOp))
            order.push_back (hoverOp);
        for (int op : order)
        {
            const auto path = pathOf (op, L);
            const bool hi = op == hoverOp;
            const float alpha = hoverOp < 0 || hi ? 1.0f : 0.3f;
            g.setColour (colourOf (op).withAlpha (alpha));
            juce::PathStrokeType stroke (hi ? 3.0f : 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
            if (isCarrier (op))
                g.strokePath (path, stroke);
            else
            {
                juce::Path dashed;
                const float dash[] = { 7.0f, 4.0f };
                stroke.createDashedStroke (dashed, path, dash, 2);
                g.fillPath (dashed);
            }
        }

        // 強調中のオペレーターの値
        g.setColour (text);
        g.setFont (juce::FontOptions (11.0f));
        if (hoverOp >= 0)
        {
            const auto& c = curves[(size_t) hoverOp];
            juce::String s = "OP" + juce::String (hoverOp + 1) + "   R";
            for (auto v : c.rates) s << " " << v;
            s << "   L";
            for (auto v : c.levels) s << " " << v;
            s << Lang::tr ("   クリックで編集", "   Click to edit");
            g.drawText (s, plot.reduced (8.0f, 4.0f), juce::Justification::topRight);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (hitTestCurve (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        int op = hitTestCurve (e.position);
        for (size_t i = 0; i < legendBounds.size() && op < 0; ++i)
            if (legendBounds[i].contains (e.position))
                op = (int) i;
        if (op >= 0 && onSelect)
            onSelect (op);
    }

private:
    static constexpr double kSimRate = 1000.0, kMaxSeconds = 30.0;
    static constexpr float kFloorDb = -75.0f, kHoldW = 24.0f;

    struct Point { double t; float db; };
    struct Curve
    {
        bool valid = false;
        std::array<int, 4> rates {}, levels {};
        std::vector<Point> on, off;  // 押鍵中（保持まで）、離鍵後
        double onTime = 0.0, offTime = 0.0;
    };
    struct Layout { float scale, xHold, xOff; };

    juce::AudioProcessorValueTreeState& state;
    std::array<Curve, 6> curves;
    std::uint8_t carriers = 0, enabled = 0x3f;
    int hoverOp = -1;
    std::vector<juce::Rectangle<float>> legendBounds;

    bool isOn (int op) const { return (enabled >> op) & 1u; }
    bool isCarrier (int op) const { return (carriers >> op) & 1u; }

    static float toDb (float amp) { return amp > 0.0f ? juce::jmax (kFloorDb, 20.0f * std::log10 (amp)) : kFloorDb; }

    static void simulate (Curve& c)
    {
        DX7Envelope env;
        env.setSampleRate (kSimRate);
        env.setParameters (c.rates, c.levels, 127 << 5, 0);
        const int maxSteps = (int) (kMaxSeconds * kSimRate);
        auto run = [&] (std::vector<Point>& pts, bool untilHold)
        {
            int n = 0, lastStage = env.getStage();
            float last = pts.back().db;
            auto running = [&] { return untilHold ? env.getStage() < 3 : env.getStage() < 4; };
            while (running() && n < maxSteps)
            {
                const float db = toDb (env.next());
                ++n;
                if (std::abs (db - last) > 0.25f || env.getStage() != lastStage || ! running())
                {
                    pts.push_back ({ n / kSimRate, db });
                    last = db;
                    lastStage = env.getStage();
                }
            }
            if (pts.back().t < n / kSimRate)
                pts.push_back ({ n / kSimRate, last });
            return n / kSimRate;
        };
        c.on.assign (1, { 0.0, kFloorDb });
        env.noteOn();
        c.onTime = run (c.on, true);
        c.off.assign (1, { 0.0, c.on.back().db });
        env.noteOff();
        c.offTime = run (c.off, false);
        c.valid = true;
    }

    juce::Rectangle<float> plotArea() const
    {
        return getLocalBounds().toFloat().withTrimmedTop (34.0f).withTrimmedLeft (52.0f).withTrimmedRight (16.0f).withTrimmedBottom (22.0f);
    }

    // 時間軸はすべてのオペレーターで共通: 押鍵側は最長の立ち上がり、離鍵側は最長の余韻に合わせる
    Layout layout() const
    {
        double on = 0.0, off = 0.0;
        for (int op = 0; op < 6; ++op)
            if (isOn (op))
            {
                on = std::max (on, std::sqrt (curves[(size_t) op].onTime));
                off = std::max (off, std::sqrt (curves[(size_t) op].offTime));
            }
        const auto plot = plotArea();
        const double scale = (plot.getWidth() - kHoldW) / std::max (1.0, on + off);
        const float xHold = plot.getX() + (float) (on * scale);
        return { (float) scale, xHold, xHold + kHoldW };
    }

    float yOf (float db) const
    {
        const auto plot = plotArea();
        return plot.getBottom() - juce::jlimit (0.0f, 1.0f, (db - kFloorDb) / -kFloorDb) * plot.getHeight();
    }

    juce::Path pathOf (int op, const Layout& L) const
    {
        const auto& c = curves[(size_t) op];
        const auto plot = plotArea();
        juce::Path p;
        p.startNewSubPath (plot.getX(), yOf (c.on.front().db));
        for (const auto& pt : c.on)
            p.lineTo (plot.getX() + (float) (std::sqrt (pt.t) * L.scale), yOf (pt.db));
        p.lineTo (L.xOff, yOf (c.off.front().db));  // 離鍵まで保持
        for (const auto& pt : c.off)
            p.lineTo (L.xOff + (float) (std::sqrt (pt.t) * L.scale), yOf (pt.db));
        return p;
    }

    // マウスに近い曲線（6ピクセル以内）
    int hitTestCurve (juce::Point<float> pos) const
    {
        if (! plotArea().expanded (4.0f).contains (pos))
            return -1;
        const auto L = layout();
        int best = -1;
        float bestDist = 6.0f;
        for (int op = 0; op < 6; ++op)
        {
            if (! isOn (op))
                continue;
            const auto path = pathOf (op, L);
            juce::Point<float> nearest;
            path.getNearestPoint (pos, nearest);
            const float d = nearest.getDistanceFrom (pos);
            if (d < bestDist)
            {
                bestDist = d;
                best = op;
            }
        }
        return best;
    }

    void setHover (int op)
    {
        if (op != hoverOp)
        {
            hoverOp = op;
            setMouseCursor (op >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EGOverlayView)
};
