#pragma once

#include "UIComponents.h"
#include "DX7Envelope.h"
#include "Modulation.h"

// EG ページ: エンベロープを大きく描き、点をドラッグして R1〜R4 / L1〜L4 を編集する。
// 点 n をドラッグすると、左右で Rn（右へ動かすほど遅い）、上下で Ln が変わる。
// 形は実際の音と同じ DX7Envelope / DX7PitchEnvelope を動かして描く。
// 横軸は時間の平方根。縦線より左が押鍵中（Level 3 に着くまで）、右が離鍵後。
class EGEditor final : public juce::Component
{
public:
    enum class Kind { amp, pitch };

    EGEditor (juce::AudioProcessorValueTreeState& state, const juce::String& title, Kind k,
              const std::array<juce::String, 4>& rateIds, const std::array<juce::String, 4>& levelIds)
        : kind (k), name (title)
    {
        for (size_t i = 0; i < 4; ++i)
        {
            rateParams[i] = state.getParameter (rateIds[i]);
            levelParams[i] = state.getParameter (levelIds[i]);
            jassert (rateParams[i] != nullptr && levelParams[i] != nullptr);
        }
        refresh();
    }

    void setSubtitle (const juce::String& s)
    {
        if (s != subtitle)
        {
            subtitle = s;
            repaint();
        }
    }

    void setAccent (juce::Colour c)
    {
        if (c != accent)
        {
            accent = c;
            repaint();
        }
    }

    // パラメーターを読み直し、変わっていれば描き直す
    void refresh()
    {
        std::array<int, 4> r {}, l {};
        for (size_t i = 0; i < 4; ++i)
        {
            r[i] = valueOf (rateParams[i]);
            l[i] = valueOf (levelParams[i]);
        }
        if (r == rates && l == levels && simulated)
            return;
        rates = r;
        levels = l;
        simulate();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        auto bounds = getLocalBounds().toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (bounds, 6.0f);

        // 見出し
        auto header = bounds.reduced (12.0f, 0.0f).removeFromTop (26.0f);
        g.setColour (text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (name, header, juce::Justification::centredLeft);
        const float nameW = juce::GlyphArrangement::getStringWidth (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)), name);
        g.setColour (textDim);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (subtitle, header.withTrimmedLeft (nameW + 8.0f), juce::Justification::centredLeft);
        juce::String values = "R";
        for (auto v : rates) values << " " << juce::String (v).paddedLeft (' ', 2);
        values << "   L";
        for (auto v : levels) values << " " << juce::String (v).paddedLeft (' ', 2);
        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 10.0f, juce::Font::plain));
        g.drawText (values, header, juce::Justification::centredRight);

        const auto plot = plotArea();
        g.setColour (background);
        g.fillRoundedRectangle (plot.expanded (4.0f, 4.0f), 4.0f);

        const auto L = layout();

        // 目盛り（縦）
        g.setFont (juce::FontOptions (9.0f));
        if (kind == Kind::amp)
        {
            for (int db = -12; db >= -72; db -= 12)
            {
                g.setColour (track.withAlpha (0.5f));
                g.drawHorizontalLine ((int) std::round (yOf (L, (float) db)), plot.getX(), plot.getRight());
            }
        }
        else
        {
            for (int oct = -3; oct <= 3; ++oct)
            {
                g.setColour (oct == 0 ? track : track.withAlpha (0.4f));
                g.drawHorizontalLine ((int) std::round (yOf (L, (float) oct)), plot.getX(), plot.getRight());
            }
            g.setColour (textDim);
            for (int oct : { 3, 0, -3 })
                g.drawText ((oct > 0 ? "+" : "") + juce::String (oct) + "oct",
                            juce::Rectangle<float> (plot.getX() + 2.0f, yOf (L, (float) oct) - 11.0f, 40.0f, 10.0f),
                            juce::Justification::centredLeft);
        }

        // 目盛り（時間）
        {
            const std::pair<double, const char*> ticks[] = { { 0.01, "10ms" }, { 0.1, "100ms" }, { 1.0, "1s" }, { 10.0, "10s" } };
            float lastLabelRight = -1.0e9f;  // 文字が重なる目盛りは線だけ描く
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

        // 離鍵の位置
        g.setColour (textDim);
        {
            juce::Path dashed, line;
            line.startNewSubPath (L.xOff, plot.getY());
            line.lineTo (L.xOff, plot.getBottom());
            const float dash[] = { 3.0f, 3.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, line, dash, 2);
            g.fillPath (dashed);
        }
        g.drawText ("key off", juce::Rectangle<float> (L.xOff + 3.0f, plot.getY(), 50.0f, 11.0f), juce::Justification::centredLeft);

        // 曲線
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (plot.expanded (8.0f, 16.0f).toNearestInt());

        juce::Path curve;
        curve.startNewSubPath (plot.getX(), yOf (L, onPts.front().y));
        for (const auto& p : onPts)
            curve.lineTo (plot.getX() + (float) (std::sqrt (p.t) * L.scale), yOf (L, p.y));
        for (const auto& p : offPts)
            curve.lineTo (L.xOff + (float) (std::sqrt (p.t) * L.scale), yOf (L, p.y));
        const float xEnd = L.xOff + (float) (std::sqrt (offTime) * L.scale);

        const float base = kind == Kind::amp ? plot.getBottom() : yOf (L, 0.0f);
        juce::Path fill (curve);
        fill.lineTo (xEnd, base);
        fill.lineTo (plot.getX(), base);
        fill.closeSubPath();
        g.setColour (accent.withAlpha (0.15f));
        g.fillPath (fill);
        g.setColour (accent);
        g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // 点
        const auto handles = handlePositions (L);
        for (int i = 3; i >= 0; --i)
        {
            const auto p = handles[(size_t) i];
            const bool active = i == dragging || (dragging < 0 && i == hovered);
            const float rad = active ? 6.5f : 5.0f;
            g.setColour (active ? text : accent);
            g.fillEllipse (juce::Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (p));
            g.setColour (background);
            g.drawEllipse (juce::Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (p), 1.5f);
            g.setColour (active ? text : textDim);
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            const float labelDy = p.y - 14.0f < plot.getY() ? 12.0f : -12.0f; // 上端では点の下に
            g.drawText (juce::String (i + 1), juce::Rectangle<float> (12.0f, 10.0f).withCentre (p.translated (0.0f, labelDy)), juce::Justification::centred);
        }

        // ドラッグ中の値
        if (dragging >= 0)
        {
            const auto p = handles[(size_t) dragging];
            const juce::String tip = "R" + juce::String (dragging + 1) + " " + juce::String (rates[(size_t) dragging])
                                   + "   L" + juce::String (dragging + 1) + " " + juce::String (levels[(size_t) dragging]);
            auto box = juce::Rectangle<float> (88.0f, 18.0f).withCentre (p.translated (0.0f, -28.0f));
            box = box.constrainedWithin (plot);
            g.setColour (panelEdge);
            g.fillRoundedRectangle (box, 3.0f);
            g.setColour (text);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (tip, box, juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = hitHandle (e.position);
        if (h != hovered)
        {
            hovered = h;
            repaint();
        }
        setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (hovered >= 0)
        {
            hovered = -1;
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = hitHandle (e.position);
        if (dragging < 0)
            return;
        const auto i = (size_t) dragging;
        dragStartRate = rates[i];
        dragStartLevel = levels[i];
        frozenTotal = currentTotal();  // ドラッグ中は横軸の縮尺を固定（他の点が動かないように）
        rateParams[i]->beginChangeGesture();
        levelParams[i]->beginChangeGesture();
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0)
            return;
        const auto i = (size_t) dragging;
        const float fine = e.mods.isShiftDown() ? 0.25f : 1.0f;
        const float dx = (float) e.getDistanceFromDragStartX() * fine;
        const float dy = (float) e.getDistanceFromDragStartY() * fine;
        // 右へ 2.5px で Rate -1、上下は描画の高さ全体で Level 0〜99
        setParam (rateParams[i], dragStartRate - (int) std::round (dx / 2.5f));
        setParam (levelParams[i], dragStartLevel - (int) std::round (dy * 99.0f / plotArea().getHeight()));
        refresh();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging < 0)
            return;
        rateParams[(size_t) dragging]->endChangeGesture();
        levelParams[(size_t) dragging]->endChangeGesture();
        dragging = -1;
        frozenTotal = 0.0;
        repaint();
    }

private:
    static constexpr double kSimRate = 1000.0, kMaxSeconds = 30.0;
    static constexpr float kAmpFloorDb = -75.0f, kPitchRangeOct = 4.0f, kHoldW = 24.0f;

    struct Point { double t; float y; };
    struct Layout { float scale, xHold, xOff; };

    static int valueOf (juce::RangedAudioParameter* p) { return juce::roundToInt (p->convertFrom0to1 (p->getValue())); }

    static void setParam (juce::RangedAudioParameter* p, int v)
    {
        v = juce::jlimit (0, 99, v);
        if (v != valueOf (p))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) v));
    }

    juce::Rectangle<float> plotArea() const
    {
        return getLocalBounds().toFloat().withTrimmedTop (30.0f).reduced (16.0f, 0.0f).withTrimmedBottom (22.0f).withTrimmedTop (8.0f);
    }

    double currentTotal() const { return std::max (1.0, std::sqrt (onTime) + std::sqrt (offTime)); } // 最低でも1秒相当の幅

    Layout layout() const
    {
        const auto plot = plotArea();
        const double total = frozenTotal > 0.0 ? frozenTotal : currentTotal();
        const double scale = (plot.getWidth() - kHoldW) / total;
        const float xHold = plot.getX() + (float) (std::sqrt (onTime) * scale);
        return { (float) scale, xHold, xHold + kHoldW };
    }

    float yOf (const Layout&, float y) const
    {
        const auto plot = plotArea();
        const float norm = kind == Kind::amp ? (y - kAmpFloorDb) / -kAmpFloorDb
                                             : (y + kPitchRangeOct) / (2.0f * kPitchRangeOct);
        return plot.getBottom() - juce::jlimit (0.0f, 1.0f, norm) * plot.getHeight();
    }

    std::array<juce::Point<float>, 4> handlePositions (const Layout& L) const
    {
        const auto plot = plotArea();
        std::array<juce::Point<float>, 4> h;
        for (size_t i = 0; i < 3; ++i)
            h[i] = { plot.getX() + (float) (std::sqrt (stageEnd[i]) * L.scale), yOf (L, stageY[i]) };
        h[3] = { L.xOff + (float) (std::sqrt (offTime) * L.scale), yOf (L, offPts.back().y) };
        return h;
    }

    int hitHandle (juce::Point<float> pos) const
    {
        const auto h = handlePositions (layout());
        int best = -1;
        float bestDist = 10.0f;
        for (int i = 3; i >= 0; --i) // 重なっていたら後の段階を優先（前の段階は左右に動かして離せる）
        {
            const float d = h[(size_t) i].getDistanceFrom (pos);
            if (d < bestDist)
            {
                bestDist = d;
                best = i;
            }
        }
        return best;
    }

    // 区間を進め、形が変わるところだけ点を残す。経過秒数を返す
    template <typename Env, typename ToY>
    double run (Env& env, ToY toY, std::vector<Point>& pts, bool untilHold, bool& capped, bool recordStages)
    {
        const int maxSteps = (int) (kMaxSeconds * kSimRate);
        int n = 0, lastStage = env.getStage();
        float lastY = pts.back().y;
        auto running = [&] { return untilHold ? env.getStage() < 3 : env.getStage() < 4; };
        while (running() && n < maxSteps)
        {
            const float y = toY (env.next());
            ++n;
            const int stage = env.getStage();
            if (recordStages && stage != lastStage && lastStage < 3)
            {
                stageEnd[(size_t) lastStage] = n / kSimRate;
                stageY[(size_t) lastStage] = y;
            }
            if (std::abs (y - lastY) > (kind == Kind::amp ? 0.25f : 0.005f) || stage != lastStage || ! running())
            {
                pts.push_back ({ n / kSimRate, y });
                lastY = y;
                lastStage = stage;
            }
        }
        capped = running();
        if (capped)
        {
            pts.push_back ({ n / kSimRate, lastY });
            if (recordStages) // 届かなかった点は終わりに置く
                for (int s = env.getStage(); s < 3; ++s)
                {
                    stageEnd[(size_t) s] = n / kSimRate;
                    stageY[(size_t) s] = lastY;
                }
        }
        return n / kSimRate;
    }

    template <typename Env, typename ToY>
    void simulateWith (Env& env, ToY toY, float startY)
    {
        onPts.assign (1, { 0.0, startY });
        env.noteOn();
        onTime = run (env, toY, onPts, true, onCapped, true);
        offPts.assign (1, { 0.0, onPts.back().y });
        env.noteOff();
        offTime = run (env, toY, offPts, false, offCapped, false);
    }

    void simulate()
    {
        if (kind == Kind::amp)
        {
            DX7Envelope env;
            env.setSampleRate (kSimRate);
            env.setParameters (rates, levels, 127 << 5, 0); // 出力レベル99（Level 99 = 0dB）
            simulateWith (env, [] (float amp) { return amp > 0.0f ? juce::jmax (kAmpFloorDb, 20.0f * std::log10 (amp)) : kAmpFloorDb; },
                          kAmpFloorDb);
        }
        else
        {
            DX7PitchEnvelope env;
            env.setSampleRate (kSimRate);
            env.setParameters (rates, levels);
            simulateWith (env, [] (double oct) { return (float) oct; }, (float) DX7PitchEnvelope::levelToOctaves (levels[3]));
        }
        simulated = true;
    }

    const Kind kind;
    const juce::String name;
    juce::String subtitle;
    juce::Colour accent { UIColours::carrier };
    std::array<juce::RangedAudioParameter*, 4> rateParams {}, levelParams {};

    std::array<int, 4> rates {}, levels {};
    bool simulated = false;
    std::vector<Point> onPts, offPts;
    double onTime = 0.0, offTime = 0.0;
    bool onCapped = false, offCapped = false;
    std::array<double, 3> stageEnd {};
    std::array<float, 3> stageY {};

    int hovered = -1, dragging = -1, dragStartRate = 0, dragStartLevel = 0;
    double frozenTotal = 0.0;
};
