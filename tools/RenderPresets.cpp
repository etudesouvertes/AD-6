// 確認用ツール: 音色をオフラインで鳴らし、ピーク/RMS/NaNを表示してWAVに書き出す。
// 使い方:
//   DiapasonRender.exe <出力フォルダ> [アルゴリズム番号...]   … 初期音色＋画面のスナップショット
//   DiapasonRender.exe --syx <file.syx> <出力フォルダ> [ノート,...] … .syx の全音色（＋画面4ページと EG 拡大パネル）
//   DiapasonRender.exe --bench                                  … CPU負荷（同時発音数ごと）
//   DiapasonRender.exe --steal <出力フォルダ>                    … 音の差し替え時のクリック検査
//   DiapasonRender.exe --mono <出力フォルダ>                     … Mono / Legato / グライドの検査
//   DiapasonRender.exe --digital <出力フォルダ>                  … Digital(位相変調) / Analog(周波数変調) の検査
//   DiapasonRender.exe --unison <出力フォルダ> [file.syx]         … ユニゾンの検査（.syx があれば1音色目で聴き比べ用wav）
//   DiapasonRender.exe --scope <出力フォルダ> [file.syx 音色番号 ノート,...] … Scope ページの画面（押鍵したまま）
//   --syx の最後に --as-digital を付けると、音色をすべて Digital のオペレーターで鳴らす
//   DiapasonRender.exe --review                                 … レビューで見つかった不具合の再現テスト
//   DiapasonRender.exe --realtime                               … 音声処理の中でメモリを確保・解放しないかの検査
//   DiapasonRender.exe --arp <出力フォルダ>                     … アルペジエーターと、Scope の 3D の検査
//   DiapasonRender.exe --voice <出力フォルダ>                   … 音色ファイル（.hfm）の検査
//   DiapasonRender.exe --library <出力フォルダ>                 … ライブラリー（一覧・絞り込み・Library ページ）の検査
//   --set id=値 （複数可）: 音色を選んだ後にパラメーターを上書きする（例: --set drift=0）
//   --fb-freq を付けると、Analog のフィードバックを周波数方式（FB Freq）にする
//   --lang-en を付けると、画面を英語にする（既定は日本語。設定ファイルには書かない）
//   DiapasonRender.exe --lang-switch <出力フォルダ>             … 日本語 ↔ 英語の切り替えの検査
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <iostream>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/FactoryVoices.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
bool realtimeTest();  // RealtimeTest.cpp

namespace
{
constexpr double kSr = 48000.0;
constexpr int kBlock = 512;

juce::AudioBuffer<float> renderNotes (juce::AudioProcessor& proc, const std::vector<int>& notes, double holdSec, double tailSec)
{
    const int holdBlocks = (int) (holdSec * kSr / kBlock), tailBlocks = (int) (tailSec * kSr / kBlock);
    juce::AudioBuffer<float> all (2, (holdBlocks + tailBlocks) * kBlock);
    juce::AudioBuffer<float> buf (2, kBlock);
    juce::MidiBuffer midi;

    for (int b = 0; b < holdBlocks + tailBlocks; ++b)
    {
        midi.clear();
        for (int n : notes)
        {
            if (b == 0)          midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
            if (b == holdBlocks) midi.addEvent (juce::MidiMessage::noteOff (1, n), 0);
        }
        buf.clear();
        proc.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch)
            all.copyFrom (ch, b * kBlock, buf, ch, 0, kBlock);
    }

    // 次の音色に余韻が残らないよう、しばらく無音で回す
    for (int b = 0; b < (int) (1.0 * kSr / kBlock); ++b)
    {
        midi.clear();
        buf.clear();
        proc.processBlock (buf, midi);
    }
    return all;
}

// 統計を表示し、問題なければ true
bool report (const juce::String& name, const juce::AudioBuffer<float>& all)
{
    int nans = 0;
    double sumSq = 0.0;
    float peak = 0.0f;
    for (int i = 0; i < all.getNumSamples(); ++i)
    {
        const float v = all.getSample (0, i);
        if (! std::isfinite (v)) { ++nans; continue; }
        peak = std::max (peak, std::abs (v));
        sumSq += (double) v * v;
    }
    const double rmsDb = 10.0 * std::log10 (sumSq / all.getNumSamples() + 1e-20);
    const float lastPeak = all.getMagnitude (0, all.getNumSamples() - kBlock, kBlock);

    const bool ok = nans == 0 && peak > 0.003f && peak < 1.0f;
    std::cout << (ok ? "OK  " : "NG  ") << name.paddedRight (' ', 16)
              << " peak " << juce::String (juce::Decibels::gainToDecibels (peak), 1).paddedLeft (' ', 6) << " dB"
              << "  rms " << juce::String (rmsDb, 1).paddedLeft (' ', 6) << " dB"
              << "  tail " << juce::String (juce::Decibels::gainToDecibels (lastPeak, -120.0f), 1).paddedLeft (' ', 6) << " dB"
              << "  nan " << nans << "\n";
    return ok;
}

void writeWav (const juce::File& file, const juce::AudioBuffer<float>& all)
{
    file.deleteFile();
    if (std::unique_ptr<juce::OutputStream> stream = file.createOutputStream())
    {
        auto opts = juce::AudioFormatWriterOptions().withSampleRate (kSr).withNumChannels (2).withBitsPerSample (24);
        if (auto writer = juce::WavAudioFormat().createWriterFor (stream, opts))
            writer->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
    }
}

juce::String safeName (const juce::String& s)
{
    return s.trim().replaceCharacters (" /\\:*?\"<>|.", "___________");
}

void snapshot (juce::AudioProcessor& proc, const juce::File& outDir, const juce::String& tag, int page = 0, int egZoom = -1, bool saveDialog = false)
{
    // 画面はタイマーで更新されるため、毎回作り直して最新の状態を反映させる
    std::unique_ptr<juce::AudioProcessorEditor> editor { proc.createEditorIfNeeded() };
    if (editor == nullptr)
        return;
    if (auto* fmEditor = dynamic_cast<DiapasonEditor*> (editor.get()))
    {
        fmEditor->setPage (page);
        if (egZoom >= 0)
            fmEditor->openEgZoom (egZoom);
        if (saveDialog)
            fmEditor->saveVoiceAs();
    }
    const auto img = editor->createComponentSnapshot (editor->getLocalBounds());
    auto png = outDir.getChildFile ("editor_" + tag + ".png");
    png.deleteFile();
    if (auto os = png.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (img, *os);
    std::cout << "PNG: " << png.getFullPathName() << "\n";
    proc.editorBeingDeleted (editor.get());
}
void setParamValue (DiapasonProcessor& fm, const char* id, float value)
{
    auto* p = fm.apvts.getParameter (id);
    if (p == nullptr)
    {
        std::cout << "unknown parameter: " << id << "\n";
        std::exit (2);
    }
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}

// CPU負荷: N音を押しっぱなし（サステインペダルも踏む）で処理し、実時間に対する割合を測る。sr はサンプルレート
void benchmark (DiapasonProcessor& fm, double sr = kSr)
{
    fm.prepareToPlay (sr, kBlock);
    setParamValue (fm, "voices", 32.0f);
    juce::AudioBuffer<float> buf (2, kBlock);
    juce::MidiBuffer midi;
    constexpr double seconds = 5.0;
    const int blocks = (int) (seconds * sr / kBlock);
    double base = 0.0;

    for (int n : { 0, 1, 4, 8, 16, 32 })
    {
        midi.clear();
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
        for (int i = 0; i < n; ++i)
            midi.addEvent (juce::MidiMessage::noteOn (1, 36 + i * 2, (juce::uint8) 100), 0);
        buf.clear();
        fm.processBlock (buf, midi); // 発音開始

        midi.clear();
        const auto t0 = juce::Time::getHighResolutionTicks();
        for (int b = 0; b < blocks; ++b)
        {
            buf.clear();
            fm.processBlock (buf, midi);
        }
        const double sec = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
        const double pct = sec / seconds * 100.0;
        if (n == 0)
            base = pct;
        std::cout << juce::String (n).paddedLeft (' ', 3) << " voices: " << juce::String (pct, 2).paddedLeft (' ', 6) << " % of one core";
        if (n > 0)
            std::cout << "   (1音あたり " << juce::String ((pct - base) / n, 3) << " %)";
        std::cout << "\n";

        midi.clear();
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0);
        midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        for (int b = 0; b < (int) (2.0 * sr / kBlock); ++b)
        {
            buf.clear();
            fm.processBlock (buf, midi);
            midi.clear();
        }
    }
    fm.prepareToPlay (kSr, kBlock);
}

// 音の差し替え: 同時発音数4で8音を0.25秒ずつずらして押し、差し替えの瞬間の段差を調べる
bool stealTest (DiapasonProcessor& fm, const juce::File& outDir)
{
    setParamValue (fm, "voices", 4.0f);
    const int step = (int) (0.25 * kSr / kBlock);
    const int total = step * 8 + (int) (1.0 * kSr / kBlock);
    juce::AudioBuffer<float> all (2, total * kBlock), buf (2, kBlock);
    juce::MidiBuffer midi;
    std::vector<int> onsets;

    for (int b = 0; b < total; ++b)
    {
        midi.clear();
        if (b % step == 0 && b / step < 8)
        {
            const int offset = 100; // ブロック途中で発音
            midi.addEvent (juce::MidiMessage::noteOn (1, 60 + (b / step) * 3, (juce::uint8) 100), offset);
            onsets.push_back (b * kBlock + offset);
        }
        buf.clear();
        fm.processBlock (buf, midi);
        all.copyFrom (0, b * kBlock, buf, 0, 0, kBlock);
        all.copyFrom (1, b * kBlock, buf, 1, 0, kBlock);
    }

    // 隣り合うサンプルの差の最大値: 発音直後(5ms)と、それ以外
    const auto* x = all.getReadPointer (0);
    const int win = (int) (0.005 * kSr) + 64; // オーバーサンプリングの遅延分を含める
    float atOnset = 0.0f, elsewhere = 0.0f;
    for (int i = 1; i < all.getNumSamples(); ++i)
    {
        const float d = std::abs (x[i] - x[i - 1]);
        bool near = false;
        for (int o : onsets)
            near |= (i >= o && i < o + win);
        (near ? atOnset : elsewhere) = std::max (near ? atOnset : elsewhere, d);
    }
    std::cout << "steal test: max step at note-on " << atOnset << ", elsewhere " << elsewhere << "\n";
    writeWav (outDir.getChildFile ("steal_test.wav"), all);
    setParamValue (fm, "voices", 16.0f);
    return atOnset <= elsewhere; // フェード無しだと約1.35倍になる
}

// ---- Mono / Legato / グライドの検査 ----
struct NoteEvent { double time; int note; bool on; };

juce::AudioBuffer<float> renderEvents (DiapasonProcessor& fm, const std::vector<NoteEvent>& events, double totalSec)
{
    const int blocks = (int) (totalSec * kSr / kBlock);
    juce::AudioBuffer<float> all (2, blocks * kBlock), buf (2, kBlock);
    juce::MidiBuffer midi;
    for (int b = 0; b < blocks; ++b)
    {
        midi.clear();
        for (const auto& e : events)
        {
            const int pos = (int) (e.time * kSr) - b * kBlock;
            if (pos >= 0 && pos < kBlock)
                midi.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, (juce::uint8) 100)
                                    : juce::MidiMessage::noteOff (1, e.note), pos);
        }
        buf.clear();
        fm.processBlock (buf, midi);
        all.copyFrom (0, b * kBlock, buf, 0, 0, kBlock);
        all.copyFrom (1, b * kBlock, buf, 1, 0, kBlock);
    }
    // 余韻を消す
    for (int b = 0; b < (int) (1.0 * kSr / kBlock); ++b)
    {
        midi.clear();
        buf.clear();
        fm.processBlock (buf, midi);
    }
    return all;
}

// t 秒付近（±15ms）の周波数: 上向きゼロ交差の間隔の平均
double freqAt (const juce::AudioBuffer<float>& a, double t)
{
    const auto* x = a.getReadPointer (0);
    const int from = juce::jmax (1, (int) ((t - 0.015) * kSr)), to = juce::jmin (a.getNumSamples(), (int) ((t + 0.015) * kSr));
    double first = -1.0, last = -1.0;
    int count = 0;
    for (int i = from; i < to; ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f)
        {
            const double c = (i - 1) + x[i - 1] / (double) (x[i - 1] - x[i]);
            if (first < 0.0) first = c; else ++count;
            last = c;
        }
    return count > 0 ? kSr * count / (last - first) : 0.0;
}

double rmsAt (const juce::AudioBuffer<float>& a, double t)
{
    return a.getRMSLevel (0, (int) (t * kSr), (int) (0.01 * kSr));
}

// 最小RMS（区間内、10ms刻み）
double minRms (const juce::AudioBuffer<float>& a, double t0, double t1)
{
    double m = 1.0e9;
    for (double t = t0; t < t1; t += 0.005)
        m = std::min (m, rmsAt (a, t));
    return m;
}

bool monoTest (DiapasonProcessor& fm, const juce::File& outDir)
{
    // アタックがゆっくりの音色（R1=50）にして、エンベロープのやり直しを見分けやすくする
    fm.initVoice();
    setParamValue (fm, "op1_r1", 50.0f);
    setParamValue (fm, "drift", 0.0f);

    // 0.0s C4 押す → 0.6s G4 押す（C4は押したまま） → 1.2s G4 離す → 1.8s C4 離す
    const std::vector<NoteEvent> ev { { 0.0, 60, true }, { 0.6, 67, true }, { 1.2, 67, false }, { 1.8, 60, false } };
    const double c4 = 261.63, g4 = 392.0;
    bool ok = true;
    auto check = [&ok] (const juce::String& what, double value, double expected, double tol)
    {
        const bool good = std::abs (value - expected) <= tol;
        ok &= good;
        std::cout << (good ? "OK  " : "NG  ") << what << ": " << juce::String (value, 3) << " (expected " << expected << ")\n";
    };

    for (int mode : { 1, 2 }) // 1 = Mono, 2 = Legato
    {
        const juce::String name = mode == 1 ? "Mono" : "Legato";
        setParamValue (fm, "playMode", (float) mode);
        setParamValue (fm, "glideTime", 0.0f);
        const auto a = renderEvents (fm, ev, 2.3);
        writeWav (outDir.getChildFile ("mono_" + name + ".wav"), a);

        check (name + " freq @0.5s", freqAt (a, 0.5), c4, 2.0);
        check (name + " freq @0.9s", freqAt (a, 0.9), g4, 2.0);
        check (name + " freq @1.5s (前の音に戻る)", freqAt (a, 1.5), c4, 2.0);
        // 押し替え直後の音量の落ち込み（直前の音量に対する比）
        const double dip = minRms (a, 0.6, 0.75) / rmsAt (a, 0.55);
        if (mode == 1)
            check (name + " 押し替えでアタックし直す（音量比 < 0.5）", dip < 0.5 ? 1.0 : 0.0, 1.0, 0.0);
        else
            check (name + " 押し替えで途切れない（音量比 > 0.9）", dip > 0.9 ? 1.0 : 0.0, 1.0, 0.0);
        std::cout << "      音量比 " << juce::String (dip, 3) << "\n";
        check (name + " 全部離すと止まる", rmsAt (a, 2.25) < 1.0e-3 ? 1.0 : 0.0, 1.0, 0.0);
    }

    // グライド 0.2秒（Legato）: 中間点では周波数が幾何平均、0.25秒後には到着
    setParamValue (fm, "playMode", 2.0f);
    setParamValue (fm, "glideTime", 0.2f);
    setParamValue (fm, "glideMode", 0.0f);
    {
        const auto a = renderEvents (fm, ev, 2.3);
        writeWav (outDir.getChildFile ("mono_Glide.wav"), a);
        check ("Glide freq @+0.1s", freqAt (a, 0.7), std::sqrt (c4 * g4), 6.0);
        check ("Glide freq @+0.25s", freqAt (a, 0.85), g4, 2.0);
        check ("Glide back @+0.1s", freqAt (a, 1.3), std::sqrt (c4 * g4), 6.0);
    }

    // Fingered: 離してから押した音はグライドしない
    setParamValue (fm, "glideMode", 1.0f);
    {
        const std::vector<NoteEvent> ev2 { { 0.0, 60, true }, { 0.5, 60, false }, { 0.6, 67, true }, { 1.2, 67, false } };
        const auto a = renderEvents (fm, ev2, 1.5);
        check (juce::String::fromUTF8 ("Fingered 離して弾くとグライドなし @+0.05s"), freqAt (a, 0.66), g4, 2.0);
    }

    setParamValue (fm, "playMode", 0.0f);
    setParamValue (fm, "glideTime", 0.0f);
    setParamValue (fm, "glideMode", 0.0f);
    fm.initVoice();
    return ok;
}

// ---- デジタル（位相変調）/ アナログ（周波数変調）の検査 ----
// 単一周波数での振幅（ハン窓をかけたDFT）
double magAt (const juce::AudioBuffer<float>& a, double f, double t0, double t1)
{
    const auto* x = a.getReadPointer (0);
    const int n0 = (int) (t0 * kSr), n1 = juce::jmin (a.getNumSamples(), (int) (t1 * kSr));
    const int len = n1 - n0;
    double re = 0.0, im = 0.0;
    for (int n = 0; n < len; ++n)
    {
        const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * n / (len - 1));
        const double ph = juce::MathConstants<double>::twoPi * f * (n0 + n) / kSr;
        re += x[n0 + n] * w * std::cos (ph);
        im -= x[n0 + n] * w * std::sin (ph);
    }
    return std::sqrt (re * re + im * im) * 4.0 / len;
}

// ベッセル関数 J_n(x)（級数）
double besselJ (int n, double x)
{
    n = std::abs (n);
    double sum = 0.0, term = std::pow (x * 0.5, n) / std::tgamma (n + 1.0);
    for (int m = 0; m < 40; ++m)
    {
        sum += term;
        term *= -(x * 0.5) * (x * 0.5) / ((m + 1.0) * (m + 1.0 + n));
    }
    return sum;
}

// 側帯波の比 |J1/J0| から変調指数を求める
double fitIndex (double ratio)
{
    double lo = 1.0e-4, hi = 2.3;
    for (int k = 0; k < 60; ++k)
    {
        const double mid = 0.5 * (lo + hi);
        (std::abs (besselJ (1, mid) / besselJ (0, mid)) < ratio ? lo : hi) = mid;
    }
    return 0.5 * (lo + hi);
}

// 近くで最も強い周波数（0.1Hz刻みで探す）
double peakFreq (const juce::AudioBuffer<float>& a, double from, double to, double t0, double t1)
{
    double best = from, bestMag = -1.0;
    for (double f = from; f <= to; f += 0.1)
        if (const double m = magAt (a, f, t0, t1); m > bestMag)
        {
            bestMag = m;
            best = f;
        }
    return best;
}

bool digitalTest (DiapasonProcessor& fm, const juce::File& outDir)
{
    bool ok = true;
    const std::vector<NoteEvent> ev { { 0.0, 69, true }, { 1.0, 69, false } }; // A4 = 440Hz
    const double fmod = 440.0, fc = 6.0 * fmod;

    // 1) OP2(1:1) → OP1(6:1)。側帯波 fc ± k·fm の振幅がベッセル関数に一致するか
    double indexOf[2] {};
    for (int digital : { 0, 1 })
    {
        const juce::String name = digital ? "Digital" : "Analog ";
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "algorithm", 1.0f);
        setParamValue (fm, "op1_coarse", 6.0f);
        setParamValue (fm, "op2_level", 70.0f);
        setParamValue (fm, "op1_osc", (float) digital);
        setParamValue (fm, "op2_osc", (float) digital);
        const auto a = renderEvents (fm, ev, 1.2);
        writeWav (outDir.getChildFile ("fm_" + name.trim() + ".wav"), a);

        std::array<double, 7> mags {};
        for (int k = -3; k <= 3; ++k)
            mags[(size_t) (k + 3)] = magAt (a, fc + k * fmod, 0.3, 0.9);
        const double c = mags[3];
        const double index = fitIndex (0.5 * (mags[2] + mags[4]) / c);
        indexOf[digital] = index;
        std::cout << name << " 変調指数 " << juce::String (index, 4) << "\n";
        for (int k = -3; k <= 3; ++k)
        {
            if (k == 0)
                continue;
            const double measured = mags[(size_t) (k + 3)] / c;
            const double expected = std::abs (besselJ (k, index) / besselJ (0, index));
            const bool good = std::abs (measured - expected) <= 0.02 * expected + 0.002;
            ok &= good;
            std::cout << (good ? "OK  " : "NG  ") << name << " 側帯波 " << (k > 0 ? "+" : "") << k << ": "
                      << juce::String (measured, 4) << " (理論値 " << juce::String (expected, 4) << ")\n";
        }
    }
    {
        const bool good = std::abs (indexOf[1] / indexOf[0] - 1.0) < 0.02;
        ok &= good;
        std::cout << (good ? "OK  " : "NG  ") << "Digital と Analog の変調の深さが同じ: "
                  << juce::String (indexOf[1], 4) << " / " << juce::String (indexOf[0], 4) << "\n";
    }

    // 2) フィードバック7の単独オペレーター（ALG 32 の OP6）の音程
    for (int digital : { 0, 1 })
    {
        const juce::String name = digital ? "Digital" : "Analog ";
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "algorithm", 32.0f);
        setParamValue (fm, "feedback", 7.0f);
        setParamValue (fm, "op1_level", 0.0f);
        setParamValue (fm, "op6_level", 99.0f);
        setParamValue (fm, "op6_osc", (float) digital);
        const auto a = renderEvents (fm, ev, 1.2);
        writeWav (outDir.getChildFile ("fb7_" + name.trim() + ".wav"), a);
        const double f = peakFreq (a, 380.0, 500.0, 0.3, 0.9);
        if (digital)
        {
            const bool good = std::abs (f - 440.0) < 0.5;
            ok &= good;
            std::cout << (good ? "OK  " : "NG  ");
        }
        else
        {
            std::cout << "    ";
        }
        std::cout << name << " フィードバック7の基音: " << juce::String (f, 1) << " Hz（440Hz）\n";
    }

    fm.initVoice();
    return ok;
}

// ---- ユニゾンの検査 ----
juce::String J (const char* s) { return juce::String::fromUTF8 (s); }

// レビューで見つかった不具合の再現テスト
struct TimedMidi { int block; int offset; juce::MidiMessage msg; };

juce::AudioBuffer<float> runMidi (juce::AudioProcessor& proc, const std::vector<TimedMidi>& events, int numBlocks,
                                  std::function<void (int)> beforeBlock = {})
{
    juce::AudioBuffer<float> all (2, numBlocks * kBlock), buf (2, kBlock);
    juce::MidiBuffer midi;
    for (int b = 0; b < numBlocks; ++b)
    {
        if (beforeBlock)
            beforeBlock (b);
        midi.clear();
        for (const auto& e : events)
            if (e.block == b)
                midi.addEvent (e.msg, e.offset);
        buf.clear();
        proc.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch)
            all.copyFrom (ch, b * kBlock, buf, ch, 0, kBlock);
    }
    return all;
}

float maxJump (const juce::AudioBuffer<float>& a, int from, int to)
{
    float m = 0.0f;
    const float* x = a.getReadPointer (0);
    for (int i = juce::jmax (1, from); i < juce::jmin (to, a.getNumSamples()); ++i)
        m = juce::jmax (m, std::abs (x[i] - x[i - 1]));
    return m;
}

// 音色ファイル（.hfm）の検査
bool voiceFileTest (DiapasonProcessor& fm, const juce::File& outDir)
{
    bool ok = true;
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    auto report = [&] (const juce::String& name, bool pass, const juce::String& detail)
    {
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << name << ": " << detail << "\n";
    };
    std::vector<juce::RangedAudioParameter*> voiceParams;
    for (auto* p : fm.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p); rp != nullptr && VoiceFile::isVoiceParameter (rp->getParameterID()))
            voiceParams.push_back (rp);
    // つまみの単位の値を範囲で割ったもの（オン/オフは 0 か 1）
    auto values = [&]
    {
        std::vector<float> v;
        for (auto* p : voiceParams)
        {
            if (auto* b = dynamic_cast<juce::AudioParameterBool*> (p))
                v.push_back (b->get() ? 1.0f : 0.0f);
            else
                v.push_back (p->convertFrom0to1 (p->getValue()) / p->getNormalisableRange().getRange().getLength());
        }
        return v;
    };
    juce::Random rng (1234);
    auto randomise = [&]
    {
        for (auto* p : voiceParams)
            p->setValueNotifyingHost (rng.nextFloat());
        setParamValue (fm, "drift", 0.0f);  // 音の比較のため揺らぎなし
        setParamValue (fm, "lfoWave", 0.0f);
        setParamValue (fm, "keySync", 1.0f);  // 位相をそろえる
        setParamValue (fm, "lfoSync", 1.0f);
        setParamValue (fm, "glideTime", 0.0f);  // グライドは直前に弾いた音から始まるので、比べる間は止める
        setParamValue (fm, "unison", 1.0f);   // ユニゾンの音は位相が乱数
        setParamValue (fm, "arpOn", 0.0f);    // Random の並びは毎回違い、Latch は鍵を離しても鳴り続ける（保存と読み込みは --arp で確かめる）
    };
    auto maxDiff = [] (const std::vector<float>& a, const std::vector<float>& b, size_t& at)
    {
        float m = 0.0f;
        for (size_t i = 0; i < a.size(); ++i)
            if (std::abs (a[i] - b[i]) > m) { m = std::abs (a[i] - b[i]); at = i; }
        return m;
    };
    const auto file = outDir.getChildFile ("test_voice.hfm");

    // 1) でたらめな値で保存 → 別の値にして読み込み → 一致する。演奏環境の設定は変わらない
    randomise();
    const auto saved = values();
    VoiceFile::Info info;
    info.name = U ("テスト音色");
    info.category = "Brass";
    info.tags = { U ("明るい"), U ("太い") };
    info.comment = U ("1行目\n2行目");
    juce::String msg;
    report (U ("保存"), fm.saveVoice (file, info, msg), msg);
    report (U ("保存直後は編集なし"), ! fm.isVoiceModified(), "");
    setParamValue (fm, "fxEnable", 0.0f);  // ディレイの残りやコーラスの揺れの位置で音が変わらないよう、比べる間は止める
    renderNotes (fm, {}, 0.0, 0.1);
    const auto ref = renderNotes (fm, { 60, 64, 67 }, 0.5, 0.5);
    randomise();
    setParamValue (fm, "voices", 5.0f);
    report (U ("値を変えると編集あり"), fm.isVoiceModified(), "");
    report (U ("読み込み"), fm.loadVoice (file, msg), msg);
    size_t at = 0;
    const float d = maxDiff (saved, values(), at);
    report (U ("全パラメーターが一致"), d < 1.0e-3f, juce::String (d, 6) + " (" + voiceParams[at]->getParameterID() + ")");
    report (U ("Voices は読み込みで変わらない"), std::abs (fm.apvts.getRawParameterValue ("voices")->load() - 5.0f) < 0.01f, "");
    setParamValue (fm, "voices", 16.0f);
    const auto inf = fm.getVoiceInfo();
    report (U ("情報が一致（日本語の標準タグは英語の名前に）"), inf.name == info.name && inf.category == info.category
                && inf.tags == juce::StringArray { "Bright", "Fat" } && inf.comment == info.comment,
            inf.name + " / " + inf.category + " / " + inf.tags.joinIntoString (",") + " / " + inf.created);
    report (U ("読み込み直後は編集なし"), ! fm.isVoiceModified(), "");
    const auto again = renderNotes (fm, { 60, 64, 67 }, 0.5, 0.5);
    float audioDiff = 0.0f;
    for (int i = 0; i < ref.getNumSamples(); ++i)
        audioDiff = juce::jmax (audioDiff, std::abs (ref.getSample (0, i) - again.getSample (0, i)));
    report (U ("読み込み直した音が元と同じ"), audioDiff < 1.0e-3f * juce::jmax (1.0f, ref.getMagnitude (0, 0, ref.getNumSamples())),
            juce::String (audioDiff, 6));
    setParamValue (fm, "fxEnable", 1.0f);
    setParamValue (fm, "voices", 16.0f);
    setParamValue (fm, "masterGain", -12.0f);
    fm.loadVoice (file, msg);
    report (U ("Master は読み込みで変わらない"), std::abs (fm.apvts.getRawParameterValue ("masterGain")->load() + 12.0f) < 0.01f, "");
    setParamValue (fm, "masterGain", 0.0f);

    // 2) 足りない値・知らない ID・範囲外・読めない値・新しい版
    const auto odd = outDir.getChildFile ("test_odd.hfm");
    odd.replaceWithText (R"({ "format": "Diapason Voice", "version": 99, "name": "Odd",
      "params": { "op1_r1": 150, "op2_l1": -5, "fbMode": "FB Freq", "playMode": "Nope", "bogus": 1, "drift": 0.25 } })");
    report (U ("おかしなファイルも読める"), fm.loadVoice (odd, msg), msg);
    auto raw = [&] (const char* id) { return fm.apvts.getRawParameterValue (id)->load(); };
    report (U ("範囲外は範囲内に"), raw ("op1_r1") == 99.0f && raw ("op2_l1") == 0.0f, juce::String (raw ("op1_r1")) + ", " + juce::String (raw ("op2_l1")));
    report (U ("選択式は表示名で読む / 読めなければ初期値"), raw ("fbMode") == 1.0f && raw ("playMode") == 0.0f, "");
    report (U ("足りない値は初期値"), raw ("algorithm") == 1.0f && std::abs (raw ("drift") - 0.25f) < 1.0e-4f, "");
    report (U ("件数の表示"), msg.contains ("99") == false && msg.contains (U ("無視")) && msg.contains (U ("新しい版")), msg);

    // 3) 音色ファイルでないものは読まず、今の音色はそのまま
    const auto before = values();
    const auto bad = outDir.getChildFile ("test_bad.hfm");
    bad.replaceWithText (R"({ "format": "Something", "params": {} })");
    report (U ("形式違いは読み込まない"), ! fm.loadVoice (bad, msg) && maxDiff (before, values(), at) == 0.0f, msg);
    bad.replaceWithText ("not json");
    report (U ("JSON でないものは読み込まない"), ! fm.loadVoice (bad, msg) && maxDiff (before, values(), at) == 0.0f, msg);

    // 4) プロジェクトの状態に音色の情報と「編集済み」が残る
    fm.loadVoice (file, msg);
    setParamValue (fm, "op1_r1", 10.0f);
    juce::MemoryBlock st;
    fm.getStateInformation (st);
    std::unique_ptr<juce::AudioProcessor> other (createPluginFilter());
    auto& fm2 = dynamic_cast<DiapasonProcessor&> (*other);
    fm2.setStateInformation (st.getData(), (int) st.getSize());
    report (U ("状態の復元: 音色名・ファイル・編集済み"),
            fm2.getVoiceInfo().name == info.name && fm2.getVoiceFile() == file && fm2.isVoiceModified(),
            fm2.getVoiceInfo().name + " / " + fm2.getVoiceFile().getFileName());
    {
        // On / Off と整数のパラメーターに段階の途中の値（DAW や pluginval が入れることがある）が入っていても、
        // 状態を復元すると保存したときの値（段階の位置）にきっちり戻る（pluginval の厳しさ 10 で見つかった）
        auto* on = fm2.apvts.getParameter ("op6_on");
        auto* alg = fm2.apvts.getParameter ("algorithm");
        on->setValueNotifyingHost (1.0f);
        alg->setValueNotifyingHost (alg->convertTo0to1 (5.0f));
        juce::MemoryBlock snap;
        fm2.getStateInformation (snap);
        on->setValueNotifyingHost (0.885f);   // On のまま、値だけ途中
        alg->setValueNotifyingHost (alg->convertTo0to1 (5.0f) + 0.004f);  // 5 のまま、値だけ途中
        fm2.setStateInformation (snap.getData(), (int) snap.getSize());
        report (U ("状態の復元: On / Off と整数の値が段階の位置に戻る（途中の値が残らない）"),
                on->getValue() == 1.0f && alg->getValue() == alg->convertTo0to1 (5.0f),
                juce::String (on->getValue(), 4) + " / " + juce::String (alg->getValue(), 4));
    }

    {
        // DAW に伝える余韻: ON のキャリアの EG（離鍵後）の見積もりが、実際に音が消えるまでの時間と合う。
        // モジュレーターや OFF のオペレーターは数えない。L4 が聞こえる大きさなら上限 40 秒。リバーブの残響は足す
        fm.initVoice();
        setParamValue (fm, "fxEnable", 1.0f);
        const double initTail = fm.releaseTailSeconds();
        setParamValue (fm, "op1_r4", 40.0f);
        const double est = fm.releaseTailSeconds();
        renderNotes (fm, {}, 0.0, 0.1);
        const auto buf = renderNotes (fm, { 60 }, 0.5, 12.0);
        float peak = 0.0f;
        const int holdEnd = (int) (0.5 * kSr / kBlock) * kBlock;
        for (int i = 0; i < holdEnd; ++i)
            peak = std::max (peak, std::abs (buf.getSample (0, i)));
        int last = holdEnd;
        for (int i = holdEnd; i < buf.getNumSamples(); ++i)
            if (std::abs (buf.getSample (0, i)) > peak * 1.26e-4f)  // -78 dB
                last = i;
        const double actual = (last - holdEnd) / kSr;
        setParamValue (fm, "op2_r4", 5.0f);   // モジュレーター（アルゴリズム 1）
        setParamValue (fm, "op2_level", 99.0f);
        const bool modIgnored = std::abs (fm.releaseTailSeconds() - est) < 1.0e-9;
        setParamValue (fm, "op1_l4", 99.0f);
        const double sustained = fm.getTailLengthSeconds();
        setParamValue (fm, "op1_l4", 0.0f);
        setParamValue (fm, "op1_on", 0.0f);
        const double off = fm.releaseTailSeconds();
        setParamValue (fm, "op1_on", 1.0f);
        setParamValue (fm, "reverbOn", 1.0f);
        setParamValue (fm, "reverbMix", 25.0f);
        setParamValue (fm, "reverbDecay", 2.5f);
        setParamValue (fm, "reverbPreDelay", 20.0f);
        const double withReverb = fm.getTailLengthSeconds();
        report (U ("DAW に伝える余韻: キャリアの EG の見積もりが実際の消えるまでの時間と合う。モジュレーター・OFF は数えない、L4 で鳴り続けるなら 40 秒、リバーブは足す"),
                initTail < 0.2 && est >= actual * 0.95 && est <= actual * 1.5 && modIgnored && sustained == 40.0 && off == 0.0
                    && std::abs (withReverb - (est + 2.52)) < 0.01,
                "Init " + juce::String (initTail, 3) + " s / R4 40: " + juce::String (est, 2) + U (" s（実際 ") + juce::String (actual, 2)
                    + U (" s）/ L4 99: ") + juce::String (sustained, 1) + U (" s / OFF ") + juce::String (off, 1) + U (" s / ＋リバーブ ")
                    + juce::String (withReverb, 2) + " s");
        fm.initVoice();
    }

    // 5) Init と .syx の音色
    fm.initVoice();
    report (U ("Init で名前が Init、ファイルなし"), fm.getVoiceInfo().name == "Init" && fm.getVoiceFile() == juce::File() && ! fm.isVoiceModified(), "");
    juce::MemoryBlock mb;
    juce::File::getCurrentWorkingDirectory().getChildFile ("presets/OB8_Brass.syx").loadFileAsData (mb);
    fm.loadSyx (mb, "OB8", msg);
    fm.applyBankVoice (1);
    report (U (".syx の音色名と元のバンク"), fm.getVoiceInfo().sourceBank == "OB8" && fm.getVoiceInfo().sourceVoice == 2 && ! fm.isVoiceModified(),
            fm.getVoiceInfo().name);
    fm.setSyxOscDigital (true);
    report (U ("As Digital への切り替えは編集とみなさない"), ! fm.isVoiceModified(), "");
    fm.setSyxOscDigital (false);

    // 6) 音色ごとの Volume: 出力がその dB だけ変わる・保存される・古いファイルは 0 dB・.syx の音色で 0 dB に戻る
    {
        // 揺らぎのない Init で比べる。音量は 20 ms かけて変わるので、変えたあと無音を少し流してから測る
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "keySync", 1.0f);
        setParamValue (fm, "volume", 0.0f);
        renderNotes (fm, {}, 0.0, 0.1);
        const auto loud = renderNotes (fm, { 60 }, 0.3, 0.2);
        setParamValue (fm, "volume", -6.0f);
        renderNotes (fm, {}, 0.0, 0.1);
        const auto soft = renderNotes (fm, { 60 }, 0.3, 0.2);
        const float a = loud.getRMSLevel (0, 0, loud.getNumSamples()), b = soft.getRMSLevel (0, 0, soft.getNumSamples());
        const float dB = juce::Decibels::gainToDecibels (b / juce::jmax (1.0e-9f, a));
        report (U ("Volume -6 dB で出力が 6 dB 下がる"), a > 1.0e-4f && std::abs (dB + 6.0f) < 0.1f, juce::String (dB, 2) + " dB");

        const auto vf = outDir.getChildFile ("test_volume.hfm");
        setParamValue (fm, "volume", 7.5f);
        VoiceFile::Info vi;
        vi.name = "Volume";
        fm.saveVoice (vf, vi, msg);
        setParamValue (fm, "volume", 0.0f);
        fm.loadVoice (vf, msg);
        report (U ("Volume は音色に保存される"), std::abs (raw ("volume") - 7.5f) < 0.01f, juce::String (raw ("volume")));

        auto parsed = juce::JSON::parse (vf.loadFileAsString());
        if (auto* params = parsed.getProperty ("params", {}).getDynamicObject())
            params->removeProperty ("volume");
        const auto old = outDir.getChildFile ("test_volume_old.hfm");
        old.replaceWithText (juce::JSON::toString (parsed));
        setParamValue (fm, "volume", 5.0f);
        fm.loadVoice (old, msg);
        report (U ("Volume の無い古いファイルは 0 dB、足りない値として知らせない"),
                std::abs (raw ("volume")) < 0.01f && ! msg.contains (U ("足りない")), msg);

        setParamValue (fm, "volume", 6.0f);
        fm.applyBankVoice (1);
        report (U (".syx の音色を選ぶと Volume は 0 dB"), std::abs (raw ("volume")) < 0.01f, juce::String (raw ("volume")));
    }

    // 7) タグの日英: 標準のタグは英語の名前で持ち、画面の言語で出す。日本語で書かれた古いファイル・tags.json も読める
    {
        const auto langBefore = Lang::current();
        report (U ("tagKey: 日本語・大文字小文字の違い → 英語の名前、標準以外はそのまま"),
                VoiceFile::tagKey (U ("明るい")) == "Bright" && VoiceFile::tagKey (" slow attack ") == "Slow Attack"
                    && VoiceFile::tagKey (U ("自作タグ")) == U ("自作タグ"),
                VoiceFile::tagKey (U ("明るい")));
        Lang::set (Lang::Id::ja, false);
        const auto ja = VoiceFile::tagLabels ({ "Bright", "Long Tail", U ("自作タグ") });
        const auto jaDefaults = VoiceFile::defaultTags();
        Lang::set (Lang::Id::en, false);
        const auto en = VoiceFile::tagLabels ({ "Bright", "Long Tail", U ("自作タグ") });
        Lang::set (langBefore, false);
        report (U ("tagLabel: 画面の言語で出す"), ja == U ("明るい, 余韻長め, 自作タグ") && en == U ("Bright, Long Tail, 自作タグ"), ja + " / " + en);
        report (U ("候補の初期値は言語によらず英語の名前"), jaDefaults.size() == 16 && jaDefaults[0] == "Bright" && jaDefaults.contains ("WIP"),
                jaDefaults.joinIntoString (","));

        // 日本語のタグが書かれた古いファイル → 英語の名前で読む。書き換えると英語で保存される
        auto parsed = juce::JSON::parse (file.loadFileAsString());
        juce::Array<juce::var> oldTags { U ("明るい"), U ("自作タグ"), "bright" };
        parsed.getDynamicObject()->setProperty ("tags", oldTags);
        const auto old = outDir.getChildFile ("test_tags_ja.hfm");
        old.replaceWithText (juce::JSON::toString (parsed));
        VoiceFile::Info ti;
        VoiceFile::readInfo (old, ti);
        report (U ("日本語のタグのファイルを読む（重なりは 1 つに）"), ti.tags == juce::StringArray { "Bright", U ("自作タグ") }, ti.tags.joinIntoString (","));
        VoiceLibrary::rewriteInfo (old, [] (VoiceFile::Info& i) { i.comment = "rewritten"; });
        const auto text = old.loadFileAsString();
        report (U ("書き換えると英語の名前で保存"), text.contains ("\"Bright\"") && ! text.contains (U ("明るい")) && text.contains (U ("自作タグ")), "");

        // 日本語で書かれた tags.json
        const auto folderBefore = VoiceFile::folderOverride();
        const auto tagRoot = outDir.getChildFile ("tags_ja");
        tagRoot.deleteRecursively();
        tagRoot.createDirectory();
        VoiceFile::folderOverride() = tagRoot;
        VoiceFile::tagFile().replaceWithText (U ("{ \"format\": \"Diapason Tags\", \"version\": 1, \"tags\": [ \"暗い\", \"自作タグ\", \"Dark\" ] }"));
        const auto cands = VoiceFile::tagCandidates();
        VoiceFile::folderOverride() = folderBefore;
        report (U ("日本語の tags.json を読む"), cands == juce::StringArray { "Dark", U ("自作タグ") }, cands.joinIntoString (","));
    }

    // 8) ピッチベンドの幅と Master Tune: Init の A4 をピッチベンド付きで鳴らし、周波数をゼロクロスで測る
    {
        auto measureHz = [&] (int wheel)
        {
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            std::vector<float> x;
            const int blocks = (int) (0.4 * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                {
                    midi.addEvent (juce::MidiMessage::pitchWheel (1, wheel), 0);
                    midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) 100), 1);
                }
                if (b == blocks - 1)
                {
                    midi.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
                    midi.addEvent (juce::MidiMessage::pitchWheel (1, 8192), 1);
                }
                buf.clear();
                fm.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i)
                    x.push_back (buf.getSample (0, i));
            }
            renderNotes (fm, {}, 0.0, 0.3);
            double first = -1.0, last = -1.0;
            int n = 0;
            for (size_t i = x.size() / 2; i + 1 < x.size() - (size_t) kBlock; ++i)  // 立ち上がりを避けて後半、離す前まで（離した後のごく小さな揺れを数えない）
                if (x[i] <= 0.0f && x[i + 1] > 0.0f)
                {
                    const double t = (double) i + x[i] / (x[i] - x[i + 1]);
                    if (first < 0.0)
                        first = t;
                    else
                        ++n;
                    last = t;
                }
            return n > 0 ? kSr * n / (last - first) : 0.0;
        };
        // 1 のデジタルのサイン波だけを鳴らす（倍音があるとゼロクロスが増える）
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "keySync", 1.0f);
        setParamValue (fm, "feedback", 0.0f);
        setParamValue (fm, "op1_osc", 1.0f);
        for (const char* off : { "op2_on", "op3_on", "op4_on", "op5_on", "op6_on" })
            setParamValue (fm, off, 0.0f);
        const double plain = measureHz (8192);
        const double up2 = measureHz (16383);
        setParamValue (fm, "bendRange", 12.0f);
        const double up12 = measureHz (16383), down12 = measureHz (0);
        setParamValue (fm, "bendRange", 0.0f);
        const double up0 = measureHz (16383);
        setParamValue (fm, "bendRange", 2.0f);
        setParamValue (fm, "masterTune", 442.0f);
        const double tuned = measureHz (8192);
        setParamValue (fm, "masterTune", 440.0f);
        const auto near = [] (double a, double b) { return std::abs (a - b) < 0.5; };
        const auto bent = [] (double semis) { return 440.0 * std::exp2 (semis * (8191.0 / 8192.0) / 12.0); };
        report (U ("ピッチベンド: 幅 2（初期値）で上に 2 半音、12 で 1 オクターブ上下、0 で動かない"),
                near (plain, 440.0) && near (up2, bent (2.0)) && near (up12, bent (12.0)) && near (down12, 220.0) && near (up0, 440.0),
                juce::String (plain, 1) + " / " + juce::String (up2, 1) + " / " + juce::String (up12, 1) + " / " + juce::String (down12, 1) + " / " + juce::String (up0, 1));
        report (U ("Master Tune 442 Hz で A4 が 442 Hz"), near (tuned, 442.0), juce::String (tuned, 2));

        // ベンドの幅は音色に保存、Master Tune は保存しない。古いファイル（幅なし）は 2
        setParamValue (fm, "bendRange", 7.0f);
        setParamValue (fm, "masterTune", 445.0f);
        const auto bf = outDir.getChildFile ("test_bend.hfm");
        VoiceFile::Info bi;
        bi.name = "Bend";
        fm.saveVoice (bf, bi, msg);
        const auto bendText = bf.loadFileAsString();
        setParamValue (fm, "bendRange", 2.0f);
        fm.loadVoice (bf, msg);
        report (U ("ベンドの幅は音色に保存、Master Tune は保存しない（読み込んでも変わらない）"),
                std::abs (raw ("bendRange") - 7.0f) < 0.01f && ! bendText.contains ("masterTune") && std::abs (raw ("masterTune") - 445.0f) < 0.01f,
                juce::String (raw ("bendRange")) + " / " + juce::String (raw ("masterTune")));
        auto parsed = juce::JSON::parse (bendText);
        parsed.getProperty ("params", {}).getDynamicObject()->removeProperty ("bendRange");
        const auto old = outDir.getChildFile ("test_bend_old.hfm");
        old.replaceWithText (juce::JSON::toString (parsed));
        fm.loadVoice (old, msg);
        report (U ("ベンドの幅の無い古いファイルは 2、足りない値として知らせない"),
                std::abs (raw ("bendRange") - 2.0f) < 0.01f && ! msg.contains (U ("足りない")), msg);
        setParamValue (fm, "bendRange", 9.0f);
        fm.initVoice();
        report (U ("Init でベンドの幅は 2、Master Tune はそのまま"),
                std::abs (raw ("bendRange") - 2.0f) < 0.01f && std::abs (raw ("masterTune") - 445.0f) < 0.01f, "");
        setParamValue (fm, "masterTune", 440.0f);
    }

    // 8b) アフタータッチとブレス: LFO のビブラート・トレモロの深さが増える
    {
        // 後半の周期のばらつき（最長 / 最短）と、10 ms ごとの RMS のばらつき（最大 / 最小）
        auto measureMod = [&] (const juce::MidiMessage& ctrl)
        {
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            std::vector<float> x;
            const int blocks = (int) (1.2 * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                {
                    midi.addEvent (ctrl, 0);
                    midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) 100), 1);
                }
                if (b == blocks - 1)
                    midi.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i)
                    x.push_back (buf.getSample (0, i));
            }
            juce::MidiBuffer resetMidi;
            resetMidi.addEvent (juce::MidiMessage::channelPressureChange (1, 0), 0);
            resetMidi.addEvent (juce::MidiMessage::controllerEvent (1, 2, 0), 0);
            buf.clear();
            fm.processBlock (buf, resetMidi);
            renderNotes (fm, {}, 0.0, 0.3);

            const size_t from = x.size() / 4, to = x.size() - (size_t) kBlock;
            double prev = -1.0, minP = 1e9, maxP = 0.0;
            for (size_t i = from; i + 1 < to; ++i)
                if (x[i] <= 0.0f && x[i + 1] > 0.0f)
                {
                    const double t = (double) i + x[i] / (x[i] - x[i + 1]);
                    if (prev >= 0.0)
                    {
                        minP = std::min (minP, t - prev);
                        maxP = std::max (maxP, t - prev);
                    }
                    prev = t;
                }
            const size_t win = (size_t) (0.01 * kSr);
            double minR = 1e9, maxR = 0.0;
            for (size_t i = from; i + win < to; i += win)
            {
                double e = 0.0;
                for (size_t k = 0; k < win; ++k)
                    e += (double) x[i + k] * x[i + k];
                const double r = std::sqrt (e / (double) win);
                minR = std::min (minR, r);
                maxR = std::max (maxR, r);
            }
            return std::pair<double, double> { maxP / std::max (1e-9, minP), maxR / std::max (1e-9, minR) };
        };
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "keySync", 1.0f);
        setParamValue (fm, "feedback", 0.0f);
        setParamValue (fm, "op1_osc", 1.0f);
        for (const char* off : { "op2_on", "op3_on", "op4_on", "op5_on", "op6_on" })
            setParamValue (fm, off, 0.0f);
        setParamValue (fm, "lfoWave", 4.0f);  // Sine
        setParamValue (fm, "lfoSpeed", 60.0f);
        setParamValue (fm, "lfoDelay", 0.0f);
        setParamValue (fm, "lfoPmd", 0.0f);
        setParamValue (fm, "lfoAmd", 0.0f);
        setParamValue (fm, "pms", 7.0f);
        setParamValue (fm, "op1_ams", 3.0f);

        const auto atMsg = juce::MidiMessage::channelPressureChange (1, 127);
        const auto bc = juce::MidiMessage::controllerEvent (1, 2, 127);
        const auto none = measureMod (juce::MidiMessage::channelPressureChange (1, 0));
        const auto atOff = measureMod (atMsg), bcOff = measureMod (bc);  // 深さ 0 のまま
        setParamValue (fm, "atPitch", 99.0f);
        const auto atP = measureMod (atMsg);
        setParamValue (fm, "atPitch", 0.0f);
        setParamValue (fm, "atAmp", 99.0f);
        const auto atA = measureMod (atMsg);
        setParamValue (fm, "atAmp", 0.0f);
        setParamValue (fm, "bcPitch", 99.0f);
        const auto bcP = measureMod (bc);
        setParamValue (fm, "bcPitch", 0.0f);
        setParamValue (fm, "bcAmp", 99.0f);
        const auto bcA = measureMod (bc);
        setParamValue (fm, "bcAmp", 0.0f);
        const auto still = [] (std::pair<double, double> m) { return m.first < 1.01 && m.second < 1.05; };
        const auto fmt = [] (std::pair<double, double> m) { return juce::String (m.first, 3) + "/" + juce::String (m.second, 2); };
        report (U ("深さ 0 ならアフタータッチ・ブレスを送っても揺れない"), still (none) && still (atOff) && still (bcOff),
                fmt (none) + " " + fmt (atOff) + " " + fmt (bcOff));
        report (U ("AT Pitch / BC Pitch で音程が揺れる（音量は揺れない）"),
                atP.first > 1.03 && bcP.first > 1.03 && atP.second < 1.2 && bcP.second < 1.2, fmt (atP) + " " + fmt (bcP));
        report (U ("AT Amp / BC Amp で音量が揺れる（音程は揺れない）"),
                atA.second > 1.5 && bcA.second > 1.5 && atA.first < 1.01 && bcA.first < 1.01, fmt (atA) + " " + fmt (bcA));

        // 音色に保存。値の無い古いファイルは 0、足りない値として知らせない。Init で 0
        setParamValue (fm, "atPitch", 11.0f);
        setParamValue (fm, "atAmp", 22.0f);
        setParamValue (fm, "bcPitch", 33.0f);
        setParamValue (fm, "bcAmp", 44.0f);
        const auto cf = outDir.getChildFile ("test_ctrl.hfm");
        VoiceFile::Info ci;
        ci.name = "Ctrl";
        fm.saveVoice (cf, ci, msg);
        fm.initVoice();
        fm.loadVoice (cf, msg);
        report (U ("アフタータッチ・ブレスの深さを音色に保存"),
                raw ("atPitch") == 11.0f && raw ("atAmp") == 22.0f && raw ("bcPitch") == 33.0f && raw ("bcAmp") == 44.0f, "");
        auto parsed = juce::JSON::parse (cf.loadFileAsString());
        for (auto* id : { "atPitch", "atAmp", "bcPitch", "bcAmp" })
            parsed.getProperty ("params", {}).getDynamicObject()->removeProperty (id);
        const auto old = outDir.getChildFile ("test_ctrl_old.hfm");
        old.replaceWithText (juce::JSON::toString (parsed));
        fm.loadVoice (old, msg);
        report (U ("値の無い古いファイルは 0、足りない値として知らせない"),
                raw ("atPitch") == 0.0f && raw ("atAmp") == 0.0f && raw ("bcPitch") == 0.0f && raw ("bcAmp") == 0.0f
                    && ! msg.contains (U ("足りない")), msg);
        fm.loadVoice (cf, msg);
        fm.initVoice();
        report (U ("Init でアフタータッチ・ブレスの深さは 0"),
                raw ("atPitch") == 0.0f && raw ("atAmp") == 0.0f && raw ("bcPitch") == 0.0f && raw ("bcAmp") == 0.0f, "");
    }

    // 8c) DAW のプログラム一覧（0 = Init、1〜 = 同梱の音色）
    {
        fm.initVoice();
        fm.clearHistory();
        const int num = fm.getNumPrograms();
        const auto& cats = VoiceFile::categories();
        bool sorted = true, unique = true;
        int prevRank = -1;
        juce::String prevName;
        juce::StringArray names;
        for (int i = 1; i < num; ++i)
        {
            const auto n = fm.getProgramName (i);
            const auto cat = n.upToFirstOccurrenceOf (": ", false, false), name = n.fromFirstOccurrenceOf (": ", false, false);
            const int rank = cats.indexOf (cat);
            if (rank < 0 || rank < prevRank || (rank == prevRank && prevName.compareNatural (name) > 0))
                sorted = false;
            if (names.contains (n))
                unique = false;
            names.add (n);
            prevRank = rank;
            prevName = name;
        }
        report (U ("プログラム一覧: Init + 同梱の 80 音色、カテゴリー順・名前順"),
                num == 81 && fm.getProgramName (0) == "Init" && sorted && unique,
                juce::String (num) + " / " + fm.getProgramName (0) + " / " + fm.getProgramName (1) + " / " + fm.getProgramName (num - 1));

        const auto nameOf = [&] (int i) { return fm.getProgramName (i).fromFirstOccurrenceOf (": ", false, false); };
        fm.setCurrentProgram (5);
        fm.applyPendingProgram();
        const bool loaded = fm.getCurrentProgram() == 5 && fm.getVoiceInfo().name == nameOf (5) && ! fm.isVoiceModified();
        report (U ("番号を選ぶと音色を読み込む"), loaded, fm.getVoiceInfo().name + " / " + nameOf (5));
        fm.undo();
        report (U ("プログラムの切り替えを Undo で戻せる"), fm.getVoiceInfo().name == "Init", fm.getVoiceInfo().name);
        fm.redo();

        setParamValue (fm, "op1_level", 12.0f);
        fm.setCurrentProgram (5);
        fm.applyPendingProgram();
        report (U ("今と同じ番号を選んでも調整した値は変わらない"), std::abs (raw ("op1_level") - 12.0f) < 0.01f, juce::String (raw ("op1_level")));

        juce::MemoryBlock state;
        fm.getStateInformation (state);
        fm.setCurrentProgram (7);
        fm.applyPendingProgram();
        fm.setStateInformation (state.getData(), (int) state.getSize());
        fm.setCurrentProgram (5);  // DAW がプロジェクトを開いたあとに番号を選び直す場合
        fm.applyPendingProgram();
        report (U ("状態の保存と復元で番号が残り、選び直しても音は保存した値のまま"),
                fm.getCurrentProgram() == 5 && std::abs (raw ("op1_level") - 12.0f) < 0.01f,
                juce::String (fm.getCurrentProgram()) + " / " + juce::String (raw ("op1_level")));

        juce::MidiBuffer pc;
        pc.addEvent (juce::MidiMessage::programChange (1, 10), 0);
        juce::AudioBuffer<float> buf (2, kBlock);
        fm.processBlock (buf, pc);
        fm.applyPendingProgram();
        report (U ("MIDI のプログラムチェンジで切り替わる"),
                fm.getCurrentProgram() == 10 && fm.getVoiceInfo().name == nameOf (10), fm.getVoiceInfo().name);
        pc.clear();
        pc.addEvent (juce::MidiMessage::programChange (1, 0), 0);
        fm.processBlock (buf, pc);
        fm.applyPendingProgram();
        report (U ("プログラムチェンジ 0 で Init"), fm.getCurrentProgram() == 0 && fm.getVoiceInfo().name == "Init", fm.getVoiceInfo().name);
        renderNotes (fm, {}, 0.0, 0.1);
        fm.initVoice();
        fm.clearHistory();
    }

    // 8d) エフェクト（Chorus・Delay）と全体のスイッチ
    {
        // A4 を 50 ms 鳴らして離し、左右の出力を集める
        auto play = [&] (double seconds)
        {
            renderNotes (fm, {}, 0.0, 0.3);  // 前の音・フェードを終わらせる
            std::vector<float> L, R;
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            const int blocks = (int) (seconds * kSr / kBlock), offBlock = (int) (0.05 * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) 100), 0);
                if (b == offBlock)
                    midi.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i)
                {
                    L.push_back (buf.getSample (0, i));
                    R.push_back (buf.getSample (1, i));
                }
            }
            return std::pair<std::vector<float>, std::vector<float>> { L, R };
        };
        auto rms = [&] (const std::vector<float>& x, double from, double to)
        {
            const auto a = (size_t) (from * kSr), b = std::min (x.size(), (size_t) (to * kSr));
            double e = 0.0;
            for (size_t i = a; i < b; ++i)
                e += (double) x[i] * x[i];
            return b > a ? std::sqrt (e / (double) (b - a)) : 0.0;
        };
        auto maxAbsDiff = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            float d = 0.0f;
            for (size_t i = 0; i < std::min (a.size(), b.size()); ++i)
                d = std::max (d, std::abs (a[i] - b[i]));
            return d;
        };
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "fxEnable", 1.0f);
        const auto dry = play (1.0);
        const double dryLevel = rms (dry.first, 0.0, 0.05);

        // Delay: 200 ms、返りは 1 回（Feedback 0）
        setParamValue (fm, "delayOn", 1.0f);
        setParamValue (fm, "delayTime", 200.0f);
        setParamValue (fm, "delayFeedback", 0.0f);
        setParamValue (fm, "delayMix", 50.0f);
        const auto d1 = play (1.0);
        const double before = rms (d1.first, 0.12, 0.19), echo = rms (d1.first, 0.2, 0.25), after = rms (d1.first, 0.4, 0.6);
        report (U ("Delay 200 ms: 返りが 200 ms 後に来て、Feedback 0 なら 1 回だけ"),
                before < dryLevel * 0.01 && echo > dryLevel * 0.3 && after < dryLevel * 0.01,
                juce::String (dryLevel, 4) + " / " + juce::String (before, 5) + " / " + juce::String (echo, 4) + " / " + juce::String (after, 5));

        // Sync 1/4（テンポが分からないので 120 BPM → 500 ms）
        setParamValue (fm, "delaySync", (float) Fx::delaySyncNames().indexOf ("1/4"));
        const auto d2 = play (1.0);
        report (U ("Delay Sync 1/4: 120 BPM で 500 ms"),
                rms (d2.first, 0.12, 0.48) < dryLevel * 0.01 && rms (d2.first, 0.5, 0.55) > dryLevel * 0.3,
                juce::String (rms (d2.first, 0.12, 0.48), 5) + " / " + juce::String (rms (d2.first, 0.5, 0.55), 4));
        setParamValue (fm, "delaySync", 0.0f);

        // Ping-Pong: 1 回目の返りは左、2 回目は右
        setParamValue (fm, "delayPingPong", 1.0f);
        setParamValue (fm, "delayFeedback", 50.0f);
        const auto d3 = play (1.0);
        const double l1 = rms (d3.first, 0.2, 0.25), r1 = rms (d3.second, 0.2, 0.25);
        const double l2 = rms (d3.first, 0.4, 0.45), r2 = rms (d3.second, 0.4, 0.45);
        report (U ("Ping-Pong: 返りが左 → 右と交互に来る"), l1 > r1 * 10.0 && r2 > l2 * 10.0 && r2 > 0.0,
                juce::String (l1, 4) + "/" + juce::String (r1, 5) + "  " + juce::String (l2, 5) + "/" + juce::String (r2, 4));
        setParamValue (fm, "delayPingPong", 0.0f);
        report (U ("DAW に知らせる余韻の長さ（Delay On のとき）"), fm.getTailLengthSeconds() > 1.0,
                juce::String (fm.getTailLengthSeconds(), 2));

        // 全体のスイッチ Off: エフェクトが On でも、出力はエフェクトなしと同じ
        setParamValue (fm, "chorusOn", 1.0f);
        setParamValue (fm, "fxEnable", 0.0f);
        const auto bypass = play (1.0);
        report (U ("FX Off: 音色のエフェクトが On でも素通し（エフェクトなしと一致）"),
                maxAbsDiff (bypass.first, dry.first) == 0.0f && maxAbsDiff (bypass.second, dry.second) == 0.0f
                    && fm.getTailLengthSeconds() == juce::jmin (40.0, fm.releaseTailSeconds()),  // 余韻は EG の分だけ
                juce::String (maxAbsDiff (bypass.first, dry.first)));
        setParamValue (fm, "fxEnable", 1.0f);
        setParamValue (fm, "delayOn", 0.0f);

        // Chorus: 左右に差が出る（エフェクトなしでは左右同じ）
        const auto ch = play (0.5);
        report (U ("Chorus: 左右の音に差が出る（なしでは同じ）"),
                maxAbsDiff (dry.first, dry.second) == 0.0f && maxAbsDiff (ch.first, ch.second) > 0.01f,
                juce::String (maxAbsDiff (dry.first, dry.second)) + " / " + juce::String (maxAbsDiff (ch.first, ch.second), 4));
        setParamValue (fm, "chorusMix", 0.0f);
        const auto ch0 = play (0.5);
        report (U ("Chorus Mix 0: 元の音のまま"), maxAbsDiff (ch0.first, dry.first) < 1.0e-5f, juce::String (maxAbsDiff (ch0.first, dry.first)));

        // 保存: エフェクトは音色に、全体のスイッチは音色に入れない
        setParamValue (fm, "chorusMix", 40.0f);
        setParamValue (fm, "delayOn", 1.0f);
        setParamValue (fm, "delayTime", 420.0f);
        setParamValue (fm, "fxEnable", 0.0f);
        const auto ef = outDir.getChildFile ("test_fx.hfm");
        VoiceFile::Info ei;
        ei.name = "Fx";
        fm.saveVoice (ef, ei, msg);
        const auto fxText = ef.loadFileAsString();
        fm.initVoice();
        report (U ("Init: エフェクトは Off、全体のスイッチはそのまま"),
                raw ("chorusOn") == 0.0f && raw ("delayOn") == 0.0f && raw ("fxEnable") == 0.0f, "");
        fm.loadVoice (ef, msg);
        report (U ("エフェクトを音色に保存、全体のスイッチは保存しない"),
                raw ("chorusOn") == 1.0f && std::abs (raw ("chorusMix") - 40.0f) < 0.01f && raw ("delayOn") == 1.0f
                    && std::abs (raw ("delayTime") - 420.0f) < 0.6f && ! fxText.contains ("fxEnable"),
                juce::String (raw ("delayTime")));
        auto parsed = juce::JSON::parse (fxText);
        for (auto* id : { "chorusOn", "chorusRate", "chorusDepth", "chorusMix", "delayOn", "delayTime", "delaySync",
                          "delayFeedback", "delayTone", "delayPingPong", "delayMix" })
            parsed.getProperty ("params", {}).getDynamicObject()->removeProperty (id);
        const auto old = outDir.getChildFile ("test_fx_old.hfm");
        old.replaceWithText (juce::JSON::toString (parsed));
        fm.loadVoice (old, msg);
        report (U ("エフェクトの値の無い古いファイルは Off、足りない値として知らせない"),
                raw ("chorusOn") == 0.0f && raw ("delayOn") == 0.0f && ! msg.contains (U ("足りない")), msg);
        juce::MemoryBlock fxState;
        fm.getStateInformation (fxState);
        setParamValue (fm, "fxEnable", 1.0f);
        fm.setStateInformation (fxState.getData(), (int) fxState.getSize());
        report (U ("全体のスイッチはプロジェクト（状態）に保存"), raw ("fxEnable") == 0.0f, "");
        setParamValue (fm, "fxEnable", 1.0f);
        fm.initVoice();
        fm.clearHistory();
        renderNotes (fm, {}, 0.0, 0.3);
    }

    // 8e) トレモロ / オートパン
    {
        // A4 を押したまま鳴らし、左右の出力を集める
        auto hold = [&] (double seconds)
        {
            renderNotes (fm, {}, 0.0, 0.3);
            std::vector<float> L, R;
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            const int blocks = (int) (seconds * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) 100), 0);
                if (b == blocks - 1)
                    midi.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i)
                {
                    L.push_back (buf.getSample (0, i));
                    R.push_back (buf.getSample (1, i));
                }
            }
            return std::pair<std::vector<float>, std::vector<float>> { L, R };
        };
        // 10 ms ごとの RMS（0.2 秒から、離す前まで）
        auto envelope = [&] (const std::vector<float>& x)
        {
            std::vector<double> e;
            const auto win = (size_t) (0.01 * kSr);
            for (size_t i = (size_t) (0.2 * kSr); i + win + (size_t) kBlock < x.size(); i += win)
            {
                double sum = 0.0;
                for (size_t k = 0; k < win; ++k)
                    sum += (double) x[i + k] * x[i + k];
                e.push_back (std::sqrt (sum / (double) win));
            }
            return e;
        };
        // 揺れの速さ: 平均を下から上へ横切る間隔から（Hz）
        auto wobbleHz = [] (const std::vector<double>& e)
        {
            double mean = 0.0;
            for (auto v : e)
                mean += v;
            mean /= (double) juce::jmax ((size_t) 1, e.size());
            int first = -1, last = -1, n = 0;
            for (size_t i = 1; i < e.size(); ++i)
                if (e[i - 1] < mean && e[i] >= mean)
                {
                    if (first < 0)
                        first = (int) i;
                    else
                        ++n;
                    last = (int) i;
                }
            return n > 0 ? n / ((last - first) * 0.01) : 0.0;
        };
        auto minMax = [] (const std::vector<double>& e)
        {
            return std::pair<double, double> { *std::min_element (e.begin(), e.end()), *std::max_element (e.begin(), e.end()) };
        };
        // 揺れの幅のうち、上下の端の 15% に入っている割合（矩形に近いほど大きい）
        auto edgeShare = [] (const std::vector<double>& e)
        {
            const double lo = *std::min_element (e.begin(), e.end()), hi = *std::max_element (e.begin(), e.end());
            int n = 0;
            for (auto v : e)
                if (v < lo + (hi - lo) * 0.15 || v > hi - (hi - lo) * 0.15)
                    ++n;
            return (double) n / (double) e.size();
        };
        auto maxAbsDiff = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            float d = 0.0f;
            for (size_t i = 0; i < std::min (a.size(), b.size()); ++i)
                d = std::max (d, std::abs (a[i] - b[i]));
            return d;
        };

        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "fxEnable", 1.0f);
        const auto dry = hold (1.6);

        setParamValue (fm, "tremoloOn", 1.0f);
        setParamValue (fm, "tremoloMode", 0.0f);  // Tremolo
        setParamValue (fm, "tremoloRate", 4.0f);
        setParamValue (fm, "tremoloDepth", 100.0f);
        const auto t1 = hold (1.6);
        const auto e1 = envelope (t1.first);
        const auto [lo1, hi1] = minMax (e1);
        report (U ("Tremolo: 4 Hz で音量が揺れ、Depth 100% でほぼ 0 まで下がる"),
                std::abs (wobbleHz (e1) - 4.0) < 0.3 && lo1 < hi1 * 0.1 && maxAbsDiff (t1.first, t1.second) == 0.0f,
                juce::String (wobbleHz (e1), 2) + " Hz / " + juce::String (lo1 / hi1, 3));

        setParamValue (fm, "tremoloDepth", 0.0f);
        const auto t0 = hold (1.6);
        report (U ("Tremolo Depth 0: 元の音のまま"), maxAbsDiff (t0.first, dry.first) < 1.0e-5f, juce::String (maxAbsDiff (t0.first, dry.first)));
        setParamValue (fm, "tremoloDepth", 100.0f);

        setParamValue (fm, "tremoloShape", 100.0f);
        const auto ts = hold (1.6);
        const double share0 = edgeShare (e1), share1 = edgeShare (envelope (ts.first));
        report (U ("Shape 100%: 揺れが矩形に近づく（端にいる時間が増える）"), share1 > share0 + 0.2,
                juce::String (share0, 2) + " -> " + juce::String (share1, 2));
        setParamValue (fm, "tremoloShape", 0.0f);

        setParamValue (fm, "tremoloSync", (float) Fx::tremoloSyncNames().indexOf ("1/4"));
        const auto tsync = hold (1.6);
        report (U ("Tremolo Sync 1/4: 120 BPM で 2 Hz"), std::abs (wobbleHz (envelope (tsync.first)) - 2.0) < 0.2,
                juce::String (wobbleHz (envelope (tsync.first)), 2) + " Hz");
        setParamValue (fm, "tremoloSync", 0.0f);

        // 再生中は曲の拍の位置に合わせる: 120 BPM・1/4 で、音量の山は拍の 1/4 の位置（0.125 + 0.5k 秒）
        {
            struct TestPlayHead final : public juce::AudioPlayHead
            {
                double ppq = 0.0;
                juce::Optional<PositionInfo> getPosition() const override
                {
                    PositionInfo info;
                    info.setBpm (120.0);
                    info.setPpqPosition (ppq);
                    info.setIsPlaying (true);
                    return info;
                }
            } head;
            setParamValue (fm, "tremoloSync", (float) Fx::tremoloSyncNames().indexOf ("1/4"));
            renderNotes (fm, {}, 0.0, 0.3);
            fm.setPlayHead (&head);
            head.ppq = 3.3;  // 拍の途中から再生を始める
            std::vector<float> L;
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            const int blocks = (int) (1.2 * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) 100), 0);
                if (b == blocks - 1)
                    midi.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                head.ppq += kBlock / kSr * 2.0;
                for (int i = 0; i < kBlock; ++i)
                    L.push_back (buf.getSample (0, i));
            }
            fm.setPlayHead (nullptr);
            setParamValue (fm, "tremoloSync", 0.0f);
            // 0.5〜1.0 秒の山の位置を、曲の拍（3.3 拍から始まる）で表す
            const auto win = (size_t) (0.005 * kSr);
            double best = -1.0, bestT = 0.0;
            for (size_t i = (size_t) (0.5 * kSr); i + win < (size_t) (1.0 * kSr); i += win)
            {
                double e = 0.0;
                for (size_t k = 0; k < win; ++k)
                    e += (double) L[i + k] * L[i + k];
                if (e > best)
                {
                    best = e;
                    bestT = ((double) i + win * 0.5) / kSr;
                }
            }
            const double beat = 3.3 + bestT * 2.0, frac = beat - std::floor (beat);
            report (U ("Tremolo Sync: 再生中は曲の拍の位置に揺れを合わせる（山は拍の 1/4 の位置）"), std::abs (frac - 0.25) < 0.03,
                    juce::String (beat, 3));
        }

        // Auto-Pan: 左右が逆に動き、左右を合わせたパワーはほぼ一定
        setParamValue (fm, "tremoloMode", 1.0f);
        const auto ap = hold (1.6);
        const auto eL = envelope (ap.first), eR = envelope (ap.second);
        double corr = 0.0, mL = 0.0, mR = 0.0, pLo = 1e9, pHi = 0.0;
        for (size_t i = 0; i < eL.size(); ++i)
        {
            mL += eL[i];
            mR += eR[i];
        }
        mL /= (double) eL.size();
        mR /= (double) eR.size();
        double vL = 0.0, vR = 0.0;
        for (size_t i = 0; i < eL.size(); ++i)
        {
            corr += (eL[i] - mL) * (eR[i] - mR);
            vL += (eL[i] - mL) * (eL[i] - mL);
            vR += (eR[i] - mR) * (eR[i] - mR);
            const double pw = eL[i] * eL[i] + eR[i] * eR[i];
            pLo = std::min (pLo, pw);
            pHi = std::max (pHi, pw);
        }
        corr /= std::sqrt (vL * vR) + 1e-12;
        report (U ("Auto-Pan: 左右が逆に動き（相関 −1 近く）、合わせたパワーはほぼ一定"),
                corr < -0.9 && pHi / pLo < 1.1 && std::abs (wobbleHz (eL) - 4.0) < 0.3,
                juce::String (corr, 3) + " / " + juce::String (pHi / pLo, 3));

        // FX Off ならトレモロも止まる
        setParamValue (fm, "fxEnable", 0.0f);
        const auto off = hold (1.6);
        report (U ("FX Off ならトレモロも止まる（エフェクトなしと一致）"),
                maxAbsDiff (off.first, dry.first) == 0.0f && maxAbsDiff (off.second, dry.second) == 0.0f, "");
        setParamValue (fm, "fxEnable", 1.0f);

        // 保存・古いファイル・Init
        setParamValue (fm, "tremoloRate", 5.5f);
        const auto tf = outDir.getChildFile ("test_tremolo.hfm");
        VoiceFile::Info ti;
        ti.name = "Trem";
        fm.saveVoice (tf, ti, msg);
        fm.initVoice();
        report (U ("Init でトレモロは Off"), raw ("tremoloOn") == 0.0f, "");
        fm.loadVoice (tf, msg);
        report (U ("トレモロを音色に保存"),
                raw ("tremoloOn") == 1.0f && raw ("tremoloMode") == 1.0f && std::abs (raw ("tremoloRate") - 5.5f) < 0.01f
                    && std::abs (raw ("tremoloDepth") - 100.0f) < 0.01f, "");
        auto parsed = juce::JSON::parse (tf.loadFileAsString());
        for (auto* id : { "tremoloOn", "tremoloMode", "tremoloRate", "tremoloSync", "tremoloDepth", "tremoloShape" })
            parsed.getProperty ("params", {}).getDynamicObject()->removeProperty (id);
        const auto old = outDir.getChildFile ("test_tremolo_old.hfm");
        old.replaceWithText (juce::JSON::toString (parsed));
        fm.loadVoice (old, msg);
        report (U ("トレモロの値の無い古いファイルは Off、足りない値として知らせない"),
                raw ("tremoloOn") == 0.0f && ! msg.contains (U ("足りない")), msg);
        fm.initVoice();
        fm.clearHistory();
        renderNotes (fm, {}, 0.0, 0.3);
    }

    // 8f) リバーブ
    {
        // note を 50 ms 鳴らして離し、seconds 秒ぶんの左右を集める
        auto play = [&] (int note, double seconds)
        {
            // 前の残響を消す（FX を一度止めると、次に使うとき中身を空にする）
            const float fxWas = raw ("fxEnable");
            setParamValue (fm, "fxEnable", 0.0f);
            renderNotes (fm, {}, 0.0, 0.1);
            setParamValue (fm, "fxEnable", fxWas);
            std::vector<float> L, R;
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            const int blocks = (int) (seconds * kSr / kBlock), offBlock = (int) (0.05 * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
                if (b == offBlock)
                    midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i)
                {
                    L.push_back (buf.getSample (0, i));
                    R.push_back (buf.getSample (1, i));
                }
            }
            return std::pair<std::vector<float>, std::vector<float>> { L, R };
        };
        auto rms = [&] (const std::vector<float>& x, double from, double to)
        {
            const auto a = (size_t) (from * kSr), b = std::min (x.size(), (size_t) (to * kSr));
            double e = 0.0;
            for (size_t i = a; i < b; ++i)
                e += (double) x[i] * x[i];
            return b > a ? std::sqrt (e / (double) (b - a)) : 0.0;
        };
        // −5 dB から −35 dB まで減る時間の 2 倍（= −60 dB までの時間）。
        //   単音の残響は揺らぎが大きいので、後ろから積み上げたエネルギー（Schroeder の方法）で測る
        auto rt60 = [&] (const std::vector<float>& x)
        {
            std::vector<double> edc (x.size() + 1, 0.0);
            for (size_t i = x.size(); i-- > 0;)
                edc[i] = edc[i + 1] + (double) x[i] * x[i];
            size_t peak = 0;  // 残響が立ち上がりきったところ（短い区間の大きさが最大のところ）から
            double best = -1.0;
            for (size_t i = 0; i + 960 < x.size(); i += 480)
                if (const double e = edc[i] - edc[i + 960]; e > best)
                {
                    best = e;
                    peak = i;
                }
            const double ref = edc[peak];
            double t5 = -1.0, t35 = -1.0;
            for (size_t i = peak; i < x.size() && ref > 0.0; ++i)
            {
                const double db = 10.0 * std::log10 (edc[i] / ref + 1.0e-30);
                if (t5 < 0.0 && db < -5.0)
                    t5 = (double) i / kSr;
                if (t35 < 0.0 && db < -35.0)
                {
                    t35 = (double) i / kSr;
                    break;
                }
            }
            return (t5 >= 0.0 && t35 > t5) ? 2.0 * (t35 - t5) : -1.0;
        };
        auto maxAbsDiff = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            float d = 0.0f;
            for (size_t i = 0; i < std::min (a.size(), b.size()); ++i)
                d = std::max (d, std::abs (a[i] - b[i]));
            return d;
        };
        auto hasNan = [] (const std::vector<float>& x)
        {
            return std::any_of (x.begin(), x.end(), [] (float v) { return ! std::isfinite (v); });
        };

        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "fxEnable", 1.0f);
        const auto dry = play (69, 2.0);

        // Decay: 1 s と 5 s（Mix 100%、高音・低音は削らない）
        setParamValue (fm, "reverbOn", 1.0f);
        setParamValue (fm, "reverbMix", 100.0f);
        setParamValue (fm, "reverbDamping", 20000.0f);
        setParamValue (fm, "reverbLowCut", 20.0f);
        setParamValue (fm, "reverbPreDelay", 0.0f);
        setParamValue (fm, "reverbDecay", 1.0f);
        const auto r1 = play (69, 2.5);
        setParamValue (fm, "reverbDecay", 5.0f);
        const auto r5 = play (69, 9.0);  // 後ろから積み上げるので、−60 dB を過ぎるまで鳴らす
        const double rt1 = rt60 (r1.first), rt5 = rt60 (r5.first);
        report (U ("Reverb Decay: −60 dB までの時間が設定の ±20%（1 s と 5 s）"),
                std::abs (rt1 - 1.0) < 0.2 && std::abs (rt5 - 5.0) < 1.0, juce::String (rt1, 2) + " s / " + juce::String (rt5, 2) + " s");
        const double dryPeak = rms (dry.first, 0.0, 0.05), wetPeak = rms (r5.first, 0.05, 0.3);
        report (U ("Reverb の残響の大きさ（Mix 100%、Decay 5 s、元の音との比）"), wetPeak > dryPeak * 0.1 && wetPeak < dryPeak * 2.0,
                juce::String (juce::Decibels::gainToDecibels (wetPeak / dryPeak), 1) + " dB");

        // Size: 反射の間隔が変わる（音が変わり、Decay はそのまま）
        setParamValue (fm, "reverbDecay", 1.0f);
        setParamValue (fm, "reverbSize", 0.0f);
        const auto rs0 = play (69, 2.0);
        setParamValue (fm, "reverbSize", 100.0f);
        const auto rs1 = play (69, 2.0);
        setParamValue (fm, "reverbSize", 50.0f);
        report (U ("Reverb Size: 音は変わり、Decay は保たれる"),
                maxAbsDiff (rs0.first, rs1.first) > 0.01f && std::abs (rt60 (rs0.first) - 1.0) < 0.25 && std::abs (rt60 (rs1.first) - 1.0) < 0.25,
                juce::String (rt60 (rs0.first), 2) + " / " + juce::String (rt60 (rs1.first), 2));

        // Pre-Delay 100 ms: その前には残響が出ない
        setParamValue (fm, "reverbPreDelay", 100.0f);
        const auto rp = play (69, 1.0);
        // 頭の 20 ms は On のフェード中で元の音が少し混ざるので、30 ms から見る
        report (U ("Reverb Pre-Delay 100 ms: 残響はその後に始まる"), rms (rp.first, 0.03, 0.095) < rms (rp.first, 0.1, 0.5) * 0.01,
                juce::String (rms (rp.first, 0.03, 0.095), 6) + " / " + juce::String (rms (rp.first, 0.1, 0.5), 4));
        setParamValue (fm, "reverbPreDelay", 0.0f);

        // Damping 1500 Hz: 高い音（C7）の残響は大きく減り、低い音（A3）はあまり減らない
        auto tailDrop = [&] (int note)
        {
            setParamValue (fm, "reverbDamping", 20000.0f);
            const double open = rms (play (note, 1.2).first, 0.3, 1.0);
            setParamValue (fm, "reverbDamping", 1500.0f);
            const double damped = rms (play (note, 1.2).first, 0.3, 1.0);
            setParamValue (fm, "reverbDamping", 20000.0f);
            return juce::Decibels::gainToDecibels (damped / open);
        };
        const double dropHigh = tailDrop (96), dropLow = tailDrop (57);
        report (U ("Reverb Damping: 下げると高い音の残響が減る（低い音はあまり減らない）"), dropHigh < -10.0 && dropLow > -6.0,
                juce::String (dropHigh, 1) + " dB / " + juce::String (dropLow, 1) + " dB");

        // Low Cut: 上げると低い音の残響が減る（C2 のサイン波）
        const auto lowOpen = play (36, 1.5);
        setParamValue (fm, "reverbLowCut", 1000.0f);
        const auto lowCut = play (36, 1.5);
        const double l0 = rms (lowOpen.first, 0.2, 1.0), l1 = rms (lowCut.first, 0.2, 1.0);
        report (U ("Reverb Low Cut: 上げると低い音の残響が減る（10 dB 以上）"), l1 < l0 * 0.316,
                juce::String (juce::Decibels::gainToDecibels (l1 / l0), 1) + " dB");
        setParamValue (fm, "reverbLowCut", 20.0f);

        // Width 0: 左右が同じ。100% では左右が違う
        const auto wide = play (69, 1.0);
        setParamValue (fm, "reverbWidth", 0.0f);
        const auto mono = play (69, 1.0);
        setParamValue (fm, "reverbWidth", 100.0f);
        report (U ("Reverb Width: 0% で左右が同じ、100% で左右が違う"),
                maxAbsDiff (mono.first, mono.second) == 0.0f && maxAbsDiff (wide.first, wide.second) > 0.01f,
                juce::String (maxAbsDiff (wide.first, wide.second), 4));

        // Mix 0: 元の音のまま
        setParamValue (fm, "reverbMix", 0.0f);
        const auto m0 = play (69, 2.0);
        report (U ("Reverb Mix 0: 元の音のまま"), maxAbsDiff (m0.first, dry.first) < 1.0e-5f, juce::String (maxAbsDiff (m0.first, dry.first)));
        setParamValue (fm, "reverbMix", 100.0f);

        // 安定性: Decay 20 s、Size 100% で 30 秒
        setParamValue (fm, "reverbDecay", 20.0f);
        setParamValue (fm, "reverbSize", 100.0f);
        const auto longTail = play (69, 30.0);
        const double peakLong = rms (longTail.first, 0.05, 0.5), lateLong = rms (longTail.first, 29.0, 30.0);
        report (U ("Reverb の安定性: Decay 20 s で 30 秒鳴らしても発散せず、NaN も出ない"),
                ! hasNan (longTail.first) && ! hasNan (longTail.second) && lateLong < peakLong * 0.1,
                juce::String (juce::Decibels::gainToDecibels (lateLong / peakLong), 1) + " dB");
        report (U ("DAW に知らせる余韻の長さに Reverb を含む"), fm.getTailLengthSeconds() >= 20.0, juce::String (fm.getTailLengthSeconds(), 2));

        // FX Off: 素通し
        setParamValue (fm, "fxEnable", 0.0f);
        const auto off = play (69, 2.0);
        report (U ("FX Off ならリバーブも止まる（エフェクトなしと一致）"),
                maxAbsDiff (off.first, dry.first) == 0.0f && maxAbsDiff (off.second, dry.second) == 0.0f, "");
        setParamValue (fm, "fxEnable", 1.0f);

        // 保存・古いファイル・Init
        setParamValue (fm, "reverbDecay", 3.3f);
        const auto rf = outDir.getChildFile ("test_reverb.hfm");
        VoiceFile::Info ri;
        ri.name = "Rev";
        fm.saveVoice (rf, ri, msg);
        fm.initVoice();
        report (U ("Init でリバーブは Off"), raw ("reverbOn") == 0.0f, "");
        fm.loadVoice (rf, msg);
        report (U ("リバーブを音色に保存"),
                raw ("reverbOn") == 1.0f && std::abs (raw ("reverbDecay") - 3.3f) < 0.01f && std::abs (raw ("reverbSize") - 100.0f) < 0.01f, "");
        auto parsed = juce::JSON::parse (rf.loadFileAsString());
        for (auto* id : { "reverbOn", "reverbPreDelay", "reverbSize", "reverbDecay", "reverbDamping", "reverbLowCut", "reverbWidth", "reverbMix" })
            parsed.getProperty ("params", {}).getDynamicObject()->removeProperty (id);
        const auto old = outDir.getChildFile ("test_reverb_old.hfm");
        old.replaceWithText (juce::JSON::toString (parsed));
        fm.loadVoice (old, msg);
        report (U ("リバーブの値の無い古いファイルは Off、足りない値として知らせない"),
                raw ("reverbOn") == 0.0f && ! msg.contains (U ("足りない")), msg);
        fm.initVoice();
        fm.clearHistory();
        renderNotes (fm, {}, 0.0, 0.3);
    }

    // 8g) 画面の拡大縮小
    {
        auto& ts = DiapasonEditor::testScale();
        const auto kbWas = fm.miniKeyboardShown.load(), scopeWas = fm.miniScopeShown.load();
        fm.miniKeyboardShown = true;
        fm.miniScopeShown = true;
        // 75% と 150% の画像（Effects ページ）
        ts = 0.75f;
        snapshot (fm, outDir, "voice_scale75", 5);
        ts = 1.5f;
        snapshot (fm, outDir, "voice_scale150", 5);

        auto withEditor = [&] (std::function<void (DiapasonEditor&)> f)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
            if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
                f (*e);
            fm.editorBeingDeleted (ed.get());
        };
        withEditor ([&] (DiapasonEditor& e)
        {
            const int w1 = e.getWidth(), h1 = e.getHeight();
            const auto base1 = e.getContent().getHeight();
            e.setMiniKeyboardShown (false);
            const int w2 = e.getWidth(), h2 = e.getHeight();
            const auto base2 = e.getContent().getHeight();
            report (U ("150%: 幅 1800、高さは中身の 1.5 倍。Mini Keyboard を隠すと縦だけ縮み、拡大率はそのまま"),
                    w1 == 1800 && h1 == juce::roundToInt (base1 * 1.5f) && w2 == 1800 && h2 == juce::roundToInt (base2 * 1.5f) && h2 < h1
                        && std::abs (e.getUiScale() - 1.5f) < 0.001f,
                    juce::String (w1) + "x" + juce::String (h1) + " -> " + juce::String (w2) + "x" + juce::String (h2));
            e.setMiniKeyboardShown (true);

            // 150% でも、画面の位置と部品が正しく対応する（鍵盤の真ん中を指すと鍵盤に当たる）
            auto& kb = e.getKeyboard();
            e.setVisible (true);  // DAW の窓に載ったとき（見えていないと当たり判定をしない）
            const auto centre = e.getLocalPoint (&kb, kb.getLocalBounds().getCentre());
            auto* hit = e.getComponentAt (centre);
            report (U ("150%: 拡大した画面の位置が部品に正しく対応する"),
                    hit != nullptr && (hit == &kb || kb.isParentOf (hit)) && std::abs (centre.x - kb.getBounds().getCentreX() * 1.5f) < 2.0f,
                    juce::String (centre.x) + "," + juce::String (centre.y) + " "
                        + (hit == nullptr ? juce::String ("null") : juce::String (typeid (*hit).name())));

            e.setUiScale (5.0f);
            const float hi = e.getUiScale();
            e.setUiScale (0.1f);
            const float lo = e.getUiScale();
            report (U ("拡大率は 60〜200% に収める"), std::abs (hi - 2.0f) < 0.001f && std::abs (lo - 0.6f) < 0.001f,
                    juce::String (hi) + " / " + juce::String (lo));

            // 角のドラッグ（DAW が大きさを変える）: 幅から拡大率を決める
            e.setSize (1500, juce::roundToInt (e.getContent().getHeight() * 1.25f));
            report (U ("大きさを変えると、幅から拡大率が決まる（1500 → 125%）"), std::abs (e.getUiScale() - 1.25f) < 0.001f
                        && std::abs (fm.uiScale.load() - 1.25f) < 0.001f,
                    juce::String (e.getUiScale()));
            e.setPage (5);
        });
        report (U ("画面を作り直しても、見ていたページのまま"), fm.editorPage.load() == 5, juce::String (fm.editorPage.load()));

        // プロジェクト（状態）に保存
        ts = 0.0f;  // ここからは本来の順（プロジェクト → settings.json）で決める
        const auto settingsBefore = AppSettings::fileOverride();
        AppSettings::fileOverride() = outDir.getChildFile ("test_scale_settings.json");
        AppSettings::fileOverride().deleteFile();
        juce::MemoryBlock scaleState;
        fm.getStateInformation (scaleState);
        fm.uiScale = 0.9f;
        fm.setStateInformation (scaleState.getData(), (int) scaleState.getSize());
        float reopened = 0.0f;
        withEditor ([&] (DiapasonEditor& e) { reopened = e.getUiScale(); });
        report (U ("拡大率はプロジェクトに保存され、開き直すと戻る"), std::abs (reopened - 1.25f) < 0.001f, juce::String (reopened));

        // 新しく立ち上げたとき（プロジェクトに拡大率がない）は settings.json の拡大率
        AppSettings::setValue ("uiScale", 1.5);
        fm.uiScale = 0.0f;
        float fresh = 0.0f;
        withEditor ([&] (DiapasonEditor& e) { fresh = e.getUiScale(); });
        report (U ("新しく立ち上げると settings.json の拡大率で開く"), std::abs (fresh - 1.5f) < 0.001f, juce::String (fresh));

        // 変えた拡大率は settings.json に覚える（落ち着いてから。画面を閉じるときにも）
        withEditor ([&] (DiapasonEditor& e) { e.setUiScale (0.75f); });
        const auto written = AppSettings::read().getProperty ("uiScale", {});
        report (U ("変えた拡大率を settings.json に覚える"), std::abs ((double) written - 0.75) < 0.001, written.toString());

        AppSettings::fileOverride() = settingsBefore;
        ts = 1.0f;
        fm.uiScale = 0.0f;
        fm.editorPage = 0;
        fm.miniKeyboardShown = kbWas;
        fm.miniScopeShown = scopeWas;
    }

    // 8h) LFO / Pitch EG ページのピッチ EG の図（クリックで拡大パネル）
    {
        fm.initVoice();
        auto viewImage = [&]
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
            juce::Image img;
            if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
            {
                e->setPage (2);
                auto& v = e->getPitchEnvView();
                img = v.createComponentSnapshot (v.getLocalBounds());
            }
            fm.editorBeingDeleted (ed.get());
            return img;
        };
        auto differs = [] (const juce::Image& a, const juce::Image& b)
        {
            if (a.getBounds() != b.getBounds())
                return true;
            for (int y = 0; y < a.getHeight(); ++y)
                for (int x = 0; x < a.getWidth(); ++x)
                    if (a.getPixelAt (x, y) != b.getPixelAt (x, y))
                        return true;
            return false;
        };
        const auto flat = viewImage();
        setParamValue (fm, "peg_l1", 99.0f);
        setParamValue (fm, "peg_r1", 40.0f);
        const auto bent = viewImage();
        report (U ("LFO / Pitch EG ページにピッチ EG の図が出て、つまみを変えると図も変わる"),
                flat.isValid() && flat.getWidth() > 200 && flat.getHeight() > 40 && differs (flat, bent),
                juce::String (flat.getWidth()) + "x" + juce::String (flat.getHeight()));

        std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
        if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
        {
            e->setPage (2);
            auto& v = e->getPitchEnvView();
            bool clear = v.isVisible();  // つまみと重ならない
            for (auto* c : e->getContent().getChildren())
                if (dynamic_cast<Knob*> (c) != nullptr && c->isVisible() && c->getBounds().intersects (v.getBounds()))
                    clear = false;
            report (U ("ピッチ EG の図はつまみと重ならない"), clear, v.getBounds().toString());

            v.onClick();
            const bool opened = e->getEgZoom().isVisible() && e->getEgZoom().getTarget() == EGZoomPanel::kPitch;
            e->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            report (U ("図をクリックすると拡大パネルが PITCH で開き、Esc で閉じると LFO ページのまま"),
                    opened && ! e->getEgZoom().isVisible() && fm.editorPage.load() == 2, "");

            v.onClick();
            e->setPage (5);
            const bool closedOnOther = ! e->getEgZoom().isVisible();
            e->setPage (2);
            v.onClick();
            e->setPage (0);
            report (U ("ほかのページ（Effects・Main）に移ると拡大パネルは閉じる"), closedOnOther && ! e->getEgZoom().isVisible(), "");
            e->openEgZoom (0);  // Main から開いたものは Main のまま
            e->setPage (0);
            report (U ("Main から開いた拡大パネルは Main ではそのまま"), e->getEgZoom().isVisible(), "");
        }
        fm.editorBeingDeleted (ed.get());
        ed.reset();
        snapshot (fm, outDir, "voice_pitchview", 2);
        snapshot (fm, outDir, "voice_pitchzoom", 2, EGZoomPanel::kPitch);
        fm.editorPage = 0;
        fm.initVoice();
        fm.clearHistory();
    }

    // 8i) Keyboard / Osc ページのキーボードスケーリングの図
    {
        using KS = KeyScalingView;
        KS::Settings flat;
        bool isFlat = true;
        for (int n = KS::kLowNote; n <= KS::kHighNote; ++n)
            isFlat = isFlat && KS::levelDb (flat, n) == 0.0f;
        KS::Settings left = flat;
        left.leftDepth = 99;
        left.leftCurve = 0;  // -LIN
        const bool lowerQuieter = KS::levelDb (left, 36) < KS::levelDb (left, 48) && KS::levelDb (left, 48) < KS::levelDb (left, 56)
                               && KS::levelDb (left, 84) == 0.0f;
        report (U ("スケーリングの図: Depth 0 は平ら、Left -LIN 99 はブレークポイントより低い鍵ほど小さい"), isFlat && lowerQuieter,
                juce::String (KS::levelDb (left, 36), 1) + " / " + juce::String (KS::levelDb (left, 48), 1) + " / " + juce::String (KS::levelDb (left, 56), 1));
        KS::Settings up = flat;
        up.rightDepth = 99;
        up.rightCurve = 2;  // +EXP
        report (U ("スケーリングの図: Level 99 で +EXP の側は上限で頭打ち（0 dB）"), KS::levelDb (up, 100) == 0.0f, "");
        report (U ("Break Point の線は DX7 の表記の位置（39 → C3、つまみの表示と同じ）"),
                KS::breakPointNote (39) == 60 && KS::noteName (KS::breakPointNote (39)) == "C3" && KS::breakPointNote (0) == 21,
                KS::noteName (KS::breakPointNote (39)));

        // 図の大きさの差が、実際の音の大きさの差と合う（OP1 のサイン波だけ、C2 と C5）
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "op1_osc", 1.0f);
        setParamValue (fm, "feedback", 0.0f);
        for (const char* off : { "op2_on", "op3_on", "op4_on", "op5_on", "op6_on" })
            setParamValue (fm, off, 0.0f);
        setParamValue (fm, "op1_leftDepth", 99.0f);
        setParamValue (fm, "op1_leftCurve", 0.0f);
        auto noteRms = [&] (int note)
        {
            renderNotes (fm, {}, 0.0, 0.2);
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            double e = 0.0;
            int count = 0;
            const int blocks = (int) (0.6 * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
                if (b == blocks - 1)
                    midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                if (b > blocks / 2 && b < blocks - 1)
                    for (int i = 0; i < kBlock; ++i)
                    {
                        e += (double) buf.getSample (0, i) * buf.getSample (0, i);
                        ++count;
                    }
            }
            return std::sqrt (e / juce::jmax (1, count));
        };
        const double measured = juce::Decibels::gainToDecibels (noteRms (36) / noteRms (72));
        const double drawn = KS::levelDb (left, 36) - KS::levelDb (left, 72);
        report (U ("図の大きさの差が実際の音と合う（C2 と C5、±1 dB）"), std::abs (measured - drawn) < 1.0,
                juce::String (drawn, 1) + " dB / " + juce::String (measured, 1) + " dB");

        std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
        if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
        {
            e->setPage (1);
            auto& v = e->getKeyScaleView (0);
            bool clear = v.isVisible() && v.getWidth() > 200;
            for (int op = 0; op < 6; ++op)
                for (auto* c : e->getContent().getChildren())
                    if (dynamic_cast<Knob*> (c) != nullptr && c->isVisible() && c->getBounds().intersects (e->getKeyScaleView (op).getBounds()))
                        clear = false;
            report (U ("スケーリングの図は Keyboard / Osc ページに出て、つまみと重ならない"),
                    clear && v.getSettings().leftDepth == 99 && ! e->getKeyScaleView (1).isVisible() == false, v.getBounds().toString());
            e->setPage (0);
            report (U ("スケーリングの図はほかのページでは隠れる"), ! v.isVisible(), "");
        }
        fm.editorBeingDeleted (ed.get());
        ed.reset();
        // 画像用: いくつかのオペレーターに違う形を付ける
        fm.initVoice();
        setParamValue (fm, "op1_leftDepth", 60.0f);
        setParamValue (fm, "op1_rightDepth", 40.0f);
        setParamValue (fm, "op1_rightCurve", 1.0f);
        setParamValue (fm, "op2_level", 80.0f);
        setParamValue (fm, "op2_breakPoint", 50.0f);
        setParamValue (fm, "op2_rightDepth", 99.0f);
        setParamValue (fm, "op2_rightCurve", 2.0f);
        setParamValue (fm, "op2_rateScale", 5.0f);
        setParamValue (fm, "op3_leftDepth", 99.0f);
        setParamValue (fm, "op3_leftCurve", 1.0f);
        snapshot (fm, outDir, "voice_keyscale", 1);
        fm.editorPage = 0;
        fm.initVoice();
        fm.clearHistory();
    }

    // 8j) LFO / Pitch EG ページの LFO の図
    {
        LfoView::Settings ls;
        ls.speed = 35;
        ls.delay = 60;
        ls.wave = DX7Lfo::sine;
        const double hz = DX7Mod::lfoHz (ls.speed), span = LfoView::spanSeconds (ls);
        const auto [t1, t2] = LfoView::delayTimes (ls.delay);
        const auto vals = LfoView::simulate (ls, span);
        int cycles = 0;
        for (size_t i = 1; i < vals.size(); ++i)
            if (vals[i - 1] < 0.5f && vals[i] >= 0.5f)
                ++cycles;
        report (U ("LFO の図の周期が Speed の周波数と合う（周期の数 ±1）"), std::abs ((double) cycles - span * hz) <= 1.0,
                juce::String (cycles) + U (" 周期 / ") + juce::String (span * hz, 2) + " (" + juce::String (hz, 2) + " Hz, " + juce::String (span, 2) + " s)");
        report (U ("LFO の図の時間は Delay の後に 2 周期以上入る"), span >= t2 + 2.0 / hz - 1.0e-6, juce::String (t2, 2) + " s / " + juce::String (span, 2) + " s");

        // 実際の音: PMD 99・Pitch Sens 7 で A4 を鳴らし、音程の揺れ始めを測る
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "lfoSpeed", (float) ls.speed);
        setParamValue (fm, "lfoDelay", (float) ls.delay);
        setParamValue (fm, "lfoWave", (float) DX7Lfo::triangle);
        setParamValue (fm, "lfoPmd", 99.0f);
        setParamValue (fm, "pms", 7.0f);
        std::vector<float> x;
        {
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            const int blocks = (int) ((t2 + 0.6) * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) 100), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i)
                    x.push_back (buf.getSample (0, i));
            }
            midi.clear();
            midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            buf.clear();
            fm.processBlock (buf, midi);
        }
        // 上向きに 0 を横切る間隔から音程のずれ（比）を出す
        double prev = -1.0, maxBefore = 0.0, firstMove = -1.0, maxAfter = 0.0;
        for (size_t i = 1; i < x.size(); ++i)
            if (x[i - 1] < 0.0f && x[i] >= 0.0f)
            {
                const double t = ((double) i - 1.0 + x[i - 1] / (x[i - 1] - x[i])) / kSr;
                if (prev > 0.02)
                {
                    const double dev = std::abs (1.0 / (t - prev) / 440.0 - 1.0);
                    if (t < t1 - 0.02)
                        maxBefore = std::max (maxBefore, dev);
                    if (firstMove < 0.0 && dev > 0.01)
                        firstMove = t;
                    if (t > t2)
                        maxAfter = std::max (maxAfter, dev);
                }
                prev = t;
            }
        report (U ("LFO Delay: 図の揺れ始めの前は音程が揺れず、図の Delay の間に揺れ始める"),
                maxBefore < 0.003 && firstMove >= t1 - 0.02 && firstMove <= t2 && maxAfter > 0.05,
                U ("図 ") + juce::String (t1, 2) + "〜" + juce::String (t2, 2) + U (" s / 音 ") + juce::String (firstMove, 3) + U (" s（前のずれ ")
                    + juce::String (maxBefore * 100.0, 2) + U ("%、後 ") + juce::String (maxAfter * 100.0, 1) + "%）");

        fm.initVoice();
        std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
        if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
        {
            e->setPage (2);
            auto& v = e->getLfoView();
            bool clear = v.isVisible() && v.getWidth() > 200 && v.getHeight() > 40;
            for (auto* c : e->getContent().getChildren())
                if (dynamic_cast<Knob*> (c) != nullptr && c->isVisible() && c->getBounds().intersects (v.getBounds()))
                    clear = false;
            const auto& pv = e->getPitchEnvView();
            const bool noOverlap = ! v.getBounds().intersects (pv.getBounds());
            const bool aligned = v.getX() == pv.getX() && v.getWidth() == pv.getWidth();
            report (U ("LFO の図は LFO / Pitch EG ページに出て、つまみやピッチ EG の図と重ならず、横の位置と幅がピッチ EG の図とそろう"),
                    clear && noOverlap && aligned, v.getBounds().toString() + " / " + pv.getBounds().toString());
            const bool dimAtInit = ! v.getSettings().active;
            setParamValue (fm, "lfoPmd", 10.0f);
            e->refreshForTest();
            const bool activeByPmd = v.getSettings().active;
            setParamValue (fm, "lfoPmd", 0.0f);
            setParamValue (fm, "lfoAmd", 20.0f);
            e->refreshForTest();
            report (U ("PMD・AMD がどちらも 0 なら図を薄く、どちらかがあると濃く"),
                    dimAtInit && activeByPmd && v.getSettings().active, "");
            e->setPage (0);
            report (U ("LFO の図はほかのページでは隠れる"), ! v.isVisible(), "");
        }
        fm.editorBeingDeleted (ed.get());
        ed.reset();
        fm.initVoice();
        setParamValue (fm, "lfoWave", (float) DX7Lfo::sine);
        setParamValue (fm, "lfoDelay", 50.0f);
        setParamValue (fm, "lfoPmd", 30.0f);
        setParamValue (fm, "peg_l1", 70.0f);
        setParamValue (fm, "peg_r1", 60.0f);
        snapshot (fm, outDir, "voice_lfo", 2);
        fm.editorPage = 0;
        fm.initVoice();
        fm.clearHistory();
    }

    // 8k) Main ページのオシレーターの波形の図と、Main / EG / Key Scaling のページ分け
    {
        using OW = OscWaveView;
        // 実際の音（OP1 だけ、Analog、A4）の 1 周期と図の形を比べる。位相と大きさは合わせてから
        auto measure = [&] (float shapeV, float driveV, bool dig = false)
        {
            fm.initVoice();
            setParamValue (fm, "drift", 0.0f);
            setParamValue (fm, "feedback", 0.0f);
            setParamValue (fm, "op1_osc", dig ? 1.0f : 0.0f);
            setParamValue (fm, "op1_shape", shapeV);
            setParamValue (fm, "op1_drive", driveV);
            for (const char* off : { "op2_on", "op3_on", "op4_on", "op5_on", "op6_on" })
                setParamValue (fm, off, 0.0f);
            renderNotes (fm, {}, 0.0, 0.2);
            std::vector<float> x;
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            const int blocks = (int) (0.5 * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) 100), 0);
                if (b == blocks - 1)
                    midi.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i)
                    x.push_back (buf.getSample (0, i));
            }
            renderNotes (fm, {}, 0.0, 0.3);
            // 0.3 s から 1 周期ぶん（440 Hz、48 kHz）を、位相を 1/2000 ずつずらして最小二乗で合わせる
            OW::Settings st;
            st.shape = shapeV;
            st.drive = driveV;
            st.digital = dig;
            const int start = (int) (0.3 * kSr), len = (int) std::ceil (kSr / 440.0) * 3;
            double best = 1.0e9;
            for (int k = 0; k < 2000; ++k)
            {
                const double ph = k / 2000.0;
                double xy = 0.0, yy = 0.0;
                std::vector<double> m ((size_t) len);
                for (int i = 0; i < len; ++i)
                {
                    double q = ph + i * 440.0 / kSr;
                    q -= std::floor (q);
                    m[(size_t) i] = OW::valueAt (st, q);
                    xy += m[(size_t) i] * x[(size_t) (start + i)];
                    yy += m[(size_t) i] * m[(size_t) i];
                }
                const double a = xy / yy;
                double err = 0.0, peak = 0.0;
                for (int i = 0; i < len; ++i)
                {
                    err = std::max (err, std::abs (x[(size_t) (start + i)] - a * m[(size_t) i]));
                    peak = std::max (peak, std::abs ((double) x[(size_t) (start + i)]));
                }
                best = std::min (best, peak > 0.0 ? err / peak : 1.0e9);
            }
            return best;
        };
        juce::String detail;
        bool allMatch = true;
        for (const auto [sh, dr] : { std::pair<float, float> { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 0.0f, 1.0f }, { 0.5f, 0.6f }, { 1.6f, 0.0f }, { 1.5f, 0.4f } })
        {
            const double e = measure (sh, dr);
            allMatch = allMatch && e < 0.02;
            detail << "S" << sh << "/D" << dr << ": " << juce::String (e * 100.0, 2) << "%  ";
        }
        report (U ("波形の図の形が実際の音（Analog）の 1 周期と合う（ずれ 2% 未満）"), allMatch, detail);
        {
            juce::String dd;
            bool dm = true;
            for (float sh : { 0.0f, 0.5f, 1.0f, 1.25f })  // Alt Abs（1.5）・Quarter（2）は傾きが急で、時間の小さなずれが大きく出るので外す
            {
                const double e = measure (sh, 0.0f, true);
                dm = dm && e < 0.02;
                dd << "S" << sh << ": " << juce::String (e * 100.0, 2) << "%  ";
            }
            report (U ("Digital の波形の図が実際の音の 1 周期と合う（ずれ 2% 未満）"), dm, dd);
        }

        OW::Settings sine, driven, digital;
        driven.drive = 1.0f;
        digital.digital = true;
        digital.drive = 1.0f;
        digital.shape = 1.0f;
        const auto hs = OW::harmonicsDb (sine), hd = OW::harmonicsDb (driven), hdig = OW::harmonicsDb (digital);
        report (U ("Drive を上げると倍音の棒が伸びる（第 3 倍音）、サイン波は倍音なし"),
                hd[2] > -20.0f && hs[2] <= OW::kFloorDb && hs[1] <= OW::kFloorDb,
                juce::String (hs[2], 1) + " -> " + juce::String (hd[2], 1) + " dB");
        juce::ignoreUnused (hdig);

        // Digital の Shape: Sine → Half → Alt → Alt Abs → Quarter（0.5 ずつ）。直流なし、実効値はサイン波と同じ、基音は元の高さ
        {
            bool keys = true, flat = true, fund = true;
            juce::String info;
            for (int k = 0; k <= 4; ++k)
            {
                const int N = 4096;
                double sum = 0.0, sq = 0.0, re1 = 0.0, im1 = 0.0, re2 = 0.0, im2 = 0.0;
                for (int i = 0; i < N; ++i)
                {
                    const double q = (double) i / N;
                    const double v = AnalogOperator::digitalWaveAt (q, (float) k * 0.5f);
                    keys = keys && std::abs (v - AnalogOperator::digitalBasic (k, q)) < 1.0e-6;
                    sum += v;
                    sq += v * v;
                    const double w = juce::MathConstants<double>::twoPi * q;
                    re1 += v * std::cos (w); im1 += v * std::sin (w);
                    re2 += v * std::cos (2.0 * w); im2 += v * std::sin (2.0 * w);
                }
                const double mean = sum / N, rms = std::sqrt (sq / N);
                const double h1 = std::sqrt (re1 * re1 + im1 * im1) * 2.0 / N, h2 = std::sqrt (re2 * re2 + im2 * im2) * 2.0 / N;
                flat = flat && std::abs (mean) < 1.0e-3 && std::abs (rms - std::sqrt (0.5)) < 1.0e-3;
                fund = fund && h1 > 0.1;  // 基音が消えない（1 オクターブ上に飛ばない）
                info << OpParam::digitalShapeNames()[k] << " " << juce::String (h1, 2) << "/" << juce::String (h2, 2) << "  ";
            }
            double jump = 0.0;
            for (float sh : { 0.5f, 1.0f, 1.5f })
                for (int i = 0; i < 1000; ++i)
                    jump = std::max (jump, (double) std::abs (AnalogOperator::digitalWaveAt (i / 1000.0, sh) - AnalogOperator::digitalWaveAt (i / 1000.0, sh + 1.0e-4f)));
            report (U ("Digital の Shape: 5 つの波形が定義どおり、直流なし、実効値はサイン波と同じ、基音が残る、波形の切り替わりでつながる"),
                    keys && flat && fund && jump < 0.001, info + U ("基音/第 2 倍音"));
        }

        // 表示と、文字からの読み取り
        report (U ("Digital の Shape と FB の表示: Sine / Half 50% / Half / Quarter 50% / Quarter、FB は 0〜7"),
                OpParam::digitalShapeText (0.0f) == "Sine" && OpParam::digitalShapeText (0.25f) == "Half 50%" && OpParam::digitalShapeText (0.5f) == "Half"
                    && OpParam::digitalShapeText (1.75f) == "Quarter 50%" && OpParam::digitalShapeText (2.0f) == "Quarter"
                    && std::abs (OpParam::digitalShapeFromText ("Alt Abs 50%") - 1.25f) < 1.0e-6f && std::abs (OpParam::digitalShapeFromText ("Alt 20%") - 0.6f) < 1.0e-6f
                    && OpParam::digitalShapeFromText ("half") == 0.5f && OpParam::digitalFbText (1.0f) == "7.0"
                    && std::abs (OpParam::digitalFbFromText ("3.5") - 0.5f) < 1.0e-6f,
                OpParam::digitalShapeText (0.6f) + " / " + OpParam::digitalShapeText (1.25f) + " / FB " + OpParam::digitalFbText (0.3f));

        // オペレーターの FB 1.0（7）は、全体の Feedback 7 と同じ音（アルゴリズム 5 のフィードバックは OP6 → OP6）
        {
            auto renderFb = [&] (int globalFb, float opFb)
            {
                fm.initVoice();
                setParamValue (fm, "algorithm", 5.0f);
                setParamValue (fm, "drift", 0.0f);
                for (int op = 1; op <= 6; ++op)
                {
                    setParamValue (fm, ("op" + juce::String (op) + "_osc").toRawUTF8(), 1.0f);
                    setParamValue (fm, ("op" + juce::String (op) + "_level").toRawUTF8(), op % 2 == 1 ? 90.0f : 80.0f);
                }
                setParamValue (fm, "feedback", (float) globalFb);
                setParamValue (fm, "op6_drive", opFb);
                renderNotes (fm, {}, 0.0, 0.2);
                return renderNotes (fm, { 48, 60, 67 }, 0.4, 0.2);
            };
            const auto viaGlobal = renderFb (7, 0.0f), viaOp = renderFb (0, 1.0f), none = renderFb (0, 0.0f), both = renderFb (7, 1.0f);
            double diff = 0.0, diffNone = 0.0, diffBoth = 0.0;
            for (int i = 0; i < viaGlobal.getNumSamples(); ++i)
            {
                diff = std::max (diff, (double) std::abs (viaGlobal.getSample (0, i) - viaOp.getSample (0, i)));
                diffNone = std::max (diffNone, (double) std::abs (viaGlobal.getSample (0, i) - none.getSample (0, i)));
                diffBoth = std::max (diffBoth, (double) std::abs (viaGlobal.getSample (0, i) - both.getSample (0, i)));
            }
            report (U ("オペレーターの FB 7 は全体の Feedback 7 と同じ音、両方なら足し合わせて変わる"), diff == 0.0 && diffNone > 0.01 && diffBoth > 0.01,
                    U ("差 ") + juce::String (diff, 6) + U (" / FB なしとの差 ") + juce::String (diffNone, 3) + U (" / 両方との差 ") + juce::String (diffBoth, 3));
        }

        // 図: FB を上げると倍音が増える（Level 99）。Level を下げると効きが弱い
        {
            OW::Settings f0, f5, f5low;
            f0.digital = f5.digital = f5low.digital = true;
            f5.drive = f5low.drive = 5.0f / 7.0f;
            f5low.level = 60;
            const auto a = OW::harmonicsDb (f0), b = OW::harmonicsDb (f5), c = OW::harmonicsDb (f5low);
            report (U ("図: FB を上げると倍音の棒が伸び、Level が低いと効きが弱い"), b[1] > a[1] + 20.0f && c[1] < b[1] - 6.0f,
                    U ("第 2 倍音 ") + juce::String (a[1], 1) + " -> " + juce::String (b[1], 1) + " (Level 60: " + juce::String (c[1], 1) + ") dB");
        }

        // 極端な設定でも壊れない: 全部 Digital、Shape Quarter、FB 最大、Level 99、全体の Feedback 7、高い音
        {
            fm.initVoice();
            setParamValue (fm, "algorithm", 1.0f);
            setParamValue (fm, "feedback", 7.0f);
            for (int op = 1; op <= 6; ++op)
            {
                setParamValue (fm, ("op" + juce::String (op) + "_osc").toRawUTF8(), 1.0f);
                setParamValue (fm, ("op" + juce::String (op) + "_shape").toRawUTF8(), 2.0f);
                setParamValue (fm, ("op" + juce::String (op) + "_drive").toRawUTF8(), 1.0f);
                setParamValue (fm, ("op" + juce::String (op) + "_level").toRawUTF8(), 99.0f);
            }
            const auto buf = renderNotes (fm, { 24, 60, 96, 108 }, 0.5, 0.3);
            bool finite = true;
            for (int ch = 0; ch < buf.getNumChannels(); ++ch)
                for (int i = 0; i < buf.getNumSamples(); ++i)
                    finite = finite && std::isfinite (buf.getSample (ch, i));
            const float pk = buf.getMagnitude (0, buf.getNumSamples());
            report (U ("Digital で Quarter・FB 最大・Feedback 7・高い音でも、値が壊れず大きくなりすぎない"), finite && pk > 0.01f && pk < 1.5f,
                    "peak " + juce::String (pk, 3));
        }
        {
            fm.initVoice();
            const float shapes[] = { 0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 0.0f };
            const float fbs[] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f };
            for (int op = 1; op <= 6; ++op)
            {
                setParamValue (fm, ("op" + juce::String (op) + "_osc").toRawUTF8(), op == 4 ? 0.0f : 1.0f);
                setParamValue (fm, ("op" + juce::String (op) + "_shape").toRawUTF8(), op == 4 ? 1.5f : shapes[op - 1]);
                setParamValue (fm, ("op" + juce::String (op) + "_drive").toRawUTF8(), fbs[op - 1]);
                setParamValue (fm, ("op" + juce::String (op) + "_level").toRawUTF8(), 99.0f);
            }
            snapshot (fm, outDir, "osc_digital", 0);
            fm.initVoice();
        }

        // Shape を のこぎり波（2）まで広げた
        {
            // 三角波（1）の前後でつながる
            double jump = 0.0;
            for (int i = 0; i < 1000; ++i)
            {
                const double q = i / 1000.0;
                jump = std::max (jump, (double) std::abs (AnalogOperator::waveAt (q, 1.0f, 0.0f) - AnalogOperator::waveAt (q, 1.0001f, 0.0f)));
            }
            const float z = AnalogOperator::waveAt (0.0, 2.0f, 0.0f), quarter = AnalogOperator::waveAt (0.25, 2.0f, 0.0f);
            OW::Settings saw;
            saw.shape = 2.0f;
            const auto hsaw = OW::harmonicsDb (saw);
            double worst = 0.0;
            for (int h = 2; h <= OW::kHarmonics; ++h)
                worst = std::max (worst, std::abs (hsaw[(size_t) h - 1] - juce::Decibels::gainToDecibels (1.0 / h)));
            OW::Settings tri;
            tri.shape = 1.0f;
            OW::Settings mid;
            mid.shape = 1.5f;
            const auto htri = OW::harmonicsDb (tri), hmid = OW::harmonicsDb (mid);
            report (U ("Shape: 1（三角波）の前後でつながり、2 はのこぎり波（p = 0 で 0 から上る、倍音はおよそ 1/n）、途中で偶数倍音が出てくる"),
                    jump < 0.001 && std::abs (z) < 1.0e-6f && std::abs (quarter - 0.5f) < 1.0e-6f && worst < 1.0
                        && htri[1] <= OW::kFloorDb && hmid[1] > -40.0f,
                    U ("つなぎ目 ") + juce::String (jump, 5) + U (" / 1/n からのずれ最大 ") + juce::String (worst, 2) + U (" dB / 第 2 倍音: Tri ")
                        + juce::String (htri[1], 1) + ", 1.5 " + juce::String (hmid[1], 1) + " dB");

            // 高い音での折り返し: 2090 Hz（48 kHz で 4800 点にちょうど 209 周期）の倍音でない成分の量を、緩めない場合と比べる
            auto aliasDb = [] (bool soften)
            {
                const int N = 4800, cycles = 209;
                const double sr = 48000.0, inc = cycles / (double) N;
                std::vector<double> x ((size_t) N);
                for (int i = 0; i < N; ++i)
                {
                    double q = 0.1 + i * inc;
                    q -= std::floor (q);
                    x[(size_t) i] = AnalogOperator::waveAt (q, 2.0f, 0.0f, soften ? inc : 0.0);
                }
                double total = 0.0;
                for (double v : x)
                    total += v * v;
                double harm = 0.0;
                for (int h = 0; h * cycles <= N / 2; ++h)
                {
                    double re = 0.0, im = 0.0;
                    for (int i = 0; i < N; ++i)
                    {
                        const double w = juce::MathConstants<double>::twoPi * h * cycles * i / N;
                        re += x[(size_t) i] * std::cos (w);
                        im += x[(size_t) i] * std::sin (w);
                    }
                    harm += (h == 0 || h * cycles * 2 == N ? 1.0 : 2.0) * (re * re + im * im) / N;
                }
                juce::ignoreUnused (sr);
                return juce::Decibels::gainToDecibels (std::sqrt (std::max (1.0e-20, total - harm) / total));
            };
            const double naive = aliasDb (false), soft = aliasDb (true);
            report (U ("のこぎり波の折り返し（2090 Hz）: 下りを緩めると減る"), soft < naive - 3.0,
                    U ("緩めない ") + juce::String (naive, 1) + U (" dB → 緩める ") + juce::String (soft, 1) + " dB");

            // 表示と、文字からの読み取り
            const bool text = OpParam::shapeText (0.0f) == "Sin" && OpParam::shapeText (1.0f) == "Tri" && OpParam::shapeText (2.0f) == "Saw"
                           && OpParam::shapeText (0.4f) == "Tri 40%" && OpParam::shapeText (1.25f) == "Saw 25%"
                           && OpParam::shapeFromText ("Saw") == 2.0f && std::abs (OpParam::shapeFromText ("Saw 25%") - 1.25f) < 1.0e-6f
                           && std::abs (OpParam::shapeFromText ("Tri 40%") - 0.4f) < 1.0e-6f && std::abs (OpParam::shapeFromText ("1.5") - 1.5f) < 1.0e-6f;
            auto* prm = fm.apvts.getParameter ("op1_shape");
            report (U ("Shape の表示: Sin / Tri 40% / Tri / Saw 25% / Saw、範囲は 0〜2、つまみの名前は Shape"),
                    text && prm != nullptr && prm->getName (32).endsWith ("Shape")
                        && std::abs (fm.apvts.getParameterRange ("op1_shape").end - 2.0f) < 1.0e-6f
                        && prm->getText (prm->convertTo0to1 (1.4f), 32) == "Saw 40%",
                    prm != nullptr ? prm->getName (32) + " / " + prm->getText (prm->convertTo0to1 (1.4f), 32) : juce::String());

            // FM と Drive を掛けても音が壊れない（のこぎり波のキャリアを、のこぎり波のモジュレーターで深く変調、高い音も）
            fm.initVoice();
            setParamValue (fm, "algorithm", 0.0f);
            for (int op = 1; op <= 6; ++op)
            {
                setParamValue (fm, ("op" + juce::String (op) + "_shape").toRawUTF8(), 2.0f);
                setParamValue (fm, ("op" + juce::String (op) + "_drive").toRawUTF8(), 0.7f);
                setParamValue (fm, ("op" + juce::String (op) + "_level").toRawUTF8(), 99.0f);
            }
            setParamValue (fm, "feedback", 7.0f);
            const auto sawBuf = renderNotes (fm, { 36, 60, 96, 108 }, 0.5, 0.3);
            bool finite = true;
            for (int ch = 0; ch < sawBuf.getNumChannels(); ++ch)
                for (int i = 0; i < sawBuf.getNumSamples(); ++i)
                    finite = finite && std::isfinite (sawBuf.getSample (ch, i));
            const float sawPeak = sawBuf.getMagnitude (0, sawBuf.getNumSamples());
            report (U ("のこぎり波で深い FM・Drive・FB 最大・高い音でも、値が壊れず大きくなりすぎない"), finite && sawPeak > 0.01f && sawPeak < 1.5f,
                    "peak " + juce::String (sawPeak, 3));
            fm.initVoice();
            setParamValue (fm, "op1_shape", 2.0f);
            setParamValue (fm, "op2_shape", 1.4f);
            setParamValue (fm, "op3_shape", 1.0f);
            setParamValue (fm, "op4_shape", 0.4f);
            setParamValue (fm, "op5_shape", 1.8f);
            setParamValue (fm, "op5_drive", 0.5f);
            snapshot (fm, outDir, "osc_saw", 0);
            fm.initVoice();
        }

        fm.initVoice();
        setParamValue (fm, "op2_osc", 1.0f);
        std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
        if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
        {
            // ページごとのつまみ（OP1）。Main / EG / Key Scaling に分けた
            auto visibleOp1 = [&]
            {
                juce::StringArray ids;
                for (auto* c : e->getContent().getChildren())
                    if (auto* k = dynamic_cast<Knob*> (c); k != nullptr && k->isVisible() && k->getParamId().startsWith ("op1_"))
                        ids.add (k->getParamId().fromFirstOccurrenceOf ("op1_", false, false));
                return ids.joinIntoString (",");
            };
            // 見えているつまみと図が重ならず、図が中身に収まる
            auto noOverlap = [&] (std::initializer_list<const juce::Component*> views)
            {
                for (auto* v : views)
                {
                    if (! v->isVisible() || ! e->getContent().getLocalBounds().reduced (8, 0).contains (v->getBounds()))
                        return false;
                    for (auto* c : e->getContent().getChildren())
                        if (dynamic_cast<Knob*> (c) != nullptr && c->isVisible() && c->getBounds().intersects (v->getBounds()))
                            return false;
                }
                return true;
            };
            bool clear = true;
            e->setPage (0);
            const auto mainIds = visibleOp1();
            for (int op = 0; op < 6; ++op)
                clear = clear && noOverlap ({ &e->getOscWaveView (op), &e->getVelocityView (op) }) && ! e->getEnvView (op).isVisible();
            int driveRight = -1, modeLeft = -1;
            for (auto* c : e->getContent().getChildren())
                if (auto* k = dynamic_cast<Knob*> (c); k != nullptr && k->isVisible())
                {
                    if (k->getParamId() == "op1_drive")
                        driveRight = k->getRight();
                    if (k->getParamId() == "op1_mode")
                        modeLeft = k->getX();
                }
            const auto& wv = e->getOscWaveView (0);
            const bool between = wv.getX() >= driveRight && wv.getRight() <= modeLeft;
            report (U ("Main: Coarse〜Vel・Osc・Shape・Drive・Mode、波形の図は Drive と Mode の間、EG の図は出ない"),
                    mainIds == "coarse,fine,detune,level,velSens,osc,shape,drive,mode" && clear && between, mainIds + " / " + wv.getBounds().toString());
            {
                // Digital のつまみは Shape（波形の名前）と Drive（フィードバック 0〜7）。Analog に戻すと Sin〜Saw と Drive 0〜1 に戻る
                auto findKnob = [&] (const juce::String& pid) -> Knob*
                {
                    for (auto* c : e->getContent().getChildren())
                        if (auto* k = dynamic_cast<Knob*> (c); k != nullptr && k->getParamId() == pid)
                            return k;
                    return nullptr;
                };
                setParamValue (fm, "op2_shape", 0.75f);
                setParamValue (fm, "op2_drive", 1.0f);
                e->tickForTest();
                auto* ks = findKnob ("op2_shape");
                auto* kd = findKnob ("op2_drive");
                auto* ka = findKnob ("op1_drive");
                const bool dig = ks != nullptr && kd != nullptr && ka != nullptr && kd->getTitle() == "Drive" && ks->slider.getTextFromValue (0.75) == "Alt 50%"
                                 && kd->slider.getTextFromValue (1.0) == "7.0" && ka->getTitle() == "Drive" && ka->slider.getTextFromValue (1.0) != "7.0" && kd->getAlpha() == 1.0f;
                const auto digText = ks != nullptr ? ks->slider.getTextFromValue (0.75) : juce::String();
                setParamValue (fm, "op2_osc", 0.0f);
                e->tickForTest();
                const bool back = kd != nullptr && ks != nullptr && kd->getTitle() == "Drive" && kd->slider.getTextFromValue (1.0) != "7.0" && ks->slider.getTextFromValue (1.4) == "Saw 40%";
                setParamValue (fm, "op2_osc", 1.0f);
                e->tickForTest();
                report (U ("Digital のつまみは Shape（波形の名前）と Drive（フィードバック 0〜7）、薄くしない。Analog に戻すと Sin〜Saw と Drive 0〜1"), dig && back,
                        digText + " / Drive " + (kd != nullptr ? kd->slider.getTextFromValue (1.0) : juce::String()));
            }

            e->setPage (DiapasonEditor::kEgPage);
            const auto egIds = visibleOp1();
            bool egClear = true;
            for (int op = 0; op < 6; ++op)
                egClear = egClear && noOverlap ({ &e->getEnvView (op) }) && e->getEnvView (op).getWidth() > 400 && ! e->getOscWaveView (op).isVisible();
            report (U ("EG: R1〜R4・L1〜L4 と大きな EG の図（幅 400 以上）、つまみと重ならない"),
                    egIds == "r1,r2,r3,r4,l1,l2,l3,l4" && egClear, egIds + " / " + e->getEnvView (0).getBounds().toString());

            e->setPage (1);
            const auto ksIds = visibleOp1();
            bool ksClear = true;
            for (int op = 0; op < 6; ++op)
                ksClear = ksClear && noOverlap ({ &e->getKeyScaleView (op) }) && e->getKeyScaleView (op).getWidth() > 500;
            report (U ("Key Scaling: Rate Scl〜AMS と広いスケーリングの図（幅 500 以上）、つまみと重ならない"),
                    ksIds == "rateScale,breakPoint,leftDepth,rightDepth,leftCurve,rightCurve,ams" && ksClear,
                    ksIds + " / " + e->getKeyScaleView (0).getBounds().toString());
            e->setPage (0);
            report (U ("Digital のオペレーターの波形の図は Digital の扱い"), e->getOscWaveView (1).getSettings().digital && ! e->getOscWaveView (0).getSettings().digital, "");
        }
        fm.editorBeingDeleted (ed.get());
        ed.reset();
        // 画像用
        fm.initVoice();
        setParamValue (fm, "op1_shape", 1.0f);
        setParamValue (fm, "op2_drive", 0.7f);
        setParamValue (fm, "op3_shape", 0.5f);
        setParamValue (fm, "op3_drive", 0.4f);
        setParamValue (fm, "op4_osc", 1.0f);
        setParamValue (fm, "op1_leftDepth", 60.0f);
        snapshot (fm, outDir, "voice_oscwave", 0);
        setParamValue (fm, "op1_r1", 60.0f);
        setParamValue (fm, "op1_r3", 30.0f);
        setParamValue (fm, "op1_l3", 80.0f);
        setParamValue (fm, "op1_r4", 40.0f);
        setParamValue (fm, "op2_r2", 50.0f);
        setParamValue (fm, "op2_l2", 70.0f);
        snapshot (fm, outDir, "voice_eg", DiapasonEditor::kEgPage);
        fm.editorPage = 0;
        fm.initVoice();
        fm.clearHistory();
    }

    // 8l) Main ページのベロシティの図
    {
        using VV = VelocityView;
        bool flat = true;
        for (int v = 0; v <= 127; ++v)
            flat = flat && VV::levelDb (0, v) == 0.0f;
        report (U ("ベロシティの図: Vel 0 は平ら、Vel 7 は弱く弾くほど小さい"),
                flat && VV::levelDb (7, 20) < VV::levelDb (7, 64) && VV::levelDb (7, 64) < VV::levelDb (7, 127),
                juce::String (VV::levelDb (7, 0), 1) + " / " + juce::String (VV::levelDb (7, 64), 1) + " / " + juce::String (VV::levelDb (7, 127), 1) + " dB");

        // 実際の音（OP1 だけ、Level 99、Vel 7）で、ベロシティ 127 と 64・100 と 30 の大きさの差を図と比べる
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "feedback", 0.0f);
        setParamValue (fm, "op1_osc", 1.0f);
        setParamValue (fm, "op1_velSens", 7.0f);
        for (const char* off : { "op2_on", "op3_on", "op4_on", "op5_on", "op6_on" })
            setParamValue (fm, off, 0.0f);
        auto velRms = [&] (int vel)
        {
            renderNotes (fm, {}, 0.0, 0.2);
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            double e = 0.0;
            int count = 0;
            const int blocks = (int) (0.6 * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) vel), 0);
                if (b == blocks - 1)
                    midi.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                if (b * kBlock > (int) (0.3 * kSr))
                    for (int i = 0; i < kBlock; ++i)
                    {
                        e += (double) buf.getSample (0, i) * buf.getSample (0, i);
                        ++count;
                    }
            }
            renderNotes (fm, {}, 0.0, 0.3);
            return juce::Decibels::gainToDecibels (std::sqrt (e / count));
        };
        const double m127 = velRms (127), m64 = velRms (64), m100 = velRms (100), m30 = velRms (30);
        const double d1 = m127 - m64, d2 = m100 - m30;
        const double g1 = VV::levelDb (7, 127) - VV::levelDb (7, 64), g2 = VV::levelDb (7, 100) - VV::levelDb (7, 30);
        report (U ("ベロシティの図の差が実際の音と合う（127 と 64、100 と 30、±1 dB）"), std::abs (d1 - g1) < 1.0 && std::abs (d2 - g2) < 1.0,
                U ("図 ") + juce::String (g1, 1) + " / " + juce::String (g2, 1) + U (" dB、音 ") + juce::String (d1, 1) + " / " + juce::String (d2, 1) + " dB");
        report (U ("直前に弾いたベロシティを覚える（画面の縦線）"), fm.lastVelocity.load() == 30, juce::String (fm.lastVelocity.load()));

        fm.initVoice();
        std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
        if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
        {
            e->setPage (0);
            bool ok = true;
            int velRight = -1, r1Left = -1;
            for (auto* c : e->getContent().getChildren())
                if (auto* k = dynamic_cast<Knob*> (c); k != nullptr && k->isVisible())
                {
                    for (int op = 0; op < 6; ++op)
                        if (k->getBounds().intersects (e->getVelocityView (op).getBounds()))
                            ok = false;
                    if (k->getParamId() == "op1_velSens")
                        velRight = k->getRight();
                    if (k->getParamId() == "op1_osc")
                        r1Left = k->getX();
                }
            const auto& vv = e->getVelocityView (0);
            const bool between = vv.isVisible() && vv.getX() >= velRight && vv.getRight() <= r1Left && vv.getWidth() >= 90;
            const bool envOk = ! e->getEnvView (0).isVisible();
            report (U ("ベロシティの図は Main の Vel と Osc の間に出て、つまみと重ならない"), ok && between && envOk,
                    vv.getBounds().toString() + " / EG " + e->getEnvView (0).getBounds().toString());
            report (U ("ベロシティの図に直前のベロシティと Vel が渡る"), vv.getSettings().lastVelocity == 30 && vv.getSettings().sens == 0, "");
            e->setPage (1);
            report (U ("ベロシティの図はほかのページでは隠れる"), ! vv.isVisible(), "");
        }
        fm.editorBeingDeleted (ed.get());
        ed.reset();
        // 画像用
        fm.initVoice();
        setParamValue (fm, "op1_velSens", 7.0f);
        setParamValue (fm, "op2_velSens", 3.0f);
        setParamValue (fm, "op3_velSens", 5.0f);
        setParamValue (fm, "op1_r1", 60.0f);
        setParamValue (fm, "op1_r3", 30.0f);
        setParamValue (fm, "op1_l3", 80.0f);
        setParamValue (fm, "op1_r4", 40.0f);
        fm.lastVelocity = 90;
        snapshot (fm, outDir, "voice_velocity", 0);
        fm.editorPage = 0;
        fm.initVoice();
        fm.clearHistory();
    }

    // 8m) オペレーターの行の左端の周波数（×1.41 / 1000 Hz）と説明文
    {
        const juce::String times (juce::CharPointer_UTF8 ("\xc3\x97"));
        const bool labels = OpFreq::label (false, 1, 0) == times + "1.00" && OpFreq::label (false, 0, 0) == times + "0.50"
                         && OpFreq::label (false, 1, 41) == times + "1.41" && OpFreq::label (false, 31, 99) == times + "61.69"
                         && OpFreq::label (true, 0, 0) == "1.00 Hz" && OpFreq::label (true, 1, 50) == "31.6 Hz"
                         && OpFreq::label (true, 3, 0) == "1000 Hz" && OpFreq::label (true, 3, 99) == "9772 Hz";
        report (U ("周波数の文字: Ratio は倍率（Coarse 0 = ×0.50）、Fixed は Hz（1 Hz〜9772 Hz）"), labels,
                OpFreq::label (false, 31, 99) + " / " + OpFreq::label (true, 1, 50) + " / " + OpFreq::label (true, 3, 99));

        // 実際の音の周波数（OP1 だけ、Digital のサイン波、A4）と比べる
        auto measureHz = [&]
        {
            renderNotes (fm, {}, 0.0, 0.2);
            std::vector<float> x;
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            const int blocks = (int) (1.0 * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) 100), 0);
                if (b == blocks - 1)
                    midi.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i)
                    x.push_back (buf.getSample (0, i));
            }
            renderNotes (fm, {}, 0.0, 0.3);
            float peak = 0.0f;
            for (size_t i = (size_t) (0.2 * kSr); i < x.size(); ++i)
                peak = std::max (peak, std::abs (x[i]));
            // 上向きに 0 を横切る点（一度 −30% まで下がってから。0 付近の細かい揺れを数えない）
            double first = -1.0, last = -1.0;
            int count = 0;
            bool armed = false;
            for (size_t i = (size_t) (0.2 * kSr); i < x.size(); ++i)
            {
                if (x[i] < -0.3f * peak)
                    armed = true;
                if (armed && x[i - 1] < 0.0f && x[i] >= 0.0f)
                {
                    armed = false;
                    const double t = ((double) i - 1.0 + x[i - 1] / (x[i - 1] - x[i])) / kSr;
                    if (first < 0.0)
                        first = t;
                    else
                        ++count;
                    last = t;
                }
            }
            return count > 0 ? count / (last - first) : 0.0;
        };
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "feedback", 0.0f);
        setParamValue (fm, "op1_osc", 1.0f);
        for (const char* off : { "op2_on", "op3_on", "op4_on", "op5_on", "op6_on" })
            setParamValue (fm, off, 0.0f);
        setParamValue (fm, "op1_fine", 41.0f);
        setParamValue (fm, "op1_detune", 3.0f);
        const double ratioHz = measureHz(), ratioExpect = OpFreq::hzAt (69, false, 1, 41, 3, 440.0);
        setParamValue (fm, "op1_mode", 1.0f);
        setParamValue (fm, "op1_coarse", 2.0f);
        setParamValue (fm, "op1_fine", 0.0f);
        setParamValue (fm, "op1_detune", 0.0f);
        const double fixedHz = measureHz(), fixedExpect = OpFreq::hzAt (69, true, 2, 0, 0, 440.0);
        report (U ("説明文の周波数が実際の音と合う（×1.41 + Detune 3 と Fixed 100 Hz、±0.1%）"),
                std::abs (ratioHz / ratioExpect - 1.0) < 0.001 && std::abs (fixedHz / fixedExpect - 1.0) < 0.001 && std::abs (fixedExpect - 100.0) < 1.0e-6,
                juce::String (ratioExpect, 2) + " / " + juce::String (ratioHz, 2) + " Hz, " + juce::String (fixedExpect, 2) + " / " + juce::String (fixedHz, 2) + " Hz");

        // 画面: 文字が枠に収まり、説明文が出る
        fm.initVoice();
        setParamValue (fm, "op1_fine", 41.0f);
        setParamValue (fm, "op1_detune", 7.0f);
        setParamValue (fm, "op2_mode", 1.0f);
        setParamValue (fm, "op2_coarse", 3.0f);
        setParamValue (fm, "op2_fine", 99.0f);
        setParamValue (fm, "op3_coarse", 31.0f);
        setParamValue (fm, "op3_fine", 99.0f);
        std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
        if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
        {
            e->setPage (0);
            const juce::Font f { juce::FontOptions (10.0f) };
            bool fits = true;
            juce::String widths;
            for (int op = 0; op < 3; ++op)
            {
                const float w = juce::GlyphArrangement::getStringWidth (f, e->operatorFreqLabel (op));
                fits = fits && w <= (float) e->operatorFreqArea (op).getWidth() - 2.0f
                     && e->getContent().getLocalBounds().contains (e->operatorFreqArea (op));
                widths << e->operatorFreqLabel (op) << "=" << juce::String (w, 1) << " ";
            }
            report (U ("周波数の文字はオペレーター名の枠に収まる（最長の 9772 Hz・×61.69 でも）"), fits && e->operatorFreqLabel (1) == "9772 Hz",
                    widths + "/ " + juce::String (e->operatorFreqArea (0).getWidth()));
            const auto tip = e->operatorTooltip (0), tipFixed = e->operatorTooltip (1);
            const auto expectHz = juce::String (OpFreq::hzAt (60, false, 1, 41, 7, 440.0), 1) + " Hz";
            report (U ("オペレーター名の説明文に C3 での周波数と Detune（cents）が出る"),
                    tip.contains ("261.6 Hz") && tip.contains (expectHz) && tip.contains ("cents") && tip.contains ("+")
                        && tipFixed.contains ("9772.4 Hz") && tipFixed.contains (U ("固定")),
                    tip.replace ("\n", " | ") + "  //  " + tipFixed.replace ("\n", " | "));
            // マウスの位置で説明文が決まる（名前の上だけ）
            auto* client = dynamic_cast<juce::TooltipClient*> (&e->getContent());
            report (U ("オペレーター名の場所の説明文だけを返す"), client != nullptr, "");
        }
        fm.editorBeingDeleted (ed.get());
        ed.reset();
        snapshot (fm, outDir, "voice_freq", 0);
        fm.editorPage = 0;
        fm.initVoice();
        fm.clearHistory();
    }

    // 8n) オペレーターのコピー＆ペースト（クリップボードは試験の後で元に戻す）
    {
        const auto clipBefore = juce::SystemClipboard::getTextFromClipboard();
        using namespace OpParam;
        auto val = [&] (int op, Index i) { return fm.apvts.getRawParameterValue (id (op, i))->load(); };
        auto sameGroup = [&] (int a, int b, Group g)
        {
            for (int i = 0; i < count; ++i)
                if (inGroup ((Index) i, g) && std::abs (val (a, (Index) i) - val (b, (Index) i)) > 1.0e-6f)
                    return false;
            return true;
        };
        fm.initVoice();
        fm.clearHistory();
        // OP3 を全部の範囲で変える
        for (const auto& [suffix, v] : std::initializer_list<std::pair<const char*, float>> {
                 { "coarse", 3 }, { "fine", 25 }, { "detune", -4 }, { "level", 77 }, { "velSens", 5 }, { "osc", 1 }, { "shape", 0.4f },
                 { "drive", 0.3f }, { "mode", 0 }, { "r1", 40 }, { "r2", 55 }, { "r3", 20 }, { "r4", 66 }, { "l1", 90 }, { "l2", 70 },
                 { "l3", 50 }, { "l4", 10 }, { "rateScale", 4 }, { "breakPoint", 48 }, { "leftDepth", 30 }, { "rightDepth", 60 },
                 { "leftCurve", 1 }, { "rightCurve", 2 }, { "ams", 2 } })
            setParamValue (fm, (juce::String ("op3_") + suffix).toRawUTF8(), v);
        setParamValue (fm, "op5_on", 0.0f);
        fm.clearHistory();

        const auto json = fm.copyOperator (2);
        report (U ("コピーは Diapason のオペレーターの文字（JSON）になり、On / Off は含まない"),
                DiapasonProcessor::isOperatorClipboard (json) && DiapasonProcessor::operatorClipboardSource (json) == 2 && ! json.contains ("\"on\""), "");

        const bool pasted = fm.pasteOperator (4, json, Group::all);
        report (U ("すべて貼り付け: OP3 の値が OP5 にそろい、OP5 の Off はそのまま"),
                pasted && sameGroup (2, 4, Group::all) && val (4, enabled) < 0.5f, "");
        fm.undo();
        report (U ("貼り付けは元に戻す 1 回で戻る"), std::abs (val (4, coarse) - 1.0f) < 1.0e-6f && std::abs (val (4, r1) - 99.0f) < 1.0e-6f
                                                       && ! fm.canUndo(), "");

        fm.pasteOperator (5, json, Group::eg);
        report (U ("EG だけ貼り付け: R1〜L4 だけそろい、ほかは変わらない"),
                sameGroup (2, 5, Group::eg) && std::abs (val (5, coarse) - 1.0f) < 1.0e-6f && std::abs (val (5, breakPoint) - 39.0f) < 1.0e-6f, "");
        fm.pasteOperator (5, json, Group::keyScaling);
        fm.pasteOperator (1, json, Group::main);
        report (U ("Key Scaling だけ・Main の分だけ貼り付け: その範囲だけそろう"),
                sameGroup (2, 5, Group::keyScaling) && std::abs (val (5, level) - 0.0f) < 1.0e-6f
                    && sameGroup (2, 1, Group::main) && std::abs (val (1, r1) - 99.0f) < 1.0e-6f && std::abs (val (1, rateScale)) < 1.0e-6f, "");
        report (U ("Diapason のデータでない文字は貼り付けない"),
                ! fm.pasteOperator (0, "hello", Group::all) && ! fm.pasteOperator (0, "{\"params\":{\"coarse\":5}}", Group::all)
                    && std::abs (val (0, coarse) - 1.0f) < 1.0e-6f, "");

        // 音: OP1 だけの音と、OP1 を OP3 に貼って OP3 だけ鳴らした音が同じ（アルゴリズム 1 の OP3 は OP4 が Off ならサイン波のキャリア）
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "feedback", 0.0f);
        for (const char* off : { "op2_on", "op3_on", "op4_on", "op5_on", "op6_on" })
            setParamValue (fm, off, 0.0f);
        setParamValue (fm, "op1_osc", 1.0f);
        setParamValue (fm, "op1_coarse", 2.0f);
        setParamValue (fm, "op1_fine", 50.0f);
        setParamValue (fm, "op1_r1", 50.0f);
        setParamValue (fm, "op1_l2", 70.0f);
        setParamValue (fm, "op1_velSens", 4.0f);
        const auto a = renderNotes (fm, { 57, 64 }, 0.5, 0.5);
        fm.pasteOperator (2, fm.copyOperator (0), Group::all);
        setParamValue (fm, "op1_on", 0.0f);
        setParamValue (fm, "op3_on", 1.0f);
        const auto b = renderNotes (fm, { 57, 64 }, 0.5, 0.5);
        float maxDiffAB = 0.0f;
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            for (int i = 0; i < juce::jmin (a.getNumSamples(), b.getNumSamples()); ++i)
                maxDiffAB = juce::jmax (maxDiffAB, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
        report (U ("貼り付けたオペレーターは元と同じ音になる"), maxDiffAB < 1.0e-4f && a.getMagnitude (0, a.getNumSamples()) > 0.01f,
                juce::String (maxDiffAB));

        // 画面のメニュー
        fm.initVoice();
        std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
        if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
        {
            auto items = [] (const juce::PopupMenu& m)
            {
                juce::StringArray names;
                int enabledCount = 0;
                for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
                    if (! it.getItem().isSeparator)
                    {
                        names.add (it.getItem().text);
                        enabledCount += it.getItem().isEnabled ? 1 : 0;
                    }
                return std::pair<juce::StringArray, int> { names, enabledCount };
            };
            juce::SystemClipboard::copyTextToClipboard ("not diapason");
            const auto before = items (e->operatorMenu (1));
            e->runOperatorMenu (3, DiapasonEditor::kOpMenuCopy);
            setParamValue (fm, "op4_l1", 33.0f);
            const auto after = items (e->operatorMenu (1));
            e->runOperatorMenu (1, DiapasonEditor::kOpMenuPasteEg);
            report (U ("メニュー: コピーするまで貼り付けは押せず、コピー後は OP4 -> OP2 と出て EG だけ貼れる"),
                    before.first.size() == 5 && before.second == 1 && after.second == 5 && after.first[2].startsWith ("OP4 -> OP2")
                        && std::abs (val (1, l1) - 99.0f) < 1.0e-6f,
                    after.first.joinIntoString (" | "));
            Lang::set (Lang::Id::en, false);
            const auto en = items (e->operatorMenu (1));
            Lang::set (Lang::Id::ja, false);
            report (U ("メニューは英語にも切り替わる"), en.first[0] == "OP2: Copy" && en.first[3].endsWith ("Paste (EG only)"), en.first.joinIntoString (" | "));
        }
        fm.editorBeingDeleted (ed.get());
        ed.reset();
        juce::SystemClipboard::copyTextToClipboard (clipBefore);
        fm.initVoice();
        fm.clearHistory();
    }

    // 8o) テンポに合わせた LFO
    {
        struct TempoHead final : public juce::AudioPlayHead
        {
            double bpm = 120.0, ppq = 0.0;
            bool playing = false;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo info;
                info.setBpm (bpm);
                info.setPpqPosition (ppq);
                info.setIsPlaying (playing);
                return info;
            }
        } head;
        // OP1 だけ（Digital のサイン波、A4）を PMD 99・Pitch Sens 7 の三角波で揺らし、音程（440 Hz との比）の時間変化を測る
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "feedback", 0.0f);
        setParamValue (fm, "op1_osc", 1.0f);
        for (const char* off : { "op2_on", "op3_on", "op4_on", "op5_on", "op6_on" })
            setParamValue (fm, off, 0.0f);
        setParamValue (fm, "lfoWave", (float) DX7Lfo::triangle);
        setParamValue (fm, "lfoPmd", 99.0f);
        setParamValue (fm, "pms", 7.0f);
        setParamValue (fm, "lfoDelay", 0.0f);
        auto pitchTrack = [&] (double seconds, bool useHead)
        {
            renderNotes (fm, {}, 0.0, 0.3);
            if (useHead)
                fm.setPlayHead (&head);
            std::vector<float> x;
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            const int blocks = (int) (seconds * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) 100), 0);
                if (b == blocks - 1)
                    midi.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                if (head.playing)
                    head.ppq += kBlock / kSr * head.bpm / 60.0;
                for (int i = 0; i < kBlock; ++i)
                    x.push_back (buf.getSample (0, i));
            }
            fm.setPlayHead (nullptr);
            renderNotes (fm, {}, 0.0, 0.3);
            // 上向きに 0 を横切る間隔 → その時刻の周波数
            std::vector<std::pair<double, double>> f;
            double prev = -1.0;
            for (size_t i = 1; i < x.size(); ++i)
                if (x[i - 1] < 0.0f && x[i] >= 0.0f)
                {
                    const double t = ((double) i - 1.0 + x[i - 1] / (x[i - 1] - x[i])) / kSr;
                    if (prev > 0.0)
                        f.push_back ({ 0.5 * (t + prev), 1.0 / (t - prev) });
                    prev = t;
                }
            return f;
        };
        // 音程の揺れの速さ: 440 Hz を上向きに横切る間隔の平均（0.2 秒から）
        auto wobbleRate = [] (const std::vector<std::pair<double, double>>& f)
        {
            double first = -1.0, last = -1.0;
            int n = 0;
            bool armed = false;
            for (const auto& [t, hz] : f)
            {
                if (t < 0.2 || hz > 2000.0)  // 出だしと、離鍵した後の終わり（音が消えて 0 付近を細かく横切る）は除く
                    continue;
                if (hz < 440.0 * 0.9)
                    armed = true;
                if (armed && hz > 440.0)
                {
                    armed = false;
                    if (first < 0.0)
                        first = t;
                    else
                        ++n;
                    last = t;
                }
            }
            return n > 0 ? n / (last - first) : 0.0;
        };
        // いちばん高い音程の時刻（from〜to 秒）
        auto peakTime = [] (const std::vector<std::pair<double, double>>& f, double from, double to)
        {
            double best = 0.0, bt = -1.0;
            for (const auto& [t, hz] : f)
                if (t >= from && t <= to && hz > best)
                {
                    best = hz;
                    bt = t;
                }
            return bt;
        };

        const int quarter = (int) std::distance (LfoTempo::names().begin(),
                                                 std::find_if (LfoTempo::names().begin(), LfoTempo::names().end(),
                                                               [] (const char* n) { return juce::String (n) == "1/4"; }));
        setParamValue (fm, "lfoTempo", (float) quarter);
        const double r120 = wobbleRate (pitchTrack (3.0, false));  // DAW なし = 120 BPM
        head.bpm = 90.0;
        head.playing = false;
        const double r90 = wobbleRate (pitchTrack (3.0, true));
        report (U ("LFO Tempo 1/4: 120 BPM で 2 Hz、90 BPM で 1.5 Hz（±3%）"),
                std::abs (r120 / 2.0 - 1.0) < 0.03 && std::abs (r90 / 1.5 - 1.0) < 0.03,
                juce::String (r120, 3) + " Hz / " + juce::String (r90, 3) + " Hz");
        setParamValue (fm, "lfoTempo", 0.0f);
        setParamValue (fm, "lfoSpeed", 50.0f);
        const double rOff = wobbleRate (pitchTrack (3.0, false));
        report (U ("LFO Tempo Off: 今までどおり Speed の速さ"), std::abs (rOff / DX7Mod::lfoHz (50) - 1.0) < 0.03,
                juce::String (rOff, 3) + " / " + juce::String (DX7Mod::lfoHz (50), 3) + " Hz");

        // 拍の位置: 120 BPM・1/4、3.3 拍から再生。Sync Off なら音程の山は拍の頭（0.35 + 0.5k 秒）、Sync On なら押した時から（0.5k 秒）
        setParamValue (fm, "lfoTempo", (float) quarter);
        head.bpm = 120.0;
        head.playing = true;
        head.ppq = 3.3;
        setParamValue (fm, "lfoSync", 0.0f);
        const double tLocked = peakTime (pitchTrack (1.5, true), 0.6, 1.1);
        head.ppq = 3.3;
        setParamValue (fm, "lfoSync", 1.0f);
        const double tKey = peakTime (pitchTrack (1.5, true), 0.6, 1.1);
        head.playing = false;
        report (U ("Sync Off・再生中は拍の頭に揺れの頭がそろい、Sync On は押した時から"),
                std::abs (tLocked - 0.85) < 0.02 && std::abs (tKey - 1.0) < 0.02,
                juce::String (tLocked, 3) + U (" 秒（拍の頭 0.85）/ ") + juce::String (tKey, 3) + U (" 秒（押してから 1.0）"));

        // 保存・古いファイル・Init
        juce::String msg;
        setParamValue (fm, "lfoTempo", 9.0f);
        const auto tf = outDir.getChildFile ("test_lfotempo.hfm");
        VoiceFile::Info ti;
        ti.name = "Tempo";
        fm.saveVoice (tf, ti, msg);
        fm.initVoice();
        const bool initOff = fm.apvts.getRawParameterValue ("lfoTempo")->load() == 0.0f;
        fm.loadVoice (tf, msg);
        const bool loaded = std::abs (fm.apvts.getRawParameterValue ("lfoTempo")->load() - 9.0f) < 0.01f;
        auto parsed = juce::JSON::parse (tf.loadFileAsString());
        parsed.getProperty ("params", {}).getDynamicObject()->removeProperty ("lfoTempo");
        const auto old = outDir.getChildFile ("test_lfotempo_old.hfm");
        old.replaceWithText (juce::JSON::toString (parsed));
        fm.loadVoice (old, msg);
        report (U ("LFO Tempo は音色に保存され、Init と値の無い古いファイルは Off（足りない値として知らせない）"),
                initOff && loaded && fm.apvts.getRawParameterValue ("lfoTempo")->load() == 0.0f && ! msg.contains (U ("足りない")), msg);

        // 画面: Tempo のつまみ、Speed は薄く、図はテンポから
        fm.initVoice();
        setParamValue (fm, "lfoTempo", (float) quarter);
        std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
        if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
        {
            e->setPage (2);
            e->refreshForTest();
            Knob* tempoKnob = nullptr;
            Knob* speedKnob = nullptr;
            for (auto* c : e->getContent().getChildren())
                if (auto* k = dynamic_cast<Knob*> (c); k != nullptr && k->isVisible())
                {
                    if (k->getParamId() == "lfoTempo")
                        tempoKnob = k;
                    if (k->getParamId() == "lfoSpeed")
                        speedKnob = k;
                }
            const auto& v = e->getLfoView();
            const bool viewOk = v.getSettings().tempo == quarter && std::abs (LfoView::hzOf (v.getSettings()) - fm.getHostBpm() / 60.0) < 1.0e-9;
            report (U ("LFO の段に Tempo のつまみ、Tempo を使うと Speed は薄く、図はテンポの速さ"),
                    tempoKnob != nullptr && speedKnob != nullptr && speedKnob->getAlpha() < 0.5f && viewOk
                        && tempoKnob->getRight() <= v.getX(),
                    tempoKnob != nullptr ? tempoKnob->getBounds().toString() + " / " + v.getBounds().toString() : juce::String());
        }
        fm.editorBeingDeleted (ed.get());
        ed.reset();
        setParamValue (fm, "lfoPmd", 40.0f);
        setParamValue (fm, "lfoWave", (float) DX7Lfo::sine);
        snapshot (fm, outDir, "voice_lfotempo", 2);
        fm.editorPage = 0;
        fm.initVoice();
        fm.clearHistory();
    }

    // 8p) 音律（マイクロチューニング）
    {
        using namespace Tuning;
        juce::String err;
        auto tableOf = [&] (const Settings& st)
        {
            Scale sc;
            KeyMap km;
            Table t;
            err.clear();
            const bool ok = build (st, sc, km, t, err);
            return std::pair<bool, Table> { ok, t };
        };
        auto centsBetween = [] (const Table& t, int a, int b) { return 1200.0 * std::log2 (t.hz[(size_t) b] / t.hz[(size_t) a]); };

        // 12 平均律は今までと同じ計算
        const auto [ok12, t12] = tableOf (Settings());
        report (U ("音律: 12 平均律は今までと同じ計算（表を使わない）"), ok12 && t12.equal12 && t12.pitch (61) == 61.0, "");

        // 純正律: C の長 3 度 5/4（386.3）、5 度 3/2（702.0）。主音を D にすると D〜F# が 5/4
        Settings just;
        just.preset = "just";
        const auto [okJ, tJ] = tableOf (just);
        just.root = 4;
        const auto [okJE, tJE] = tableOf (just);
        report (U ("純正律: C〜E が 386.3、C〜G が 702.0 セント。E〜G# は主音 C で 427.4（濁る）、主音 E で 386.3（澄む）。A4 は 440 Hz のまま"),
                okJ && std::abs (centsBetween (tJ, 60, 64) - 386.3137) < 0.01 && std::abs (centsBetween (tJ, 60, 67) - 701.955) < 0.01
                    && std::abs (centsBetween (tJ, 64, 68) - 427.3725) < 0.01
                    && okJE && std::abs (centsBetween (tJE, 64, 68) - 386.3137) < 0.01
                    && std::abs (tJ.hz[69] - 440.0) < 1.0e-9 && std::abs (tJE.hz[69] - 440.0) < 1.0e-9,
                juce::String (centsBetween (tJ, 60, 64), 2) + " / " + juce::String (centsBetween (tJ, 60, 67), 2) + U (" / E〜G#: ")
                    + juce::String (centsBetween (tJ, 64, 68), 2) + " -> " + juce::String (centsBetween (tJE, 64, 68), 2));
        Settings mt;
        mt.preset = "meantone";
        const auto [okM, tM] = tableOf (mt);
        Settings py;
        py.preset = "pythagorean";
        const auto [okP, tP] = tableOf (py);
        report (U ("ミーントーン: 長 3 度 386.3・5 度 696.6 セント、ピタゴラス: 5 度 702.0・長 3 度 407.8 セント、オクターブは 1200"),
                okM && std::abs (centsBetween (tM, 60, 64) - 386.3137) < 0.01 && std::abs (centsBetween (tM, 60, 67) - 696.578) < 0.01
                    && okP && std::abs (centsBetween (tP, 60, 67) - 701.955) < 0.01 && std::abs (centsBetween (tP, 60, 64) - 407.82) < 0.01
                    && std::abs (centsBetween (tM, 60, 72) - 1200.0) < 1.0e-6,
                juce::String (centsBetween (tM, 60, 67), 3) + " / " + juce::String (centsBetween (tP, 60, 64), 3));

        // .scl: 注釈・比・セントを読む。19 平均律
        juce::String scl19 = "! 19-EDO\n!\n19 equal divisions of the octave\n 19\n!\n";
        for (int i = 1; i <= 19; ++i)
            scl19 << juce::String (1200.0 * i / 19.0, 5) << "\n";
        Settings f19;
        f19.preset = "file";
        f19.sclText = scl19;
        f19.sclName = "19edo.scl";
        const auto [ok19, t19] = tableOf (f19);
        report (U (".scl（19 平均律）: A4 = 440 Hz、19 鍵上で 880 Hz、1 鍵ごとに 63.16 セント"),
                ok19 && std::abs (t19.hz[69] - 440.0) < 1.0e-9 && std::abs (t19.hz[88] - 880.0) < 1.0e-4
                    && std::abs (centsBetween (t19, 69, 70) - 1200.0 / 19.0) < 1.0e-4,  // ファイルのセントは小数 5 桁
                juce::String (t19.hz[70], 3) + " Hz");
        Scale ratios;
        report (U (".scl の比（3/2、2）とセントの両方を読める"),
                parseScl ("! test\nmixed\n3\n3/2\n 700.0 cents\n2\n", ratios, err) && ratios.size() == 3
                    && std::abs (ratios.cents[0] - 701.955) < 0.001 && std::abs (ratios.cents[1] - 700.0) < 1.0e-9 && ratios.period() == 1200.0,
                err);
        Scale badScale;
        report (U ("壊れた .scl は読まない（音数が足りない・文字）"),
                ! parseScl ("x\n3\n100.0\n", badScale, err) && ! parseScl ("x\n2\nabc\n1200.0\n", badScale, err) && ! parseScl ("", badScale, err), err);

        // .kbm: 7 鍵ごとに白鍵だけ（C D E F G A B）を 7 音の音階に。黒鍵は鳴らさない。基準は C4（60）= 261.6256 Hz
        juce::String kbm = "! white keys\n12\n0\n127\n60\n60\n261.6255653\n7\n0\nx\n1\nx\n2\n3\nx\n4\nx\n5\nx\n6\n";
        Settings f7;
        f7.preset = "file";
        f7.sclText = "7-EDO\n7\n";
        for (int i = 1; i <= 7; ++i)
            f7.sclText << juce::String (1200.0 * i / 7.0, 5) << "\n";
        f7.sclName = "7edo.scl";
        f7.kbmText = kbm;
        f7.kbmName = "white.kbm";
        const auto [ok7, t7] = tableOf (f7);
        report (U (".kbm: 白鍵だけに 7 平均律、黒鍵は鳴らさない、C4 = 261.63 Hz、C5 = 2 倍"),
                ok7 && ! t7.mapped[61] && t7.mapped[62] && std::abs (t7.hz[60] - 261.6255653) < 1.0e-6
                    && std::abs (centsBetween (t7, 60, 62) - 1200.0 / 7.0) < 1.0e-4 && std::abs (t7.hz[72] / t7.hz[60] - 2.0) < 1.0e-6,
                err + " " + juce::String (t7.hz[60], 4) + " " + juce::String (centsBetween (t7, 60, 62), 4) + " " + juce::String (t7.hz[72] / t7.hz[60], 6)
                    + " " + juce::String ((int) ok7) + juce::String ((int) t7.mapped[61]) + juce::String ((int) t7.mapped[62]));

        // 実際の音: OP1 だけの Digital のサイン波で、19 平均律の A4 の 1 鍵上（70）の周波数
        auto measureNoteHz = [&] (int note)
        {
            renderNotes (fm, {}, 0.0, 0.2);
            std::vector<float> x;
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            const int blocks = (int) (0.8 * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
                if (b == blocks - 1)
                    midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i)
                    x.push_back (buf.getSample (0, i));
            }
            renderNotes (fm, {}, 0.0, 0.3);
            float peak = 0.0f;
            for (auto v : x)
                peak = std::max (peak, std::abs (v));
            double first = -1.0, last = -1.0;
            int count = 0;
            bool armed = false;
            for (size_t i = (size_t) (0.1 * kSr); i < (size_t) (0.7 * kSr); ++i)
            {
                if (x[i] < -0.3f * peak)
                    armed = true;
                if (armed && x[i - 1] < 0.0f && x[i] >= 0.0f)
                {
                    armed = false;
                    const double t = ((double) i - 1.0 + x[i - 1] / (x[i - 1] - x[i])) / kSr;
                    if (first < 0.0)
                        first = t;
                    else
                        ++count;
                    last = t;
                }
            }
            return std::pair<double, float> { count > 0 ? count / (last - first) : 0.0, peak };
        };
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "feedback", 0.0f);
        setParamValue (fm, "op1_osc", 1.0f);
        for (const char* off : { "op2_on", "op3_on", "op4_on", "op5_on", "op6_on" })
            setParamValue (fm, off, 0.0f);
        fm.setTuning (f19, err);
        const double hz19 = measureNoteHz (70).first;
        fm.setTuning (f7, err);
        const auto silent = measureNoteHz (61);
        const double hzD = measureNoteHz (62).first;
        report (U ("実際の音: 19 平均律の A#4 は 456.4 Hz、.kbm で鳴らさない鍵は無音、D は 7 平均律の 1 段上"),
                std::abs (hz19 / t19.hz[70] - 1.0) < 0.001 && silent.second == 0.0f && std::abs (hzD / t7.hz[62] - 1.0) < 0.001,
                juce::String (hz19, 2) + " / " + juce::String (t19.hz[70], 2) + " Hz, " + juce::String (hzD, 2) + " / " + juce::String (t7.hz[62], 2));

        // 読めない設定は、今の音律のまま
        Settings broken;
        broken.preset = "file";
        broken.sclText = "garbage";
        const bool rejected = ! fm.setTuning (broken, err) && fm.getTuning().kbmName == "white.kbm";
        report (U ("読めない音律は知らせて、今の音律のまま"), rejected && err.isNotEmpty(), err);

        // プロジェクトに保存（ファイルの中身ごと）→ 開き直すと戻る。Init や音色の読み込みでは変わらない
        fm.initVoice();
        const bool keptByInit = fm.getTuning().kbmName == "white.kbm";
        juce::MemoryBlock tuningState;
        fm.getStateInformation (tuningState);
        fm.setTuning (Settings(), err);
        fm.setStateInformation (tuningState.getData(), (int) tuningState.getSize());
        const auto restored = fm.getTuning();
        report (U ("音律はプロジェクトに .scl / .kbm の中身ごと保存され、開き直すと戻る。Init では変わらない"),
                keptByInit && restored == f7 && fm.getTuningTable().mapped[61] == false, restored.sclName + " / " + restored.kbmName);
        fm.setTuning (Settings(), err);
        juce::MemoryBlock plainState;
        fm.getStateInformation (plainState);
        fm.setTuning (f19, err);
        fm.setStateInformation (plainState.getData(), (int) plainState.getSize());
        report (U ("音律の無いプロジェクトを開くと 12 平均律"), fm.getTuning().isDefault() && fm.getTuningTable().equal12,
                fm.getTuning().preset + " " + juce::String ((int) fm.getTuningTable().equal12) + " " + err);

        // 画面: PLAY の段の右に音律の欄。選ぶと音律が変わる。ファイルを読むと一覧に出る
        fm.setTuning (f19, err);
        std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
        if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
        {
            e->setPage (2);
            auto& box = e->getTuningBox();
            bool clear = box.isVisible() && e->getPlaySectionBounds().contains (box.getBounds())
                         && e->getPlaySectionBounds().contains (e->getTuningInfo().getBounds());
            for (auto* c : e->getContent().getChildren())
                if (dynamic_cast<Knob*> (c) != nullptr && c->isVisible()
                    && (c->getBounds().intersects (box.getBounds()) || c->getBounds().intersects (e->getTuningInfo().getBounds())))
                    clear = false;
            const bool showsFile = box.getSelectedId() == 1000 && box.getText().contains ("19edo.scl")
                                   && e->getTuningInfo().getText().startsWith ("19") && ! e->getTuningRootBox().isEnabled();
            box.setSelectedId (2, juce::sendNotificationSync);  // 純正律
            const bool switched = fm.getTuning().preset == "just" && e->getTuningRootBox().isEnabled();
            e->getTuningRootBox().setSelectedId (3, juce::sendNotificationSync);  // D
            const bool rootSet = fm.getTuning().root == 2;
            report (U ("音律の欄は PLAY の段の右に収まり、ファイルの音律を表示、選ぶと純正律・主音 D に変わる"),
                    clear && showsFile && switched && rootSet,
                    juce::String ((int) clear) + juce::String ((int) showsFile) + juce::String ((int) switched) + juce::String ((int) rootSet) + " "
                        + box.getBounds().toString() + " in " + e->getPlaySectionBounds().toString() + " / " + box.getText() + " / " + e->getTuningInfo().getText());
            e->setPage (0);
            report (U ("音律の欄はほかのページでは隠れる"), ! box.isVisible(), "");
            e->setPage (2);
        }
        fm.editorBeingDeleted (ed.get());
        ed.reset();
        snapshot (fm, outDir, "voice_tuning", 2);
        fm.setTuning (Settings(), err);
        fm.editorPage = 0;
        fm.initVoice();
        fm.clearHistory();
    }

    // 8q) 画面の鍵盤と音律（12 音: ずれの色と高さの文字、12 音以外: 1 列の鍵盤）
    {
        using namespace Tuning;
        juce::String err;
        const auto kbWas = fm.miniKeyboardShown.load();
        fm.miniKeyboardShown = true;
        fm.initVoice();
        std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
        if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
        {
            auto& kb = e->getTunedKeyboard();
            auto& uk = e->getUniformKeyboard();
            fm.setTuning (Settings(), err);
            e->refreshKeyboardForTest();
            report (U ("鍵盤: 12 平均律では色も文字も出さない"), ! kb.getInfo().active() && kb.readoutText().isEmpty() && ! uk.isVisible(), "");

            Settings just;
            just.preset = "just";
            fm.setTuning (just, err);
            e->refreshKeyboardForTest();
            const auto& info = kb.getInfo();
            // A4 = 440 Hz にそろえるので、純正律（主音 C）の C は 12 平均律より 15.64 セント高い。E = 440 × 3/4 = 330 Hz（+1.96）、D は +19.55
            const double devE = info.deviation (64), devD = info.deviation (62);
            const auto tintD = TuningKeys::deviationTint (devD);
            const auto text = TuningKeys::describe (info, 64);
            Settings mt;
            mt.preset = "meantone";
            fm.setTuning (mt, err);
            e->refreshKeyboardForTest();
            const double devMtE = kb.getInfo().deviation (64);  // ミーントーンの E は 3.42 セント低い
            const auto tintMtE = TuningKeys::deviationTint (devMtE);
            report (U ("鍵盤: 12 平均律より高い鍵は赤み、低い鍵は青み。文字は「E3: 330.00 Hz（+2.0 セント）」"),
                    std::abs (devE - 1.955) < 0.01 && std::abs (devD - 19.550) < 0.01 && tintD.getRed() > tintD.getBlue()
                        && std::abs (devMtE + 3.422) < 0.01 && tintMtE.getBlue() > tintMtE.getRed()
                        && text.contains ("330.00 Hz") && text.contains ("+2.0") && ! uk.isVisible(),
                    text + U (" / D +") + juce::String (devD, 2) + U (" / ミーントーンの E ") + juce::String (devMtE, 2));

            // .kbm で鳴らさない鍵盤（白鍵だけ 7 音）: 鍵盤の並びのまま、黒鍵は暗く「鳴らさない」
            Settings w7;
            w7.preset = "file";
            w7.sclText = "7-EDO\n7\n";
            for (int i = 1; i <= 7; ++i)
                w7.sclText << juce::String (1200.0 * i / 7.0, 5) << "\n";
            w7.sclName = "7edo.scl";
            w7.kbmText = "12\n0\n127\n60\n60\n261.6255653\n7\n0\nx\n1\nx\n2\n3\nx\n4\nx\n5\nx\n6\n";
            w7.kbmName = "white.kbm";
            fm.setTuning (w7, err);
            e->refreshKeyboardForTest();
            report (U ("鍵盤（.kbm で白鍵だけ）: 鍵盤の並びのまま、黒鍵は「鳴らさない鍵盤」"),
                    ! uk.isVisible() && ! kb.getInfo().mapped (61) && TuningKeys::describe (kb.getInfo(), 61).contains (U ("鳴らさない")), "");

            // 19 平均律: 1 列の鍵盤に切り替わり、19 鍵ごとに 1 周の始まり。押すとそのノートが出る
            Settings e19;
            e19.preset = "19edo";
            fm.setTuning (e19, err);
            e->refreshKeyboardForTest();
            const auto& ui = kb.getInfo();
            const bool periods = ui.step (60) == 0 && ui.step (79) == 0 && ui.step (41) == 0 && ui.step (70) == 10 && ui.period (79) == 1 && ui.period (41) == -1;
            const int hit = uk.noteAt (uk.keyArea (70).getCentre());
            uk.press (70, 30.0f);
            const bool pressed = fm.keyboardState.isNoteOn (1, 70);
            uk.release();
            const bool released = ! fm.keyboardState.isNoteOn (1, 70);
            report (U ("鍵盤（19 平均律）: 1 列の鍵盤に切り替わり、19 鍵ごとに 1 周（C3 = 0 周目の始まり）、鍵を押すとそのノートが出る"),
                    uk.isVisible() && uk.getBounds() == kb.getBounds() && periods && hit == 70 && pressed && released
                        && uk.getLowestKey() <= 60 && uk.getLowestKey() + uk.visibleKeys() > 60,
                    TuningKeys::describe (ui, 70) + " / " + juce::String (uk.visibleKeys()) + U (" 鍵見える"));
            e->setMiniKeyboardShown (false);
            const bool hiddenWithKeyboard = ! uk.isVisible();
            e->setMiniKeyboardShown (true);
            report (U ("Mini Keyboard を隠すと 1 列の鍵盤も隠れ、出すと戻る"), hiddenWithKeyboard && uk.isVisible(), "");
            fm.setTuning (Settings(), err);
            e->refreshKeyboardForTest();
            report (U ("12 平均律に戻すと 1 列の鍵盤は消える"), ! uk.isVisible(), "");
        }
        fm.editorBeingDeleted (ed.get());
        ed.reset();
        Settings just;
        just.preset = "just";
        fm.setTuning (just, err);
        snapshot (fm, outDir, "keyboard_just", 2);
        Settings e19;
        e19.preset = "19edo";
        fm.setTuning (e19, err);
        snapshot (fm, outDir, "keyboard_19edo", 2);
        fm.setTuning (Settings(), err);
        fm.miniKeyboardShown = kbWas;
        fm.editorPage = 0;
    }

    // 8r) MPE（チャンネル 1 = 全体用、2〜16 = 1 音ずつ用）
    {
        // events: {ブロック番号, メッセージ}。seconds 秒ぶんの左チャンネル。最後に全部の音を止める
        auto renderEvents = [&] (double seconds, std::vector<std::pair<int, juce::MidiMessage>> events)
        {
            renderNotes (fm, {}, 0.0, 0.2);
            std::vector<float> x;
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf (2, kBlock);
            const int blocks = (int) (seconds * kSr / kBlock);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                for (auto& [blk, m] : events)  // 同じブロックのものはブロックの頭に、並べた順で
                    if (blk == b)
                        midi.addEvent (m, 0);
                buf.clear();
                fm.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i)
                    x.push_back (buf.getSample (0, i));
            }
            juce::MidiBuffer off;
            for (int ch = 1; ch <= 16; ++ch)
            {
                off.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
                off.addEvent (juce::MidiMessage::pitchWheel (ch, 8192), 0);
                off.addEvent (juce::MidiMessage::channelPressureChange (ch, 0), 0);
                off.addEvent (juce::MidiMessage::controllerEvent (ch, 74, 64), 0);
            }
            juce::AudioBuffer<float> b2 (2, kBlock);
            b2.clear();
            fm.processBlock (b2, off);
            renderNotes (fm, {}, 0.0, 0.3);
            return x;
        };
        auto freqOf = [] (const std::vector<float>& x)
        {
            float peak = 0.0f;
            for (auto v : x)
                peak = std::max (peak, std::abs (v));
            double first = -1.0, last = -1.0;
            int count = 0;
            bool armed = false;
            for (size_t i = (size_t) (0.1 * kSr); i < x.size() - (size_t) (0.05 * kSr); ++i)
            {
                if (x[i] < -0.3f * peak)
                    armed = true;
                if (armed && x[i - 1] < 0.0f && x[i] >= 0.0f)
                {
                    armed = false;
                    const double t = ((double) i - 1.0 + x[i - 1] / (x[i - 1] - x[i])) / kSr;
                    if (first < 0.0)
                        first = t;
                    else
                        ++count;
                    last = t;
                }
            }
            return count > 0 ? count / (last - first) : 0.0;
        };
        auto rmsOf = [] (const std::vector<float>& x)
        {
            double e = 0.0;
            for (size_t i = (size_t) (0.1 * kSr); i < x.size(); ++i)
                e += (double) x[i] * x[i];
            return std::sqrt (e / (double) (x.size() - (size_t) (0.1 * kSr)));
        };
        auto brightness = [] (const std::vector<float>& x)
        {
            double e = 0.0, d = 0.0;
            for (size_t i = (size_t) (0.1 * kSr) + 1; i < x.size(); ++i)
            {
                e += (double) x[i] * x[i];
                d += (double) (x[i] - x[i - 1]) * (x[i] - x[i - 1]);
            }
            return e > 0.0 ? std::sqrt (d / e) : 0.0;
        };
        using M = juce::MidiMessage;
        const auto on = [] (int ch) { return M::noteOn (ch, 69, (juce::uint8) 100); };

        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "feedback", 0.0f);
        setParamValue (fm, "op1_osc", 1.0f);
        for (const char* off : { "op2_on", "op3_on", "op4_on", "op5_on", "op6_on" })
            setParamValue (fm, off, 0.0f);

        // ピッチベンド
        setParamValue (fm, "mpe", 1.0f);
        const int wheel = 8192 + 341;  // 1 音ずつの幅 48 半音で約 +2 半音
        const double expectNote = 440.0 * std::exp2 ((wheel - 8192) / 8192.0 * 48.0 / 12.0);
        const double fOther = freqOf (renderEvents (0.8, { { 0, M::pitchWheel (3, wheel) }, { 0, on (2) } }));
        const double fOwn = freqOf (renderEvents (0.8, { { 0, M::pitchWheel (2, wheel) }, { 0, on (2) } }));
        const double fMaster = freqOf (renderEvents (0.8, { { 0, on (2) }, { 2, M::pitchWheel (1, 16383) } }));
        const double expectMaster = 440.0 * std::exp2 (8191.0 / 8192.0 * 2.0 / 12.0);
        report (U ("MPE のベンド: 別のチャンネルのベンドは掛からず、その音のチャンネルは 48 半音の幅、全体用（1）は Bend Range の幅で掛かる"),
                std::abs (fOther / 440.0 - 1.0) < 0.001 && std::abs (fOwn / expectNote - 1.0) < 0.001 && std::abs (fMaster / expectMaster - 1.0) < 0.001,
                juce::String (fOther, 2) + " / " + juce::String (fOwn, 2) + " (" + juce::String (expectNote, 2) + ") / " + juce::String (fMaster, 2) + " ("
                    + juce::String (expectMaster, 2) + ") Hz");
        // 2 音を同時に: A3（ch2）だけをベンドすると、A3 だけ約 2 半音上がり、A4（ch3）はそのまま
        {
            auto power = [] (const std::vector<float>& x, double hz)
            {
                const double w = juce::MathConstants<double>::twoPi * hz / kSr;
                double re = 0.0, im = 0.0;
                for (size_t i = (size_t) (0.1 * kSr); i < x.size(); ++i)
                {
                    re += x[i] * std::cos (w * (double) i);
                    im += x[i] * std::sin (w * (double) i);
                }
                return std::sqrt (re * re + im * im);
            };
            const auto two = renderEvents (0.8, { { 0, M::pitchWheel (2, wheel) }, { 0, M::noteOn (2, 57, (juce::uint8) 100) }, { 0, on (3) } });
            const double bent = 220.0 * std::exp2 ((wheel - 8192) / 8192.0 * 48.0 / 12.0);
            const double pBent = power (two, bent), p220 = power (two, 220.0), p440 = power (two, 440.0), p494 = power (two, 493.88);
            report (U ("MPE: 2 音を同時に鳴らし、ch2 の音だけをベンドすると、その音だけ上がる（もう一方はそのまま）"),
                    pBent > p220 * 20.0 && p440 > p494 * 20.0,
                    juce::String (bent, 2) + " Hz: " + juce::String (pBent, 0) + " / 220 Hz: " + juce::String (p220, 0) + U ("、440 Hz: ") + juce::String (p440, 0)
                        + " / 493.88 Hz: " + juce::String (p494, 0));
        }
        setParamValue (fm, "mpe", 0.0f);
        const double fOff = freqOf (renderEvents (0.8, { { 0, M::pitchWheel (2, wheel) }, { 0, on (2) } }));
        const double expectOff = 440.0 * std::exp2 ((wheel - 8192) / 8192.0 * 2.0 / 12.0);
        report (U ("MPE Off: 今までどおり Bend Range（2 半音）の幅"), std::abs (fOff / expectOff - 1.0) < 0.001,
                juce::String (fOff, 2) + " / " + juce::String (expectOff, 2) + " Hz");

        // プレッシャー: AT Amp 99・AMS 3 で、その音のチャンネルのプレッシャーだけ音量が揺れて下がる
        setParamValue (fm, "mpe", 1.0f);
        setParamValue (fm, "op1_ams", 3.0f);
        setParamValue (fm, "atAmp", 99.0f);
        setParamValue (fm, "lfoWave", (float) DX7Lfo::square);
        setParamValue (fm, "lfoSpeed", 70.0f);
        const double rNone = rmsOf (renderEvents (0.8, { { 0, on (2) }, { 2, M::channelPressureChange (3, 127) } }));
        const double rOwn = rmsOf (renderEvents (0.8, { { 0, on (2) }, { 2, M::channelPressureChange (2, 127) } }));
        report (U ("MPE のプレッシャー: その音のチャンネルだけに掛かる（AT Amp、四角い LFO で半分の時間が消えて約 −3 dB）"), rOwn < rNone * 0.85,
                juce::String (juce::Decibels::gainToDecibels (rOwn / rNone), 1) + " dB");
        setParamValue (fm, "op1_ams", 0.0f);
        setParamValue (fm, "atAmp", 0.0f);

        // スライド: OP2 が OP1 を変調。Slide 99 で CC74 127 は明るく、0 は暗く、64 は変わらない
        setParamValue (fm, "op2_on", 1.0f);
        setParamValue (fm, "op2_osc", 1.0f);
        setParamValue (fm, "op2_level", 70.0f);
        setParamValue (fm, "mpeSlide", 99.0f);
        const auto base = renderEvents (0.6, { { 0, on (2) } });
        const auto neutral = renderEvents (0.6, { { 0, M::controllerEvent (2, 74, 64) }, { 0, on (2) } });
        const auto otherCh = renderEvents (0.6, { { 0, M::controllerEvent (3, 74, 127) }, { 0, on (2) } });
        const auto bright = renderEvents (0.6, { { 0, M::controllerEvent (2, 74, 127) }, { 0, on (2) } });
        const auto dark = renderEvents (0.6, { { 0, M::controllerEvent (2, 74, 0) }, { 0, on (2) } });
        float dN = 0.0f, dO = 0.0f;
        for (size_t i = 0; i < base.size(); ++i)
        {
            dN = std::max (dN, std::abs (base[i] - neutral[i]));
            dO = std::max (dO, std::abs (base[i] - otherCh[i]));
        }
        const bool same = dN == 0.0f && dO == 0.0f;
        report (U ("MPE のスライド: その音のチャンネルの CC74 で 127 は明るく、0 は暗く、64・別のチャンネルは変わらない"),
                same && brightness (bright) > brightness (base) * 1.2 && brightness (dark) < brightness (base) * 0.9,
                juce::String (brightness (dark), 3) + " / " + juce::String (brightness (base), 3) + " / " + juce::String (brightness (bright), 3));
        setParamValue (fm, "mpe", 0.0f);
        const auto offBright = renderEvents (0.6, { { 0, M::controllerEvent (5, 74, 127) }, { 0, on (1) } });
        report (U ("MPE Off でも CC74 で Slide が効く（どのチャンネルでも全部の音に）"), brightness (offBright) > brightness (base) * 1.2, "");
        setParamValue (fm, "mpeSlide", 0.0f);

        // MCM（チャンネル 1 の RPN 6）で自動で On / Off
        auto sendMcm = [&] (int members)
        {
            juce::MidiBuffer m;
            m.addEvent (M::controllerEvent (1, 101, 0), 0);
            m.addEvent (M::controllerEvent (1, 100, 6), 1);
            m.addEvent (M::controllerEvent (1, 6, members), 2);
            juce::AudioBuffer<float> b (2, kBlock);
            b.clear();
            fm.processBlock (b, m);
            fm.applyPendingProgram();  // 後回しにした処理（MCM の反映も）をすぐ行う
            return fm.apvts.getRawParameterValue ("mpe")->load();
        };
        const float afterOn = sendMcm (15), afterOff = sendMcm (0);
        report (U ("MPE の設定のメッセージ（MCM）を受けると自動で On、0 で Off"), afterOn == 1.0f && afterOff == 0.0f, "");

        // 保存: MPE と MPE Bend はプロジェクト（音色に入れない、Init で変わらない）、Slide は音色
        setParamValue (fm, "mpe", 1.0f);
        setParamValue (fm, "mpeBend", 24.0f);
        setParamValue (fm, "mpeSlide", 40.0f);
        juce::String msg;
        const auto mf = outDir.getChildFile ("test_mpe.hfm");
        VoiceFile::Info mi;
        mi.name = "Mpe";
        fm.saveVoice (mf, mi, msg);
        const auto json = mf.loadFileAsString();
        fm.initVoice();
        const bool initKeeps = fm.apvts.getRawParameterValue ("mpe")->load() == 1.0f && fm.apvts.getRawParameterValue ("mpeBend")->load() == 24.0f
                               && fm.apvts.getRawParameterValue ("mpeSlide")->load() == 0.0f;
        fm.loadVoice (mf, msg);
        report (U ("MPE と MPE Bend は音色に入らず Init でも変わらない。Slide は音色に保存"),
                ! json.contains ("\"mpe\"") && ! json.contains ("mpeBend") && json.contains ("mpeSlide") && initKeeps
                    && fm.apvts.getRawParameterValue ("mpeSlide")->load() == 40.0f,
                "");

        // 画面
        std::unique_ptr<juce::AudioProcessorEditor> ed { fm.createEditorIfNeeded() };
        if (auto* e = dynamic_cast<DiapasonEditor*> (ed.get()))
        {
            e->setPage (2);
            e->refreshForTest();
            juce::StringArray ids;
            bool clear = true;
            Knob* bend = nullptr;
            for (auto* c : e->getContent().getChildren())
                if (auto* k = dynamic_cast<Knob*> (c); k != nullptr && k->isVisible())
                {
                    if (k->getParamId().startsWith ("mpe"))
                        ids.add (k->getParamId());
                    if (k->getParamId() == "mpeBend")
                        bend = k;
                    for (auto* c2 : e->getContent().getChildren())
                        if (c2 != c && dynamic_cast<Knob*> (c2) != nullptr && c2->isVisible() && c2->getBounds().intersects (c->getBounds()))
                            clear = false;
                }
            const bool brightWhenOn = bend != nullptr && bend->getAlpha() > 0.9f;
            setParamValue (fm, "mpe", 0.0f);
            e->refreshForTest();
            report (U ("CONTROLLERS の段に MPE・MPE Bend・Slide。重ならず、MPE が Off なら MPE Bend は薄い"),
                    ids.size() == 3 && clear && brightWhenOn && bend->getAlpha() < 0.5f, ids.joinIntoString (", "));
        }
        fm.editorBeingDeleted (ed.get());
        ed.reset();
        setParamValue (fm, "mpe", 1.0f);
        snapshot (fm, outDir, "voice_mpe", 2);
        setParamValue (fm, "mpe", 0.0f);
        setParamValue (fm, "mpeBend", 48.0f);
        fm.editorPage = 0;
        fm.initVoice();
        fm.clearHistory();
    }

    // 8t) MPE: 全体用チャンネル（1）のサステインペダルが、1 音ずつのチャンネルの音にも効く
    {
        // ペダル → ch2 で押す → 0.3 s で離す → 0.8 s でペダルを離す。0.5〜0.7 s と 1.0〜1.2 s の大きさ
        auto run = [&] (bool mpe, int pedalCh, bool mono)
        {
            fm.initVoice();
            setParamValue (fm, "mpe", mpe ? 1.0f : 0.0f);
            setParamValue (fm, "playMode", mono ? 1.0f : 0.0f);
            renderNotes (fm, {}, 0.0, 0.1);
            const int blocks = (int) (1.3 * kSr / kBlock);
            std::vector<float> x;
            juce::AudioBuffer<float> buf (2, kBlock);
            juce::MidiBuffer midi;
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                const double t = (double) b * kBlock / kSr, t1 = (double) (b + 1) * kBlock / kSr;
                if (b == 0)
                {
                    midi.addEvent (juce::MidiMessage::controllerEvent (pedalCh, 64, 127), 0);
                    midi.addEvent (juce::MidiMessage::noteOn (2, 60, (juce::uint8) 100), 0);
                }
                if (t <= 0.3 && t1 > 0.3)
                    midi.addEvent (juce::MidiMessage::noteOff (2, 60), 0);
                if (t <= 0.8 && t1 > 0.8)
                    midi.addEvent (juce::MidiMessage::controllerEvent (pedalCh, 64, 0), 0);
                buf.clear();
                fm.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i)
                    x.push_back (buf.getSample (0, i));
            }
            auto rmsOf = [&] (double a, double b)
            {
                double sum = 0.0;
                const int i0 = (int) (a * kSr), i1 = (int) (b * kSr);
                for (int i = i0; i < i1; ++i)
                    sum += (double) x[(size_t) i] * x[(size_t) i];
                return std::sqrt (sum / (i1 - i0));
            };
            const auto r = std::make_pair (rmsOf (0.5, 0.7), rmsOf (1.0, 1.2));
            fm.initVoice();
            setParamValue (fm, "mpe", 0.0f);
            setParamValue (fm, "playMode", 0.0f);
            renderNotes (fm, {}, 0.0, 0.1);
            return r;
        };
        const auto mpePoly = run (true, 1, false), mpeMono = run (true, 1, true), offOther = run (false, 1, false), offSame = run (false, 2, false);
        auto held = [] (std::pair<double, double> r) { return r.first > 0.01 && r.second < 1.0e-4; };
        report (U ("MPE: チャンネル 1 のペダルで、チャンネル 2 の音が離鍵後も鳴り続け、ペダルを離すと止まる（Poly・Mono）。MPE Off は今までどおりチャンネルごと"),
                held (mpePoly) && held (mpeMono) && offOther.first < 1.0e-4 && held (offSame),
                "MPE " + juce::String (mpePoly.first, 3) + "/" + juce::String (mpePoly.second, 5) + "  Mono " + juce::String (mpeMono.first, 3)
                    + "  Off ch1 " + juce::String (offOther.first, 5) + "  Off ch2 " + juce::String (offSame.first, 3));
    }

    // 8u) 極端な音律ファイルでも、鍵盤の周波数は 1 Hz〜20 kHz、出力は壊れない。基準の周波数が範囲外の .kbm は断る
    {
        using namespace Tuning;
        juce::String err;
        Settings wide;
        wide.preset = "file";
        wide.sclText = "wide\n2\n50000.0\n100000.0\n";
        wide.sclName = "wide.scl";
        const bool loaded = fm.setTuning (wide, err);
        const auto& t = fm.getTuningTable();
        bool inRange = true;
        for (int k = 0; k < 128; ++k)
            inRange = inRange && std::isfinite (t.hz[(size_t) k]) && t.hz[(size_t) k] >= 1.0 && t.hz[(size_t) k] <= 20000.0;
        fm.initVoice();
        const auto buf = renderNotes (fm, { 0, 30, 60, 90, 127 }, 0.3, 0.1);
        bool finite = true;
        for (int i = 0; i < buf.getNumSamples(); ++i)
            finite = finite && std::isfinite (buf.getSample (0, i));
        Settings badRef;
        badRef.preset = "file";
        badRef.sclText = "12\n12\n";
        for (int i = 1; i <= 12; ++i)
            badRef.sclText << juce::String (100.0 * i, 1) << "\n";
        badRef.kbmText = "0\n0\n127\n60\n69\n50000\n0\n";
        juce::String refErr;
        const bool refRejected = ! fm.setTuning (badRef, refErr);
        Settings badCents = badRef;
        badCents.kbmText.clear();
        badCents.sclText = "bad\n1\n" + juce::String::repeatedString ("9", 400) + ".0\n";
        juce::String centsErr;
        const bool centsRejected = ! fm.setTuning (badCents, centsErr);
        report (U ("極端な .scl（1 周 100000 セント）でも鍵盤は 1 Hz〜20 kHz、出力は壊れない。基準 50 kHz の .kbm と無限大のセントは断る"),
                loaded && inRange && finite && refRejected && centsRejected,
                err + " / " + refErr + " / " + centsErr + " / C3 " + juce::String (t.hz[60], 1) + " Hz");

        // 古い表は直近 3 つまで（今の表と合わせて 4 つ）。最後に選んだ音律で鳴る
        Settings just;
        just.preset = "just";
        for (int i = 0; i < 10; ++i)
            fm.setTuning (i % 2 == 0 ? wide : just, err);
        const bool few = fm.getNumTuningTablesForTest() <= DiapasonProcessor::kKeptTuningTables;
        const bool current = std::abs (fm.getTuningTable().hz[64] - 330.0) < 0.01;  // 純正律（主音 C）の E = 440 × 3/4
        report (U ("音律を 10 回切り替えても、表は 4 つまで、今の音律の値"), few && current,
                juce::String ((int) fm.getNumTuningTablesForTest()) + U (" 個 / E3 ") + juce::String (fm.getTuningTable().hz[64], 2) + " Hz");
        fm.setTuning (Settings(), err);
    }

    // 9) 元に戻す / やり直し
    {
        fm.initVoice();
        fm.clearHistory();
        auto* level = fm.apvts.getParameter ("op1_level");
        const float before = level->getValue();
        auto gesture = [] (juce::RangedAudioParameter* p, float v)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (v);
            p->endChangeGesture();
        };
        gesture (level, before);  // 触っただけ
        report (U ("値が変わらない操作は履歴に残さない"), ! fm.canUndo(), "");
        gesture (level, 0.25f);
        const float changed = level->getValue();  // 整数のつまみなので目盛りに丸まる
        gesture (fm.apvts.getParameter ("feedback"), 1.0f);
        const bool can = fm.canUndo() && ! fm.canRedo();
        fm.undo();
        const bool fbBack = std::abs (raw ("feedback")) < 0.01f && std::abs (level->getValue() - changed) < 1.0e-4f;
        fm.undo();
        report (U ("つまみの操作を 1 回ずつ戻す"), can && fbBack && std::abs (level->getValue() - before) < 1.0e-4f
                    && ! fm.canUndo() && fm.canRedo() && ! fm.isVoiceModified(),
                juce::String (level->getValue(), 3));
        fm.redo();
        report (U ("やり直し"), std::abs (level->getValue() - changed) < 1.0e-4f && fm.canUndo() && fm.canRedo() && fm.isVoiceModified(), "");

        fm.initVoice();
        fm.clearHistory();
        fm.loadVoice (file, msg);
        const auto loadedName = fm.getVoiceInfo().name;
        const auto loadedAlg = raw ("algorithm");
        fm.undo();
        report (U ("音色の読み込みを戻すと、値と音色名・ファイルも戻る"),
                fm.getVoiceInfo().name == "Init" && fm.getVoiceFile() == juce::File() && std::abs (raw ("algorithm") - 1.0f) < 0.01f && ! fm.isVoiceModified(),
                fm.getVoiceInfo().name + " / " + juce::String (raw ("algorithm")));
        fm.redo();
        report (U ("音色の読み込みをやり直す"), fm.getVoiceInfo().name == loadedName && fm.getVoiceFile() == file
                    && std::abs (raw ("algorithm") - loadedAlg) < 0.01f && ! fm.isVoiceModified(),
                fm.getVoiceInfo().name);
        fm.undo();
        gesture (level, 0.5f);
        report (U ("戻したあとに操作すると、やり直しは消える"), ! fm.canRedo() && fm.canUndo(), "");
        snapshot (fm, outDir, "voice_undo");       // Undo / Redo のボタン（戻せる状態）
        snapshot (fm, outDir, "voice_modpage", 2); // BEND / MOD WHEEL と PLAY の欄
        snapshot (fm, outDir, "voice_fxpage", 5);  // Effects ページ
        fm.initVoice();
        fm.clearHistory();
    }

    std::cout << file.loadFileAsString().substring (0, 400) << "...\n";
    return ok;
}

// ライブラリー（音色フォルダーの一覧・絞り込み・Library ページ）の検査。仮のフォルダーを使う
bool libraryTest (DiapasonProcessor& fm, const juce::File& outDir)
{
    bool ok = true;
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    auto report = [&] (const juce::String& name, bool pass, const juce::String& detail)
    {
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << name << ": " << detail << "\n";
    };
    const auto root = outDir.getChildFile ("library");
    root.deleteRecursively();
    root.createDirectory();
    VoiceFile::folderOverride() = root;

    struct V { const char* path; const char* name; const char* category; std::vector<const char*> tags; const char* comment; };
    const V voices[] = {
        { "Soft Brass.hfm",              "Soft Brass",  "Brass", { "Bright", "Fat" }, "" },
        { "Brass/Big Brass.hfm",         "Big Brass",   "Brass", { "Fat" }, "ユニゾン強め" },
        { "Brass/old/Old Brass.hfm",     "Old Brass",   "Brass", { "WIP" }, "" },
        { "Pads/Warm Pad.hfm",           "Warm Pad",    "Pad",   { "Warm", "Slow Attack" }, "" },
        { "Pads/Glass Pad.hfm",          "Glass Pad",   "Pad",   { "Bright", "Metallic", "自作タグ" }, "" },
        { "Keys/E.Piano 1.hfm",          "E.Piano 1",   "E.Piano", { "Bright" }, "DX7 ROM1A から" },
        { "Keys/E.Piano 10.hfm",         "E.Piano 10",  "E.Piano", {}, "" },
        { "Keys/E.Piano 2.hfm",          "E.Piano 2",   "E.Piano", {}, "" },
    };
    juce::String msg;
    for (const auto& v : voices)
    {
        fm.initVoice();
        VoiceFile::Info info;
        info.name = U (v.name);
        info.category = v.category;
        for (auto* t : v.tags)
            info.tags.add (U (t));
        info.comment = U (v.comment);
        fm.saveVoice (root.getChildFile (U (v.path)), info, msg);
    }
    root.getChildFile ("Empty").createDirectory();
    root.getChildFile ("Pads/broken.hfm").replaceWithText ("{ broken");
    root.getChildFile ("Pads/readme.txt").replaceWithText ("not a voice");

    const auto c = VoiceLibrary::scan (root);
    report (U ("音色の数（読めないものは除く）"), c.entries.size() == 8 && c.unreadable == 1,
            juce::String ((int) c.entries.size()) + U (" 個, 読めない ") + juce::String (c.unreadable));
    report (U ("バンク = 直下のフォルダー（空も含む）"), c.banks == juce::StringArray { "Brass", "Empty", "Keys", "Pads" },
            c.banks.joinIntoString (","));
    auto find = [&] (const char* name) -> const VoiceLibrary::Entry*
    {
        for (const auto& e : c.entries)
            if (e.info.name == name)
                return &e;
        return nullptr;
    };
    report (U ("下の階層は一番上のバンクに"), find ("Old Brass") != nullptr && find ("Old Brass")->bank == "Brass", "");
    report (U ("直下は未分類"), find ("Soft Brass") != nullptr && find ("Soft Brass")->bank.isEmpty(), "");

    auto names = [&] (const VoiceLibrary::Filter& f, VoiceLibrary::SortColumn col = VoiceLibrary::SortColumn::name, bool fwd = true)
    {
        std::vector<const VoiceLibrary::Entry*> list;
        for (const auto& e : c.entries)
            if (f.matches (e))
                list.push_back (&e);
        VoiceLibrary::sort (list, col, fwd);
        juce::StringArray n;
        for (auto* e : list)
            n.add (e->info.name);
        return n;
    };
    VoiceLibrary::Filter f;
    f.allBanks = false;
    f.bank = "Keys";
    report (U ("バンクで絞る＋名前順（数字は自然な順）"), names (f) == juce::StringArray { "E.Piano 1", "E.Piano 2", "E.Piano 10" }, names (f).joinIntoString (","));
    f = {};
    f.categories = { "Pad", "Brass" };
    report (U ("カテゴリーはどれか"), names (f).size() == 5, names (f).joinIntoString (","));
    f = {};
    f.tags = { "Bright", "Metallic" };
    report (U ("タグは全部を含む"), names (f) == juce::StringArray { "Glass Pad" }, names (f).joinIntoString (","));
    f = {};
    f.text = "rom1a";
    report (U ("検索はメモも対象・大文字小文字を区別しない"), names (f) == juce::StringArray { "E.Piano 1" }, names (f).joinIntoString (","));
    f = {};
    report (U ("カテゴリーで並べ替え（逆順）"), names (f, VoiceLibrary::SortColumn::category, false)[0] == "Warm Pad"
                                                   || names (f, VoiceLibrary::SortColumn::category, false)[0] == "Glass Pad",
            names (f, VoiceLibrary::SortColumn::category, false).joinIntoString (","));

    // Library ページ: 一覧から選ぶと読み込む。編集中なら確認を出す
    fm.initVoice();
    std::unique_ptr<juce::AudioProcessorEditor> editor { fm.createEditorIfNeeded() };
    auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
    ed.setPage (4);
    auto& lib = ed.getLibrary();
    report (U ("ページを開くと一覧を読む"), lib.getNumShown() == 8, juce::String (lib.getNumShown()));
    lib.moveSelection (1);  // 先頭の音色（Big Brass）
    report (U ("選ぶと読み込む"), fm.getVoiceInfo().name == "Big Brass" && ! lib.isConfirmShowing(), fm.getVoiceInfo().name);
    setParamValue (fm, "op1_r1", 3.0f);
    lib.moveSelection (1);
    report (U ("編集中なら確認を出し、まだ読み込まない"), lib.isConfirmShowing() && fm.getVoiceInfo().name == "Big Brass", "");
    auto png = outDir.getChildFile ("editor_library_confirm.png");
    png.deleteFile();
    if (auto os = png.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
    std::cout << "PNG: " << png.getFullPathName() << "\n";
    lib.onConfirmCancel();

    // Init / Open / .syx の音色でも、編集中なら確認を出す
    auto& confirm = ed.getConfirmDialog();
    auto r1 = [&] { return fm.apvts.getRawParameterValue ("op1_r1")->load(); };
    ed.setPage (0);
    ed.initVoiceWithConfirm();
    report (U ("Init: 確認を出し、まだ初期化しない"), confirm.isVisible() && fm.getVoiceInfo().name == "Big Brass", "");
    png = outDir.getChildFile ("editor_confirm.png");
    png.deleteFile();
    if (auto os = png.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
    std::cout << "PNG: " << png.getFullPathName() << "\n";
    confirm.cancel();
    report (U ("Init: キャンセルなら編集中のまま"), ! confirm.isVisible() && fm.getVoiceInfo().name == "Big Brass" && fm.isVoiceModified(), "");
    ed.initVoiceWithConfirm();
    confirm.pressDiscard();
    report (U ("Init: 破棄なら初期化"), fm.getVoiceInfo().name == "Init" && ! fm.isVoiceModified(), fm.getVoiceInfo().name);

    const auto bigBrass = root.getChildFile ("Brass/Big Brass.hfm");
    ed.openVoiceWithConfirm (bigBrass);
    report (U ("Open: 編集していなければすぐ開く"), ! confirm.isVisible() && fm.getVoiceInfo().name == "Big Brass", "");
    setParamValue (fm, "op1_r1", 7.0f);
    ed.openVoiceWithConfirm (root.getChildFile ("Pads/Warm Pad.hfm"));
    report (U ("Open: 確認を出す"), confirm.isVisible() && fm.getVoiceInfo().name == "Big Brass", "");
    confirm.pressSave();
    report (U ("Open: 保存してから開く"), fm.getVoiceInfo().name == "Warm Pad" && ! fm.isVoiceModified(), fm.getVoiceInfo().name);
    fm.loadVoice (bigBrass, msg);
    report (U ("Open: 元のファイルに上書きされている"), std::abs (r1() - 7.0f) < 0.01f, juce::String (r1()));

    juce::MemoryBlock mb;
    juce::File::getCurrentWorkingDirectory().getChildFile ("presets/OB8_Brass.syx").loadFileAsData (mb);
    fm.loadSyx (mb, "OB8", msg);
    ed.chooseBankVoice (0);
    report (U (".syx: 編集していなければすぐ切り替える"), ! confirm.isVisible() && fm.getBankVoiceIndex() == 0, juce::String (fm.getBankVoiceIndex()));
    setParamValue (fm, "op1_r1", 5.0f);
    ed.chooseBankVoice (1);
    report (U (".syx: 確認を出す"), confirm.isVisible() && fm.getBankVoiceIndex() == 0, "");
    confirm.cancel();
    report (U (".syx: キャンセルなら元の音色のまま"), fm.getBankVoiceIndex() == 0 && fm.isVoiceModified(), "");
    ed.chooseBankVoice (1);
    confirm.pressSave();  // ファイルがないので「名前を付けて保存」を開く
    ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));  // それもやめる
    report (U (".syx: 保存をやめたら切り替えない"), ! confirm.isVisible() && fm.getBankVoiceIndex() == 0 && fm.isVoiceModified(), "");
    ed.chooseBankVoice (1);
    confirm.pressDiscard();
    report (U (".syx: 破棄なら切り替える"), fm.getBankVoiceIndex() == 1 && ! fm.isVoiceModified(), juce::String (fm.getBankVoiceIndex()));

    {
        // Factory の音色: 上書き保存は「名前を付けて保存」を開き、更新で上書きされることを知らせる
        const auto factoryFile = FactoryVoices::folder().getChildFile ("Factory Test.hfm");
        VoiceFile::Info fi;
        fi.name = "Factory Test";
        fm.saveVoice (factoryFile, fi, msg);
        const auto before = factoryFile.loadFileAsString();
        fm.loadVoice (factoryFile, msg);
        setParamValue (fm, "op1_r1", 4.0f);
        auto& saveDlg = ed.getSaveDialog();
        ed.saveVoice();
        const bool asked = saveDlg.isVisible() && saveDlg.getWarningText().contains ("Factory")
                           && factoryFile.loadFileAsString() == before;
        const auto warning = saveDlg.getWarningText();
        png = outDir.getChildFile ("editor_factory_save.png");
        png.deleteFile();
        if (auto os = png.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
        std::cout << "PNG: " << png.getFullPathName() << "\n";
        ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
        ed.openVoiceWithConfirm (bigBrass);
        confirm.pressSave();  // 「保存してから開く」も、Factory には上書きしない
        const bool viaConfirm = saveDlg.isVisible() && factoryFile.loadFileAsString() == before && fm.getVoiceInfo().name == "Factory Test";
        ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
        report (U ("Factory の音色の上書き保存は「名前を付けて保存」を開き、Factory は更新で上書きされると知らせる（確認の「保存して…」も同じ）"),
                asked && viaConfirm && ! saveDlg.isVisible(), warning);
        fm.loadVoice (bigBrass, msg);
        setParamValue (fm, "op1_r1", 6.0f);
        ed.saveVoice();
        report (U ("Factory 以外の音色はそのまま上書き保存"), ! saveDlg.isVisible() && ! fm.isVoiceModified(), "");
        FactoryVoices::folder().deleteRecursively();
    }

    fm.editorBeingDeleted (editor.get());
    editor.reset();

    fm.initVoice();
    fm.loadVoice (root.getChildFile ("Pads/Glass Pad.hfm"), msg);
    snapshot (fm, outDir, "library", 4);
    VoiceFile::folderOverride() = juce::File();
    return ok;
}

// 整理画面（バンク間の移動・コピー、一括設定、削除、バンク・タグ候補の管理）の検査
bool organizerTest (DiapasonProcessor& fm, const juce::File& outDir)
{
    bool ok = true;
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    auto report = [&] (const juce::String& name, bool pass, const juce::String& detail)
    {
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << name << ": " << detail << "\n";
    };
    const auto root = outDir.getChildFile ("organizer");
    root.deleteRecursively();
    root.createDirectory();
    VoiceFile::folderOverride() = root;
    VoiceLibrary::trashFunction() = [] (const juce::File& f) { return f.deleteFile(); };

    juce::String msg;
    auto make = [&] (const char* path, const char* name, std::vector<const char*> tags)
    {
        fm.initVoice();
        VoiceFile::Info info;
        info.name = U (name);
        for (auto* t : tags)
            info.tags.add (U (t));
        fm.saveVoice (root.getChildFile (U (path)), info, msg);
    };
    make ("A/One.hfm", "One", { "Bright" });
    make ("A/Two.hfm", "Two", { "Bright", "Fat" });
    make ("B/One.hfm", "One", {});
    make ("Loose.hfm", "Loose", {});
    fm.initVoice();
    fm.loadVoice (root.getChildFile ("A/One.hfm"), msg);
    setParamValue (fm, "op1_r1", 11.0f);  // 編集中のまま整理しても、編集中のまま
    std::unique_ptr<juce::AudioProcessorEditor> editor { fm.createEditorIfNeeded() };
    auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
    ed.setPage (4);
    auto& lib = ed.getLibrary();
    lib.setOrganizing (true);
    auto& org = lib.getOrganizer();
    auto& L = org.getLeft();
    auto& R = org.getRight();
    auto& prompt = org.getPrompt();
    report (U ("整理画面: 最初は左 = 1 つ目、右 = 2 つ目のバンク"), L.bank == "A" && R.bank == "B", L.bank + " / " + R.bank);

    L.selectByName ({ "Two" });
    org.transferSelection (L, false);
    report (U ("コピー →"), R.names() == juce::StringArray { "One", "Two" } && L.names() == juce::StringArray { "One", "Two" }, R.names().joinIntoString (","));

    L.selectByName ({ "One" });
    org.transferSelection (L, false);
    report (U ("同じ名前があれば確認"), prompt.isVisible(), prompt.getText());
    prompt.press (0);  // 番号を付ける
    juce::StringArray rn = R.names();
    VoiceFile::Info info;
    VoiceFile::readInfo (root.getChildFile ("B/One 2.hfm"), info);
    report (U ("番号を付けてコピー（ファイル内の名前も）"), rn == juce::StringArray { "One", "One 2", "Two" } && info.name == "One 2", rn.joinIntoString (","));

    L.selectByName ({ "One" });
    org.transferSelection (L, true);
    prompt.press (1);  // 上書き
    VoiceFile::readInfo (root.getChildFile ("B/One.hfm"), info);
    report (U ("上書きで移動（今の音色のつながりも移る）"), L.names() == juce::StringArray { "Two" } && info.tags.contains ("Bright")
                && fm.getVoiceFile() == root.getChildFile ("B/One.hfm") && fm.isVoiceModified(),
            fm.getVoiceFile().getRelativePathFrom (root));

    R.selectByName ({ "One", "Two" });
    org.setCategoryForSelection ("Brass");
    org.addTagToSelection ("Hard");
    org.removeTagFromSelection ("Bright");
    VoiceFile::Info two;
    VoiceFile::readInfo (root.getChildFile ("B/One.hfm"), info);
    VoiceFile::readInfo (root.getChildFile ("B/Two.hfm"), two);
    report (U ("まとめてカテゴリー・タグ"), info.category == "Brass" && two.category == "Brass" && info.tags == juce::StringArray { "Hard" }
                && two.tags == juce::StringArray { "Fat", "Hard" },
            two.tags.joinIntoString (","));
    report (U ("今の音色の情報にも反映"), fm.getVoiceInfo().category == "Brass" && fm.getVoiceInfo().tags.contains ("Hard") && fm.isVoiceModified(), "");
    VoiceFile::Parsed parsed;
    juce::String err;
    report (U ("書き換えてもパラメーターはそのまま読める"), VoiceFile::parse (root.getChildFile ("B/Two.hfm").loadFileAsString(), fm, parsed, err)
                && parsed.missing == 0 && parsed.invalid == 0, err);

    // 同じバンクの間では送らない
    L.setBank ("B");
    L.selectByName ({ "Two" });
    org.transferSelection (L, false);
    org.transferSelection (L, true);
    report (U ("同じバンクの間ではコピー・移動しない"), L.names() == juce::StringArray { "One", "One 2", "Two" } && ! prompt.isVisible(), L.names().joinIntoString (","));
    L.setBank ("A");

    // バンク
    org.createBank (L, "C");
    report (U ("バンクを作る"), root.getChildFile ("C").isDirectory() && L.bank == "C", L.bank);
    org.renameBank (R, "Brass Bank");
    report (U ("バンクの名前を変える（今の音色のつながりも）"), R.bank == "Brass Bank" && ! root.getChildFile ("B").exists()
                && fm.getVoiceFile() == root.getChildFile ("Brass Bank/One.hfm") && fm.getVoiceFile().existsAsFile(),
            fm.getVoiceFile().getRelativePathFrom (root));
    org.askDeleteBank (R);
    report (U ("空でないバンクは削除できない"), prompt.isVisible() && root.getChildFile ("Brass Bank").isDirectory(), prompt.getText());
    prompt.press (0);
    org.askDeleteBank (L);
    prompt.press (0);
    report (U ("空のバンクを削除"), ! root.getChildFile ("C").exists() && L.bank.isEmpty(), "");

    // タグの候補
    org.addTagCandidate (U ("新タグ"));
    report (U ("候補に追加（tags.json）"), VoiceFile::tagCandidates().contains (U ("新タグ")) && VoiceFile::tagFile().existsAsFile(), "");
    const int pos = VoiceFile::tagCandidates().indexOf ("Hard");
    org.askRenameTag ("Hard", U ("固め"));
    report (U ("名前変更は確認を出す"), prompt.isVisible(), prompt.getText());
    prompt.press (0);
    VoiceFile::readInfo (root.getChildFile ("Brass Bank/Two.hfm"), two);
    report (U ("名前変更: 候補の位置はそのまま、ファイルも書き換え"), VoiceFile::tagCandidates().indexOf (U ("固め")) == pos && ! VoiceFile::tagCandidates().contains ("Hard")
                && two.tags == juce::StringArray { "Fat", U ("固め") } && fm.getVoiceInfo().tags.contains (U ("固め")),
            two.tags.joinIntoString (","));
    org.askRenameTag (U ("固め"), "Fat");
    report (U ("既にある名前なら統合の確認"), prompt.isVisible() && prompt.getText().contains (U ("統合")), prompt.getText());
    prompt.press (0);
    VoiceFile::readInfo (root.getChildFile ("Brass Bank/Two.hfm"), two);
    VoiceFile::readInfo (root.getChildFile ("Brass Bank/One.hfm"), info);
    report (U ("統合: 重ならない・候補から消える"), two.tags == juce::StringArray { "Fat" } && info.tags == juce::StringArray { "Fat" }
                && ! VoiceFile::tagCandidates().contains (U ("固め")),
            two.tags.joinIntoString (",") + " / " + info.tags.joinIntoString (","));
    org.askDeleteTag ("Fat");
    prompt.press (0);
    VoiceFile::readInfo (root.getChildFile ("Brass Bank/Two.hfm"), two);
    report (U ("タグを削除（ファイルからも）"), two.tags.isEmpty() && ! VoiceFile::tagCandidates().contains ("Fat"), "");
    const auto before = VoiceFile::tagCandidates();
    org.moveTagCandidate (before[1], -1);
    report (U ("候補の並べ替え"), VoiceFile::tagCandidates()[0] == before[1], VoiceFile::tagCandidates()[0]);

    // 削除
    R.selectByName ({ "One 2" });
    org.askDeleteSelection();
    report (U ("削除は確認を出す"), prompt.isVisible(), prompt.getText());
    prompt.press (2);
    report (U ("やめたら消さない"), root.getChildFile ("Brass Bank/One 2.hfm").existsAsFile(), "");
    R.selectByName ({ "One 2", "One" });
    org.askDeleteSelection();
    prompt.press (0);
    report (U ("削除（今の音色はファイルとのつながりだけ外れる）"), R.names() == juce::StringArray { "Two" } && fm.getVoiceFile() == juce::File()
                && fm.isVoiceModified() && fm.getVoiceInfo().name == "One",
            R.names().joinIntoString (","));

    // 画面
    L.setBank ({});
    L.selectByName ({ "Loose" });
    R.selectByName ({ "Two" });
    auto png = outDir.getChildFile ("editor_organizer.png");
    png.deleteFile();
    if (auto os = png.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
    std::cout << "PNG: " << png.getFullPathName() << "\n";
    org.askRenameTag ("Bright", "Dark");
    png = outDir.getChildFile ("editor_organizer_prompt.png");
    png.deleteFile();
    if (auto os = png.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
    std::cout << "PNG: " << png.getFullPathName() << "\n";
    prompt.cancel();

    fm.editorBeingDeleted (editor.get());
    editor.reset();
    VoiceFile::folderOverride() = juce::File();
    VoiceLibrary::trashFunction() = [] (const juce::File& f) { return f.moveToTrash(); };
    return ok;
}

// .syx の取り込みの検査
// 音色のフォルダーを変える（Library の「フォルダーを変更」）
bool voiceFolderTest (DiapasonProcessor& fm, const juce::File& outDir)
{
    bool ok = true;
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    auto report = [&] (const juce::String& name, bool pass, const juce::String& detail)
    {
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << name << ": " << detail << "\n";
    };
    const auto root = outDir.getChildFile ("voice_folder");
    root.deleteRecursively();
    root.createDirectory();
    const auto settings = root.getChildFile ("settings.json");
    AppSettings::fileOverride() = settings;   // 本物の settings.json は使わない
    VoiceFile::folderOverride() = juce::File();  // 選んだフォルダーを効かせる（本物の Voices には書き込まない）
    const auto standard = VoiceFile::standardFolder();
    const auto work = root.getChildFile ("work");
    work.getChildFile ("Bank1").createDirectory();

    juce::String msg;
    fm.initVoice();
    VoiceFile::Info info;
    info.name = "Folder One";
    info.category = "Pad";
    const bool saved = fm.saveVoice (work.getChildFile ("Bank1").getChildFile ("Folder One.hfm"), info, msg);
    info.name = "Folder Two";
    const bool saved2 = fm.saveVoice (work.getChildFile ("Folder Two.hfm"), info, msg);
    info.name = "Too Deep";
    work.getChildFile ("Bank1").getChildFile ("Deep").createDirectory();
    const bool savedDeep = fm.saveVoice (work.getChildFile ("Bank1").getChildFile ("Deep").getChildFile ("Too Deep.hfm"), info, msg);

    std::unique_ptr<juce::AudioProcessorEditor> editor { fm.createEditorIfNeeded() };
    auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
    ed.setPage (4);
    auto& lib = ed.getLibrary();
    report (U ("最初は既定の場所（Documents\\Etudes ouvertes\\AD-6\\Voices）"),
            VoiceFile::defaultFolder() == standard && standard.getFileName() == "Voices" && VoiceFile::chosenFolder() == juce::File()
                && lib.folderCaption().isEmpty(),
            standard.getFullPathName());

    const bool changed = lib.setVoiceFolder (work);
    const auto written = juce::JSON::parse (settings.loadFileAsString()).getProperty ("voiceFolder", {}).toString();
    report (U ("フォルダーを選ぶと一覧がそのフォルダーになり、settings.json に覚える（バンクの下の階層もそのバンクに）"),
            saved && saved2 && savedDeep && changed && VoiceFile::defaultFolder() == work && lib.getContents().entries.size() == 3
                && ! lib.getContents().truncated
                && lib.getContents().banks.contains ("Bank1") && written == work.getFullPathName()
                && lib.folderCaption() == work.getFullPathName(),
            juce::String ((int) lib.getContents().entries.size()) + U (" 音色 / ") + written);
    report (U ("同梱の音色（Factory）は既定の場所のまま"), VoiceFile::standardFolder() == standard, "");
    {
        // 読む範囲の上限: 深さ・音色の数・フォルダーの数。超えたら途中でやめて「一部だけ」と知らせる
        auto deep = work.getChildFile ("Bank1");
        for (int i = 0; i < 5; ++i)
            deep = deep.getChildFile ("D" + juce::String (i));
        deep.createDirectory();
        info.name = "Very Deep";
        fm.saveVoice (deep.getChildFile ("Very Deep.hfm"), info, msg);  // 6 段下
        const auto all = VoiceLibrary::scan (work);
        VoiceLibrary::Limits fewFiles;
        fewFiles.maxFiles = 2;
        VoiceLibrary::Limits fewFolders;
        fewFolders.maxFolders = 1;
        const auto cutFiles = VoiceLibrary::scan (work, fewFiles), cutFolders = VoiceLibrary::scan (work, fewFolders);
        report (U ("読む範囲の上限: 4 段より下は読まない、音色・フォルダーの数を超えたら途中でやめて知らせる"),
                all.entries.size() == 3 && ! all.truncated && cutFiles.truncated && cutFiles.entries.size() == 2
                    && cutFolders.truncated && cutFolders.entries.size() < 3,
                juce::String ((int) all.entries.size()) + " / " + juce::String ((int) cutFiles.entries.size()) + " / " + juce::String ((int) cutFolders.entries.size()));
        work.getChildFile ("Bank1").getChildFile ("D0").deleteRecursively();
        lib.rescan();
    }

    {
        auto png = outDir.getChildFile ("editor_voice_folder.png");
        png.deleteFile();
        if (auto os = png.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
        std::cout << "PNG: " << png.getFullPathName() << "\n";
    }

    const auto moved = root.getChildFile ("work_away");
    const bool away = work.moveFileTo (moved);
    const bool fellBack = VoiceFile::defaultFolder() == standard && lib.folderCaption().contains (U ("見つからない"));
    const bool kept = VoiceFile::chosenFolder() == work;
    const bool back = moved.moveFileTo (work);
    report (U ("選んだフォルダーが見つからないときは既定の場所を使い、設定は残す（戻せば元どおり）"),
            away && fellBack && kept && back && VoiceFile::defaultFolder() == work, lib.folderCaption());

    // ほかのプロセス（Standalone など）が設定を書き換えた分も拾う
    const auto other = root.getChildFile ("other");
    other.createDirectory();
    {
        auto v = AppSettings::read();
        v.getDynamicObject()->setProperty ("voiceFolder", other.getFullPathName());
        settings.replaceWithText (juce::JSON::toString (v), false, false, "\n");
        settings.setLastModificationTime (juce::Time::getCurrentTime() + juce::RelativeTime::seconds (5));
    }
    report (U ("ほかのプロセスで変えた設定も読み直す"), VoiceFile::defaultFolder() == other, VoiceFile::defaultFolder().getFullPathName());

    report (U ("無いフォルダーは選べない"), ! lib.setVoiceFolder (root.getChildFile ("missing")) && VoiceFile::defaultFolder() == other, "");

    lib.setVoiceFolder (work);
    const bool toDefault = lib.setVoiceFolder ({});
    report (U ("既定に戻す"), toDefault && VoiceFile::defaultFolder() == standard && VoiceFile::chosenFolder() == juce::File()
                && lib.folderCaption().isEmpty() && juce::JSON::parse (settings.loadFileAsString()).getProperty ("voiceFolder", {}).toString().isEmpty(), "");
    lib.setVoiceFolder (standard);
    report (U ("既定の場所を選んでも「既定」として覚える"), VoiceFile::chosenFolder() == juce::File(), "");

    fm.editorBeingDeleted (editor.get());
    editor.reset();
    AppSettings::fileOverride() = juce::File();
    {
        // 設定の場所と、キーやアプリの名前が、この OS のものになっている
        const auto path = AppSettings::file().getFullPathName().replaceCharacter ('\\', '/');
        const auto words = Lang::forThisSystem (U ("Ctrl+Z / Explorer / エクスプローラー"));
       #if JUCE_MAC
        report (U ("設定の場所"), path.endsWith ("/Library/Application Support/Etudes ouvertes/AD-6/settings.json"), path);
        report (U ("キーとアプリの名前"), words == "Cmd+Z / Finder / Finder", words);
       #else
        report (U ("設定の場所"), path.endsWith ("/AppData/Roaming/Etudes ouvertes/AD-6/settings.json"), path);
        report (U ("キーとアプリの名前"), words == U ("Ctrl+Z / Explorer / エクスプローラー"), words);
       #endif
       #if JUCE_MAC
        // 漢字とかなが同じ書体・英字と同じ大きさになり、英字の大きさは書体を決める前と変わらない
        for (const int style : { (int) juce::Font::plain, (int) juce::Font::bold })
        {
            const auto font = uiFont (14.0f, style);
            const juce::Font before { juce::FontOptions (14.0f, style) };
            const auto kanji = font.findSuitableFontForText (U ("漢")), kana = font.findSuitableFontForText (U ("あ"));
            const auto a = kanji.getTypefacePtr(), b = kana.getTypefacePtr();
            const bool pass = a != nullptr && b != nullptr && a->getName() == b->getName() && a->getName().startsWith ("Hiragino")
                              && std::abs (kanji.getHeightInPoints() - font.getHeightInPoints()) < 0.01f
                              && std::abs (kana.getHeightInPoints() - font.getHeightInPoints()) < 0.01f
                              && std::abs (font.getHeightInPoints() - before.getHeightInPoints()) < 0.01f;
            report (U ("日本語の書体"), pass, (a != nullptr ? a->getName() + " " + a->getStyle() : juce::String ("-")) + " / "
                        + (b != nullptr ? b->getName() + " " + b->getStyle() : juce::String ("-")) + ", "
                        + juce::String (font.getHeightInPoints(), 2) + " / " + juce::String (kanji.getHeightInPoints(), 2) + " pt");
        }
       #endif
    }
    return ok;
}

bool importTest (DiapasonProcessor& fm, const juce::File& outDir)
{
    bool ok = true;
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    auto report = [&] (const juce::String& name, bool pass, const juce::String& detail)
    {
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << name << ": " << detail << "\n";
    };
    const auto root = outDir.getChildFile ("import");
    root.deleteRecursively();
    root.createDirectory();
    VoiceFile::folderOverride() = root;
    AppSettings::fileOverride() = root.getChildFile ("settings.json");
    const auto syx = juce::File::getCurrentWorkingDirectory().getChildFile ("presets/OB8_Brass.syx");
    juce::MemoryBlock mb;
    syx.loadFileAsData (mb);
    const auto parsed = DX7Sysex::parse (mb);
    const auto bankName = syx.getFileNameWithoutExtension();

    juce::String msg;
    fm.initVoice();
    setParamValue (fm, "op1_r1", 13.0f);  // 編集中の音は取り込みで変わらない
    setParamValue (fm, "drift", 0.7f);
    std::unique_ptr<juce::AudioProcessorEditor> editor { fm.createEditorIfNeeded() };
    auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
    ed.setPage (4);
    auto& lib = ed.getLibrary();
    auto& imp = lib.getImporter();
    report (U ("取り込みの画面を開く"), lib.openImport (syx) && imp.isVisible(), imp.getSourceName());
    report (U (".syx のフォルダーを覚える"), AppSettings::syxFolder() == syx.getParentDirectory()
                && juce::JSON::parse (AppSettings::file().loadFileAsString()).getProperty ("syxFolder", {}).toString() == syx.getParentDirectory().getFullPathName(),
            AppSettings::file().loadFileAsString().replace ("\n", " "));
    auto png = outDir.getChildFile ("editor_import.png");
    png.deleteFile();
    if (auto os = png.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
    std::cout << "PNG: " << png.getFullPathName() << "\n";

    imp.setAll (false);
    imp.setChecked (0, true);
    imp.setChecked (2, true);
    imp.setDigital (true);
    imp.startImport();
    const auto bankDir = root.getChildFile (bankName);
    const auto files = bankDir.findChildFiles (juce::File::findFiles, false, "*.hfm");
    report (U ("選んだ音色だけ、.syx の名前のバンクに"), files.size() == 2 && ! imp.isVisible(), juce::String (files.size()));
    report (U ("今の音は変わらない"), std::abs (fm.apvts.getRawParameterValue ("op1_r1")->load() - 13.0f) < 0.01f && fm.isVoiceModified(), "");
    report (U ("Library はそのバンクを表示"), lib.getNumShown() == 2, juce::String (lib.getNumShown()));

    // 中身: 名前・タグ・元・パラメーター（.syx の音色を当てたときと同じ）
    const auto name0 = DX7Sysex::voiceName (parsed.voices[0]).trim();
    const auto f0 = bankDir.getChildFile (VoiceFile::fileNameFor (name0));
    VoiceFile::Info info;
    VoiceFile::readInfo (f0, info);
    report (U ("名前・タグ・元のバンク"), info.name == name0 && info.tags == juce::StringArray { bankName } && info.sourceBank == bankName
                && info.sourceVoice == 1 && info.category.isEmpty(),
            info.name + " / " + info.tags.joinIntoString (","));
    report (U ("タグ候補には加えない"), ! VoiceFile::tagCandidates().contains (bankName), "");

    fm.loadVoice (f0, msg);
    const auto fromFile = fm.apvts.copyState();
    fm.setSyxOscDigital (true);
    fm.loadSyx (mb, bankName, msg);
    fm.initVoice();
    fm.applyBankVoice (0);
    int diffs = 0;
    juce::String firstDiff;
    for (auto* p : fm.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p); rp != nullptr && VoiceFile::isVoiceParameter (rp->getParameterID()))
        {
            const float now = rp->getValue();
            const float saved = fromFile.getChildWithProperty ("id", rp->getParameterID()).getProperty ("value", -1.0f);
            if (std::abs (rp->convertTo0to1 (saved) - now) > 1.0e-4f)
            {
                ++diffs;
                if (firstDiff.isEmpty())
                    firstDiff = rp->getParameterID();
            }
        }
    report (U ("パラメーターは .syx の音色を Init に当てたときと同じ（As Digital）"), diffs == 0, juce::String (diffs) + " " + firstDiff);
    fm.setSyxOscDigital (false);

    // 2 回目: 同じ名前があれば確認。.syx の中で重なる名前には番号
    lib.openImport (syx);
    imp.setAll (true);
    imp.startImport();
    auto& prompt = imp.getPrompt();
    report (U ("同じ名前があれば確認"), prompt.isVisible() && imp.isVisible(), prompt.getText());
    prompt.press (0);  // 番号を付ける
    const int total = bankDir.findChildFiles (juce::File::findFiles, false, "*.hfm").size();
    report (U ("番号を付けて全部取り込む"), total == 2 + (int) parsed.voices.size(), juce::String (total));
    png = outDir.getChildFile ("editor_import_done.png");
    png.deleteFile();
    if (auto os = png.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
    std::cout << "PNG: " << png.getFullPathName() << "\n";

    lib.openImport (syx);
    imp.setAll (false);
    imp.setChecked (0, true);
    imp.setBank ({});
    imp.startImport();
    report (U ("未分類にも取り込める"), root.getChildFile (VoiceFile::fileNameFor (name0)).existsAsFile(), "");

    lib.openImport (syx);
    imp.setNewBank ("bad/name");
    imp.startImport();
    report (U ("使えないバンク名は止める"), imp.getPrompt().isVisible() && imp.isVisible(), imp.getPrompt().getText());
    imp.getPrompt().press (0);
    imp.cancel();

    fm.editorBeingDeleted (editor.get());
    editor.reset();
    VoiceFile::folderOverride() = juce::File();
    AppSettings::fileOverride() = juce::File();
    return ok;
}

// ---- 同梱の音色の試し弾き ----
// 決まったフレーズ（単音 C2〜C6、C4 の弱・強、和音 / モノの音色はレガートのフレーズ）を鳴らし、
// 音ごとの音量・明るさ（重心 ÷ 基音）・減衰を表示する。読み込んだ音色をアプリの形式で保存し直す
struct VelEvent { double time; int note; int vel; };  // vel 0 = ノートオフ

juce::AudioBuffer<float> renderVelEvents (juce::AudioProcessor& proc, const std::vector<VelEvent>& events, double totalSec)
{
    const int blocks = (int) (totalSec * kSr / kBlock);
    juce::AudioBuffer<float> all (2, blocks * kBlock), buf (2, kBlock);
    juce::MidiBuffer midi;
    for (int b = 0; b < blocks; ++b)
    {
        midi.clear();
        for (const auto& e : events)
        {
            const int pos = (int) (e.time * kSr) - b * kBlock;
            if (pos >= 0 && pos < kBlock)
                midi.addEvent (e.vel > 0 ? juce::MidiMessage::noteOn (1, e.note, (juce::uint8) e.vel)
                                         : juce::MidiMessage::noteOff (1, e.note), pos);
        }
        buf.clear();
        proc.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch)
            all.copyFrom (ch, b * kBlock, buf, ch, 0, kBlock);
    }
    for (int b = 0; b < (int) (2.0 * kSr / kBlock); ++b)
    {
        midi.clear();
        buf.clear();
        proc.processBlock (buf, midi);
    }
    return all;
}

// t0 から 8192 点の重心（Hz）
double centroidAt (const juce::AudioBuffer<float>& a, double t0, int order = 13)
{
    const int n = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> data ((size_t) n * 2, 0.0f);
    const int s0 = (int) (t0 * kSr);
    for (int i = 0; i < n && s0 + i < a.getNumSamples(); ++i)
    {
        const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (n - 1));
        data[(size_t) i] = 0.5f * (a.getSample (0, s0 + i) + a.getSample (1, s0 + i)) * w;
    }
    fft.performFrequencyOnlyForwardTransform (data.data());
    double num = 0.0, den = 0.0;
    for (int k = 1; k < n / 2; ++k)
    {
        const double f = k * kSr / n;
        num += f * data[(size_t) k];
        den += data[(size_t) k];
    }
    return den > 0.0 ? num / den : 0.0;
}

struct AuditionNote { const char* label; double t0, t1; int note; };

bool auditionVoices (DiapasonProcessor& fm, const juce::File& inDir, const juce::File& outDir)
{
    bool ok = true;
    auto files = inDir.findChildFiles (juce::File::findFiles, false, juce::String ("*") + VoiceFile::kExtension);
    files.sort();
    for (const auto& file : files)
    {
        juce::String msg;
        if (! fm.loadVoice (file, msg))
        {
            std::cout << "NG  " << file.getFileName() << ": " << msg << "\n";
            ok = false;
            continue;
        }
        const bool poly = fm.apvts.getRawParameterValue ("playMode")->load() < 0.5f;
        std::vector<VelEvent> ev;
        std::vector<AuditionNote> notes;
        double t = 0.0;
        auto single = [&] (const char* label, int note, int vel, double hold, double gap)
        {
            ev.push_back ({ t, note, vel });
            ev.push_back ({ t + hold, note, 0 });
            notes.push_back ({ label, t, t + hold + gap, note });
            t += hold + gap;
        };
        const bool arpOn = fm.apvts.getRawParameterValue ("arpOn")->load() > 0.5f;
        if (arpOn)
        {
            // アルペジオの音色は、和音を 2 小節ずつ押さえてから離す（低い音色は 2 オクターブ下。手を離すと Latch 以外は止まる）
            const double bar = 4.0 * 60.0 / fm.apvts.getRawParameterValue ("arpBpm")->load();
            const int shift = fm.getVoiceInfo().category == "Bass" ? -24 : 0;
            auto chord = [&] (const char* label, std::initializer_list<int> keys, int vel)
            {
                double at = t;
                for (int n : keys)
                {
                    ev.push_back ({ at, n + shift, vel });
                    ev.push_back ({ t + 2.0 * bar - 0.05, n + shift, 0 });
                    at += 0.004;  // Played の順
                }
                notes.push_back ({ label, t, t + 2.0 * bar, *keys.begin() + shift });
                t += 2.0 * bar;
            };
            chord ("Am9", { 57, 60, 64, 71 }, 100);
            chord ("F", { 53, 60, 65, 69 }, 100);
            chord ("C v50", { 55, 60, 64 }, 50);
            chord ("G v127", { 55, 59, 62, 67 }, 127);
            notes.push_back ({ "after", t, t + 4.0, 57 });
            t += 4.0;
        }
        else
        {
        single ("C2", 36, 100, 1.0, 0.6);
        single ("C3", 48, 100, 1.0, 0.6);
        single ("C4", 60, 100, 1.0, 0.6);
        single ("C5", 72, 100, 1.0, 0.6);
        single ("C6", 84, 100, 1.0, 0.6);
        single ("C4 v40", 60, 40, 1.0, 0.6);
        single ("C4 v127", 60, 127, 1.0, 0.6);
        }
        if (arpOn)
        {
        }
        else if (poly)
        {
            for (int n : { 48, 55, 60, 64 })
            {
                ev.push_back ({ t, n, 90 });
                ev.push_back ({ t + 2.5, n, 0 });
            }
            notes.push_back ({ "chord", t, t + 5.0, 48 });
            t += 5.0;
        }
        else
        {
            const double t0 = t;
            const int phrase[] = { 48, 51, 55, 58, 55 };
            for (int i = 0; i < 5; ++i)
            {
                ev.push_back ({ t, phrase[i], 100 });
                ev.push_back ({ t + (i == 4 ? 1.0 : 0.45), phrase[i], 0 });  // 次の音と重ねる（レガート）
                t += 0.4;
            }
            t += 1.0 + 2.0;
            notes.push_back ({ "legato", t0, t, 48 });
        }

        const auto all = renderVelEvents (fm, ev, t);
        const auto info = fm.getVoiceInfo();
        int nans = 0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < all.getNumSamples(); ++i)
                nans += std::isfinite (all.getSample (ch, i)) ? 0 : 1;
        const float peak = all.getMagnitude (0, all.getNumSamples());
        const bool pass = nans == 0 && peak < 1.0f && peak > 0.003f;
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << info.name << " [" << info.category << ", " << fm.getOscSummary().letter() << "]"
                  << "  peak " << juce::String (juce::Decibels::gainToDecibels (peak), 1) << " dB\n";
        std::cout << "      note      peak   rms(1s)  bright@10ms  @0.1s  @0.8s   -30dB\n";
        for (const auto& nt : notes)
        {
            const int s0 = (int) (nt.t0 * kSr), s1 = juce::jmin (all.getNumSamples(), (int) (nt.t1 * kSr));
            const float p = juce::jmax (all.getMagnitude (0, s0, s1 - s0), all.getMagnitude (1, s0, s1 - s0));
            const int rmsLen = juce::jmin (s1 - s0, (int) kSr);
            const float r = 0.5f * (all.getRMSLevel (0, s0, rmsLen) + all.getRMSLevel (1, s0, rmsLen));
            const double f0 = 440.0 * std::pow (2.0, (nt.note - 69) / 12.0);
            // 20ms ごとの RMS が最大から 30dB 下がるまで
            const int hop = (int) (0.02 * kSr);
            float maxR = 0.0f;
            int maxAt = s0;
            for (int s = s0; s + hop <= s1; s += hop)
                if (const float v = all.getRMSLevel (0, s, hop); v > maxR) { maxR = v; maxAt = s; }
            juce::String decay = ">" + juce::String ((s1 - s0) / kSr, 1) + "s";
            for (int s = maxAt; s + hop <= s1; s += hop)
                if (all.getRMSLevel (0, s, hop) < maxR * 0.0316f)
                {
                    decay = juce::String ((s - s0) / kSr, 2) + "s";
                    break;
                }
            std::cout << "      " << juce::String (nt.label).paddedRight (' ', 8)
                      << juce::String (juce::Decibels::gainToDecibels (p, -120.0f), 1).paddedLeft (' ', 7)
                      << juce::String (juce::Decibels::gainToDecibels (r, -120.0f), 1).paddedLeft (' ', 9)
                      << juce::String (centroidAt (all, nt.t0 + 0.005, 11) / f0, 1).paddedLeft (' ', 12)
                      << juce::String (centroidAt (all, nt.t0 + 0.1, 12) / f0, 1).paddedLeft (' ', 7)
                      << juce::String (centroidAt (all, nt.t0 + 0.8) / f0, 1).paddedLeft (' ', 7)
                      << decay.paddedLeft (' ', 8) << "\n";
        }
        writeWav (outDir.getChildFile (safeName (info.name) + ".wav"), all);
        if (! fm.saveVoice (outDir.getChildFile (file.getFileName()), info, msg))
        {
            std::cout << "NG  save " << file.getFileName() << ": " << msg << "\n";
            ok = false;
        }
    }
    return ok;
}

// 同梱の音色の書き出し（版が変わった音色は上書き・変わっていない音色には触れない・消した音色は戻さない・増えた音色は足す）
bool factoryVoicesTest (const juce::File& outDir)
{
    bool ok = true;
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    auto report = [&] (const juce::String& name, bool pass, const juce::String& detail)
    {
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << name << ": " << detail << "\n";
    };
    const auto root = outDir.getChildFile ("factory");
    root.deleteRecursively();
    root.createDirectory();
    VoiceFile::folderOverride() = root.getChildFile ("Voices");
    AppSettings::fileOverride() = root.getChildFile ("settings.json");
    const auto dir = FactoryVoices::folder();
    auto text = [&] (const char* name) { return dir.getChildFile (name).loadFileAsString(); };
    auto versions = [] { return juce::JSON::toString (AppSettings::read().getProperty (FactoryVoices::kVersionsKey, {}), true); };

    using Item = FactoryVoices::Item;
    auto item = [] (const char* name, const char* data) { return Item { name, data, (int) strlen (data) }; };
    std::vector<Item> v1 { item ("A.hfm", "A1"), item ("B.hfm", "B1"), item ("C.hfm", "C1") };

    int n = FactoryVoices::install (v1);
    report (U ("初回は全部書き出し、音色ごとに版の指紋を覚える"),
            n == 3 && text ("A.hfm") == "A1" && text ("C.hfm") == "C1"
                && AppSettings::read().getProperty (FactoryVoices::kVersionsKey, {}).getProperty ("B.hfm", {}).toString()
                       == FactoryVoices::fingerprint ("B1", 2),
            juce::String (n) + " / " + versions());
    const auto settingsTime = AppSettings::file().getLastModificationTime();
    n = FactoryVoices::install (v1);
    report (U ("2 回目は何もしない（設定も書き直さない）"), n == 0 && AppSettings::file().getLastModificationTime() == settingsTime, juce::String (n));

    // 手を加えた音色: 版が変わらなければ残す
    dir.getChildFile ("A.hfm").replaceWithText ("A edited");
    dir.getChildFile ("B.hfm").replaceWithText ("B edited");
    dir.getChildFile ("C.hfm").deleteFile();
    n = FactoryVoices::install (v1);
    report (U ("版が変わっていなければ、手を加えた音色はそのまま、消した音色も戻さない"),
            n == 0 && text ("A.hfm") == "A edited" && text ("B.hfm") == "B edited" && ! dir.getChildFile ("C.hfm").exists(), juce::String (n));

    // 新しい版: A だけ変わり、C（消した）も変わり、D が増えた
    std::vector<Item> v2 { item ("A.hfm", "A2"), item ("B.hfm", "B1"), item ("C.hfm", "C2"), item ("D.hfm", "D1") };
    n = FactoryVoices::install (v2);
    report (U ("新しい版: 変わった音色は手を加えていても上書き、変わっていない音色はそのまま、消した音色は戻さない、増えた音色は足す"),
            n == 2 && text ("A.hfm") == "A2" && text ("B.hfm") == "B edited" && ! dir.getChildFile ("C.hfm").exists() && text ("D.hfm") == "D1",
            juce::String (n));
    n = FactoryVoices::install (v2);
    report (U ("同じ版でもう一度起動しても何もしない"), n == 0 && ! dir.getChildFile ("C.hfm").exists(), juce::String (n));

    // 以前の記録（書き出した名前だけ）からの移行
    root.getChildFile ("Voices").deleteRecursively();
    root.getChildFile ("settings.json").deleteFile();
    dir.createDirectory();
    dir.getChildFile ("A.hfm").replaceWithText ("A2");      // 同梱と同じ
    dir.getChildFile ("B.hfm").replaceWithText ("B old");   // 古い版か、手を加えたもの
    dir.getChildFile ("E.hfm").replaceWithText ("mine");    // 記録にない同じ名前のファイル
    AppSettings::setStringArray (FactoryVoices::kSettingsKey, { "A.hfm", "B.hfm", "C.hfm" });  // C は消してある
    std::vector<Item> v3 { item ("A.hfm", "A2"), item ("B.hfm", "B2"), item ("C.hfm", "C2"), item ("E.hfm", "E1") };
    n = FactoryVoices::install (v3);
    const auto after = AppSettings::read().getProperty (FactoryVoices::kVersionsKey, {});
    report (U ("以前の記録から移る: 同じ中身は書かずに記録、違えば上書き、消した音色は戻さない、記録にないファイルも Factory なので上書き"),
            n == 2 && text ("A.hfm") == "A2" && text ("B.hfm") == "B2" && ! dir.getChildFile ("C.hfm").exists() && text ("E.hfm") == "E1"
                && after.getProperty ("A.hfm", {}).toString() == FactoryVoices::fingerprint ("A2", 2)
                && after.getProperty ("C.hfm", {}).toString() == FactoryVoices::fingerprint ("C2", 2),
            juce::String (n) + " / " + versions());

    // Factory の中かどうか
    report (U ("Factory の中のファイルを見分ける"),
            FactoryVoices::contains (dir.getChildFile ("A.hfm")) && FactoryVoices::contains (dir.getChildFile ("Sub/X.hfm"))
                && ! FactoryVoices::contains (dir.getSiblingFile ("Factory 2").getChildFile ("A.hfm")) && ! FactoryVoices::contains (juce::File()),
            "");

    // 埋め込んだ音色がリポジトリの Voices/Factory と一致し、どれも読める
    const auto repo = juce::File::getCurrentWorkingDirectory().getChildFile ("Voices").getChildFile (FactoryVoices::kBank);
    const auto files = repo.findChildFiles (juce::File::findFiles, false, juce::String ("*") + VoiceFile::kExtension);
    const auto embedded = FactoryVoices::embedded();
    int readable = 0;
    for (const auto& item : embedded)
    {
        juce::var v;
        if (juce::JSON::parse (juce::String::fromUTF8 (item.data, item.size), v).wasOk()
            && v.getProperty ("format", {}).toString() == VoiceFile::kFormat && repo.getChildFile (item.fileName).existsAsFile())
            ++readable;
    }
    report (U ("埋め込んだ音色"), (int) embedded.size() == files.size() && readable == (int) embedded.size(),
            juce::String ((int) embedded.size()) + " / " + juce::String (files.size()));

    VoiceFile::folderOverride() = juce::File();
    AppSettings::fileOverride() = juce::File();
    return ok;
}

// Library の Osc 列（A / D / H）の検査
bool oscColumnTest (DiapasonProcessor& fm, const juce::File& outDir)
{
    bool ok = true;
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    auto report = [&] (const juce::String& name, bool pass, const juce::String& detail)
    {
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << name << ": " << detail << "\n";
    };
    const auto root = outDir.getChildFile ("osc");
    root.deleteRecursively();
    root.createDirectory();
    VoiceFile::folderOverride() = root;

    // 名前, 各オペレーターの Osc（a / d）, 各オペレーターの ON（1 / 0）, 期待する文字
    struct V { const char* name; const char* osc; const char* on; const char* letter; };
    const V voices[] = {
        { "All Analog",  "aaaaaa", "111111", "A" },
        { "All Digital", "dddddd", "111111", "D" },
        { "Mixed",       "aadddd", "111111", "H" },
        { "Off Analog",  "adaaaa", "101111", "A" },  // Digital のオペレーターは OFF
        { "All Off",     "dddddd", "000000", "-" },
    };
    juce::String msg;
    for (const auto& v : voices)
    {
        fm.initVoice();
        for (int op = 0; op < 6; ++op)
        {
            setParamValue (fm, OpParam::id (op, OpParam::osc).toRawUTF8(), v.osc[op] == 'd' ? 1.0f : 0.0f);
            setParamValue (fm, OpParam::id (op, OpParam::enabled).toRawUTF8(), v.on[op] == '1' ? 1.0f : 0.0f);
        }
        report (U ("今の音色の判定 ") + v.name, fm.getOscSummary().letter() == v.letter, fm.getOscSummary().describe());
        VoiceFile::Info info;
        info.name = v.name;
        fm.saveVoice (root.getChildFile (VoiceFile::fileNameFor (v.name)), info, msg);
    }
    // 古いファイル: on / osc の値がない → ON・Analog
    {
        const auto src = root.getChildFile ("Mixed.hfm");
        juce::var json;
        juce::JSON::parse (src.loadFileAsString(), json);
        auto* params = json.getProperty ("params", {}).getDynamicObject();
        for (int op = 0; op < 6; ++op)
        {
            params->removeProperty (juce::Identifier (OpParam::id (op, OpParam::osc)));
            params->removeProperty (juce::Identifier (OpParam::id (op, OpParam::enabled)));
        }
        json.getDynamicObject()->setProperty ("name", "Old File");
        root.getChildFile ("Old File.hfm").replaceWithText (juce::JSON::toString (json));
    }

    const auto contents = VoiceLibrary::scan (root);
    auto letterOf = [&] (const juce::String& name)
    {
        for (const auto& e : contents.entries)
            if (e.info.name == name)
                return e.osc.letter();
        return juce::String ("?");
    };
    for (const auto& v : voices)
        report (U ("ファイルの判定 ") + v.name, letterOf (v.name) == v.letter, letterOf (v.name));
    report (U ("値のない古いファイルは Analog"), letterOf ("Old File") == "A", letterOf ("Old File"));
    for (const auto& e : contents.entries)
        if (e.info.name == "Off Analog")
            report (U ("内訳の表示"), e.osc.describe() == U ("Osc: Analog 5（OFF 1）"), e.osc.describe());

    fm.initVoice();
    std::unique_ptr<juce::AudioProcessorEditor> editor { fm.createEditorIfNeeded() };
    auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
    ed.setPage (4);
    auto& lib = ed.getLibrary();
    lib.rescan();
    lib.sortBy (VoiceLibrary::SortColumn::osc, true);
    juce::StringArray order;
    for (int i = 0; i < lib.getNumShown(); ++i)
        order.add (lib.getShownName (i));
    report (U ("Osc で並べ替え（A → D → H → 全部 OFF、同じなら名前順）"),
            order.joinIntoString (",") == "All Analog,Off Analog,Old File,All Digital,Mixed,All Off", order.joinIntoString (","));
    lib.setOscFilter ({ "H" });
    report (U ("絞り込み Hybrid"), lib.getNumShown() == 1 && lib.getShownName (0) == "Mixed", juce::String (lib.getNumShown()));
    lib.setOscFilter ({ "A", "D" });
    report (U ("絞り込み Analog + Digital"), lib.getNumShown() == 4, juce::String (lib.getNumShown()));
    auto png = outDir.getChildFile ("editor_library_osc.png");
    png.deleteFile();
    if (auto os = png.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
    std::cout << "PNG: " << png.getFullPathName() << "\n";
    lib.setOscFilter ({});
    report (U ("絞り込みなし"), lib.getNumShown() == 6, juce::String (lib.getNumShown()));

    fm.editorBeingDeleted (editor.get());
    editor.reset();
    VoiceFile::folderOverride() = juce::File();
    return ok;
}

// 鍵盤の表示 On/Off の検査
bool miniKeyboardTest (DiapasonProcessor& fm, const juce::File& outDir)
{
    bool ok = true;
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    auto report = [&] (const juce::String& name, bool pass, const juce::String& detail)
    {
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << name << ": " << detail << "\n";
    };
    fm.miniKeyboardShown = true;
    fm.miniScopeShown = true;
    int shownH = 0, hiddenH = 0;
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor { fm.createEditorIfNeeded() };
        auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
        shownH = ed.getHeight();
        {
            // ← → で PC キーボードのオクターブ（Z の鍵の音）を上下。端で止まる。Mini Keyboard を隠すと効かない
            const int before = fm.pcKeyOctave.load();
            ed.setPcKeyOctave (5);
            const juce::KeyPress left (juce::KeyPress::leftKey), right (juce::KeyPress::rightKey);
            const bool l = ed.keyPressed (left) && fm.pcKeyOctave.load() == 4;
            const bool r = ed.keyPressed (right) && ed.keyPressed (right) && fm.pcKeyOctave.load() == 6;
            for (int i = 0; i < 10; ++i)
                ed.keyPressed (left);
            const bool low = fm.pcKeyOctave.load() == 2;
            for (int i = 0; i < 10; ++i)
                ed.keyPressed (right);
            const bool high = fm.pcKeyOctave.load() == 8;
            const bool shift = ! ed.keyPressed (juce::KeyPress (juce::KeyPress::leftKey, juce::ModifierKeys::shiftModifier, 0)) && fm.pcKeyOctave.load() == 8;
            ed.setPcKeyOctave (5);
            fm.miniKeyboardShown = false;
            const bool hidden = ! ed.keyPressed (left) && fm.pcKeyOctave.load() == 5;
            fm.miniKeyboardShown = true;
            report (U ("← → で PC キーボードのオクターブを上下（Z の鍵の音が 1 オクターブずつ）、端（C0 / C6）で止まる、Shift 付きや Mini Keyboard を隠すと効かない"),
                    l && r && low && high && shift && hidden, "");
            ed.setPcKeyOctave (before);
        }
        {
            // PC キーボード: 2 つの段の 34 のキーが、それぞれ 1 つずつ正しい音を鳴らして離せる
            auto& kb = ed.getKeyboard();
            const auto real = kb.isKeyDown;
            juce::String down;
            kb.isKeyDown = [&down] (juce::juce_wchar c) { return down.containsChar (c); };
            const auto press = [&] (const juce::String& keys)
            {
                down = keys;
                kb.keyStateChanged (true);
            };
            const auto sounding = [&fm]
            {
                juce::StringArray n;
                for (int i = 0; i < 128; ++i)
                    if (fm.keyboardState.isNoteOn (1, i))
                        n.add (juce::String (i));
                return n.joinIntoString (" ");
            };
            const juce::String lower = "zsxdcvgbhnjm,l.;/", upper = "q2w3er5t6y7ui9o0p";
            ed.setPcKeyOctave (5);
            juce::String silent;
            for (const auto* row : { &lower, &upper })
                for (int i = 0; i < row->length(); ++i)
                {
                    const auto key = row->substring (i, i + 1);
                    press (key);
                    const bool right = sounding() == juce::String (60 + i + (row == &upper ? 12 : 0)) && kb.keyPressed (juce::KeyPress ((*row)[i]));
                    press ({});
                    if (! right || sounding().isNotEmpty())
                        silent << key;
                }
            report (U ("PC キーボード: 下の段の , L . ; / も含めて、34 のキーがすべて鳴る"), silent.isEmpty(), silent.isEmpty() ? U ("34 個") : U ("鳴らない: ") + silent);
            press (",q");  // 同じ音の 2 つのキー: 片方を離しても続き、両方離すと止まる
            press ("q");
            const bool held = sounding() == "72";
            press ({});
            report (U ("PC キーボード: 同じ音の 2 つのキー"), held && sounding().isEmpty(), "");
            press ("zc");
            ed.setPcKeyOctave (4);
            const bool cut = sounding().isEmpty();
            press ("z");
            const bool moved = sounding() == "48";
            kb.focusLost (juce::Component::focusChangedDirectly);
            report (U ("PC キーボード: オクターブの変更とキー入力が外れたときに音が止まる"), cut && moved && sounding().isEmpty(), "");
            ed.setPcKeyOctave (8);
            press ("0p;");
            report (U ("PC キーボード: いちばん上のオクターブ"), sounding() == "111 123 124", sounding());
            press ({});
            const bool modifier = ! kb.keyPressed (juce::KeyPress ('z', juce::ModifierKeys::ctrlModifier, 0));
            report (U ("PC キーボード: Ctrl+Z は鍵盤が取らない"), modifier, "");
            kb.isKeyDown = real;
            ed.setPcKeyOctave (5);
        }
        const int keysH = ed.getKeyboard().getHeight();
        ed.setMiniKeyboardShown (false);
        hiddenH = ed.getHeight();
        report (U ("隠すと鍵盤の高さぶん低くなる"), shownH - hiddenH == 64 + 10 && keysH > 0,
                juce::String (shownH) + " -> " + juce::String (hiddenH) + " (keys " + juce::String (keysH) + ")");
        report (U ("隠しても鍵盤は残り、キー入力を受けられる"), ed.getKeyboard().isVisible() && ed.getKeyboard().getHeight() == 0
                    && ed.getKeyboard().getBottom() <= ed.getHeight(), juce::String (ed.getKeyboard().getHeight()));
        ed.setMiniScopeShown (false);
        const int bothHidden = ed.getHeight();
        auto png = outDir.getChildFile ("editor_no_keyboard.png");
        png.deleteFile();
        if (auto os = png.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
        std::cout << "PNG: " << png.getFullPathName() << "\n";
        ed.setMiniScopeShown (true);
        report (U ("ミニスコープだけ表示"), ed.getHeight() == hiddenH && bothHidden < hiddenH, juce::String (bothHidden));
        png = outDir.getChildFile ("editor_no_keyboard_scope.png");
        png.deleteFile();
        if (auto os = png.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
        std::cout << "PNG: " << png.getFullPathName() << "\n";
        fm.editorBeingDeleted (editor.get());
    }
    // 保存と読み込み
    juce::MemoryBlock state;
    fm.getStateInformation (state);
    fm.miniKeyboardShown = true;
    fm.setStateInformation (state.getData(), (int) state.getSize());
    report (U ("Off を保存して読み込む"), ! fm.miniKeyboardShown.load(), "");
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor { fm.createEditorIfNeeded() };
        report (U ("読み込んだ設定で開く"), editor->getHeight() == hiddenH, juce::String (editor->getHeight()));
        fm.editorBeingDeleted (editor.get());
    }
    fm.miniKeyboardShown = true;
    fm.getStateInformation (state);
    fm.miniKeyboardShown = false;
    fm.setStateInformation (state.getData(), (int) state.getSize());
    report (U ("On を保存して読み込む"), fm.miniKeyboardShown.load(), "");
    return ok;
}

// About: 版（CMake の版）と形式、ロゴ、Esc で閉じる、言語の切り替えで文言が変わる
bool aboutTest (DiapasonProcessor& fm)
{
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    std::unique_ptr<juce::AudioProcessorEditor> editor { fm.createEditorIfNeeded() };
    auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
    auto& about = ed.getAboutDialog();
    const bool hiddenFirst = ! about.isVisible();
    ed.openAbout();
    const bool opened = about.isVisible();
    const auto version = about.versionText();
    const bool versionOk = version.contains (JucePlugin_VersionString)
                           && juce::String (JucePlugin_VersionString) == "1.1.1";
    const bool logoOk = about.hasLogo();
    ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
    const bool closed = ! about.isVisible();
    fm.editorBeingDeleted (editor.get());
    const bool ok = hiddenFirst && opened && versionOk && logoOk && closed;
    std::cout << (ok ? "OK  " : "NG  ") << U ("About: 開く・版の表示・ロゴ・Esc で閉じる") << ": " << version << "\n";
    return ok;
}

bool reviewTest (DiapasonProcessor& fm)
{
    bool ok = true;
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    auto report = [&] (const juce::String& name, bool pass, const juce::String& detail)
    {
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << name << ": " << detail << "\n";
    };
    auto blocks = [] (double sec) { return (int) (sec * kSr / kBlock); };
    auto on = [] (int note) { return juce::MidiMessage::noteOn (1, note, (juce::uint8) 100); };
    auto off = [] (int note) { return juce::MidiMessage::noteOff (1, note); };
    auto silence = [&] { runMidi (fm, { { 0, 0, juce::MidiMessage::allNotesOff (1) } }, blocks (1.0)); };

    // 1) L4 が 0 でない EG: 余韻の終わりで切れず、L4 の音量で鳴り続ける
    {
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "op1_r4", 60.0f);
        setParamValue (fm, "op1_l4", 80.0f);
        const auto a = runMidi (fm, { { 0, 0, on (69) }, { blocks (0.3), 0, off (69) } }, blocks (3.0));
        const float end = a.getMagnitude (0, a.getNumSamples() - kBlock * 4, kBlock * 4);
        const float peak = a.getMagnitude (0, 0, a.getNumSamples());
        const float jump = maxJump (a, blocks (0.3) * kBlock, a.getNumSamples());
        report (U ("L4=80: 離鍵 2.7 秒後も鳴り続ける"), end > peak * 0.05f,
                juce::String (juce::Decibels::gainToDecibels (end / peak), 1) + " dB");
        report (U ("L4=80: 余韻でクリックなし"), jump < peak * 0.15f, juce::String (jump / peak, 3));
        const auto stop = runMidi (fm, { { 0, 0, juce::MidiMessage::allNotesOff (1) } }, blocks (0.2));
        report (U ("L4=80: All Notes Off で止まる"), stop.getMagnitude (0, kBlock * 4, stop.getNumSamples() - kBlock * 4) < 1.0e-4f
                                                       && maxJump (stop, 0, stop.getNumSamples()) < peak * 0.15f, "");
        setParamValue (fm, "op1_l4", 0.0f);
        const auto b = runMidi (fm, { { 0, 0, on (69) }, { blocks (0.3), 0, off (69) } }, blocks (3.0));
        const float endB = b.getMagnitude (0, b.getNumSamples() - kBlock * 4, kBlock * 4);
        report (U ("L4=0: 余韻のあと発音が終わる"), endB < 1.0e-4f, juce::String (juce::Decibels::gainToDecibels (endB / peak), 1) + " dB");
        silence();
    }

    // 2) バンクなしの状態を読み込むと、前のバンクが外れる
    {
        std::unique_ptr<juce::AudioProcessor> fresh (createPluginFilter());
        juce::MemoryBlock noBank;
        fresh->getStateInformation (noBank);
        const juce::File syx { juce::File::getCurrentWorkingDirectory().getChildFile ("presets/OB8_Brass.syx") };
        juce::MemoryBlock mb;
        juce::String msg;
        syx.loadFileAsData (mb);
        fm.loadSyx (mb, "OB8", msg);
        fm.applyBankVoice (2);
        fm.setStateInformation (noBank.getData(), (int) noBank.getSize());
        report (U ("バンクなしの状態を読み込むとバンクが外れる"),
                fm.getBankVoiceNames().isEmpty() && fm.getBankVoiceIndex() == -1,
                juce::String (fm.getBankVoiceNames().size()) + U (" 音色, 選択 ") + juce::String (fm.getBankVoiceIndex()));
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
    }

    // 3) Legato で移った音を、Poly に切り替えてから離すと止まる
    {
        setParamValue (fm, "playMode", 2.0f);  // Legato
        const int switchBlock = blocks (0.4);
        const auto a = runMidi (fm, { { 0, 0, on (60) }, { blocks (0.2), 0, on (67) }, { blocks (0.3), 0, off (60) },
                                      { blocks (0.5), 0, off (67) } },
                               blocks (3.0), [&] (int b) { if (b == switchBlock) setParamValue (fm, "playMode", 0.0f); });
        const float tail = a.getMagnitude (0, a.getNumSamples() - kBlock * 4, kBlock * 4);
        report (U ("Legato → Poly で鍵盤を離すと止まる"), tail < 1.0e-4f, juce::String (tail));
        silence();
    }

    // 4) Voices=1 で同じブロックに2回差し替えてもクリックしない（波形の位置で変わるので、タイミングを16通りずらす）
    {
        setParamValue (fm, "voices", 1.0f);
        const int b0 = blocks (0.5);
        float worst = 0.0f, normal = 0.0f, peak = 0.0f;
        for (int k = 0; k < 16; ++k)
        {
            const int t = 100 + k * 7;
            const auto a = runMidi (fm, { { 0, 0, on (60) }, { b0, t, on (64) }, { b0, t + 20, on (67) } }, b0 + 2);
            peak = juce::jmax (peak, a.getMagnitude (0, 0, b0 * kBlock));
            normal = juce::jmax (normal, maxJump (a, (b0 - 4) * kBlock, b0 * kBlock));
            worst = juce::jmax (worst, maxJump (a, b0 * kBlock, (b0 + 2) * kBlock));
            silence();
        }
        report (U ("Voices=1 で続けて差し替えてもクリックなし"), worst < normal * 2.0f + peak * 0.05f,
                U ("差し替え時 ") + juce::String (worst / peak, 3) + U (" / 通常 ") + juce::String (normal / peak, 3));
        setParamValue (fm, "voices", 16.0f);
    }

    // 5) Mono: ペダルを踏んだまま All Notes Off → 次の音は離鍵で止まる
    {
        setParamValue (fm, "playMode", 1.0f);  // Mono
        const auto a = runMidi (fm, { { 0, 0, juce::MidiMessage::controllerEvent (1, 64, 127) },
                                      { 1, 0, juce::MidiMessage::allNotesOff (1) },
                                      { 2, 0, on (60) }, { blocks (0.3), 0, off (60) } }, blocks (3.0));
        const float tail = a.getMagnitude (0, a.getNumSamples() - kBlock * 4, kBlock * 4);
        report (U ("Mono: All Notes Off 後のペダル状態"), tail < 1.0e-4f, juce::String (tail));
        setParamValue (fm, "playMode", 0.0f);
        runMidi (fm, { { 0, 0, juce::MidiMessage::controllerEvent (1, 64, 0) } }, 1);
        silence();
    }
    return ok;
}

bool unisonTest (DiapasonProcessor& fm, const juce::File& outDir, const juce::File& syx)
{
    bool ok = true;
    auto check = [&ok] (const juce::String& what, bool good, const juce::String& detail)
    {
        ok &= good;
        std::cout << (good ? "OK  " : "NG  ") << what << ": " << detail << "\n";
    };
    auto prep = [&fm] (int unison, float detune, float spread)
    {
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "unison", (float) unison);
        setParamValue (fm, "uniDetune", detune);
        setParamValue (fm, "uniSpread", spread);
    };
    auto cents = [] (double f, double c) { return f * std::exp2 (c / 1200.0); };
    const std::vector<NoteEvent> a4 { { 0.0, 69, true }, { 2.0, 69, false } };

    // 1) Unison 3 / Detune 20セント: 440Hz の -20 / 0 / +20 セントに山がある
    prep (3, 20.0f, 0.0f);
    {
        const auto a = renderEvents (fm, a4, 2.2);
        writeWav (outDir.getChildFile ("unison3_detune20.wav"), a);
        for (double c : { -20.0, 0.0, 20.0 })
        {
            const double expected = cents (440.0, c);
            const double f = peakFreq (a, expected - 2.0, expected + 2.0, 0.2, 1.9);
            check (J ("Unison 3 の山 ") + juce::String (c, 0) + "ct", std::abs (f - expected) < 0.3,
                   juce::String (f, 2) + J (" Hz（") + juce::String (expected, 2) + J (" Hz）"));
        }
        const double mid = magAt (a, cents (440.0, 10.0), 0.2, 1.9), peak = magAt (a, 440.0, 0.2, 1.9);
        check (J ("山と山の間は小さい"), mid < peak * 0.2, juce::String (mid / peak, 3));
    }

    // 2) Unison 2 / Spread 100%: 低い方が左、高い方が右
    prep (2, 20.0f, 100.0f);
    {
        const auto a = renderEvents (fm, a4, 2.2);
        juce::AudioBuffer<float> right (1, a.getNumSamples());
        right.copyFrom (0, 0, a, 1, 0, a.getNumSamples());
        const double lo = cents (440.0, -20.0), hi = cents (440.0, 20.0);
        const double lLo = magAt (a, lo, 0.2, 1.9), lHi = magAt (a, hi, 0.2, 1.9);
        const double rLo = magAt (right, lo, 0.2, 1.9), rHi = magAt (right, hi, 0.2, 1.9);
        check (J ("Spread 100%: 左は低い音だけ"), lHi < lLo * 0.05, juce::String (lHi / lLo, 4));
        check (J ("Spread 100%: 右は高い音だけ"), rLo < rHi * 0.05, juce::String (rLo / rHi, 4));
    }

    // 3) Voices 8 / Unison 4: 同時に鳴るのは2音。3音目で最初の音が止まる
    prep (4, 10.0f, 50.0f);
    setParamValue (fm, "voices", 8.0f);
    {
        const std::vector<NoteEvent> chord { { 0.0, 60, true }, { 0.3, 64, true }, { 0.6, 67, true }, { 1.5, 60, false },
                                             { 1.5, 64, false }, { 1.5, 67, false } };
        const auto a = renderEvents (fm, chord, 1.8);
        const double c = magAt (a, 261.63, 0.8, 1.4), e = magAt (a, 329.63, 0.8, 1.4), g = magAt (a, 392.0, 0.8, 1.4);
        check (J ("Voices 8 / Unison 4: 3音目で C4 が止まる"), c < e * 0.05 && c < g * 0.05,
               "C " + juce::String (c, 4) + " / E " + juce::String (e, 4) + " / G " + juce::String (g, 4));
    }
    setParamValue (fm, "voices", 16.0f);

    // 4) Legato + Unison 3: 押し替えた先の音でも3つの山
    prep (3, 20.0f, 0.0f);
    setParamValue (fm, "playMode", 2.0f);
    {
        const std::vector<NoteEvent> ev { { 0.0, 60, true }, { 0.5, 69, true }, { 2.4, 69, false }, { 2.4, 60, false } };
        const auto a = renderEvents (fm, ev, 2.6);
        for (double c : { -20.0, 0.0, 20.0 })
        {
            const double expected = cents (440.0, c);
            const double f = peakFreq (a, expected - 2.0, expected + 2.0, 0.7, 2.3);
            check (J ("Legato + Unison 3 の山 ") + juce::String (c, 0) + "ct", std::abs (f - expected) < 0.3,
                   juce::String (f, 2) + " Hz");
        }
        const double old = magAt (a, 261.63, 0.7, 2.3), now = magAt (a, 440.0, 0.7, 2.3);
        check (J ("Legato + Unison 3: 前の音は残らない"), old < now * 0.01, juce::String (old / now, 4));
    }
    setParamValue (fm, "playMode", 0.0f);

    // 5) 音量: Unison 1 と Unison 4（Detune 0）の RMS の比
    {
        prep (1, 0.0f, 0.0f);
        const auto a1 = renderEvents (fm, a4, 2.2);
        prep (4, 10.0f, 0.0f);
        const auto a4r = renderEvents (fm, a4, 2.2);
        const double r1 = a1.getRMSLevel (0, (int) (0.2 * kSr), (int) (1.6 * kSr));
        const double r4 = a4r.getRMSLevel (0, (int) (0.2 * kSr), (int) (1.6 * kSr));
        std::cout << J ("    音量比 Unison 4 / Unison 1: ") << juce::String (juce::Decibels::gainToDecibels (r4 / r1), 1) << " dB\n";
    }

    // 6) 聴き比べ用: .syx の1音色目を Unison 1 と Unison 3 で
    if (syx.existsAsFile())
    {
        juce::MemoryBlock mb;
        juce::String msg;
        if (syx.loadFileAsData (mb) && fm.loadSyx (mb, syx.getFileNameWithoutExtension(), msg))
        {
            const std::vector<NoteEvent> ch { { 0.0, 48, true }, { 0.0, 60, true }, { 0.0, 64, true }, { 0.0, 67, true },
                                              { 2.0, 48, false }, { 2.0, 60, false }, { 2.0, 64, false }, { 2.0, 67, false } };
            for (int u : { 1, 3 })
            {
                fm.applyBankVoice (0);
                setParamValue (fm, "drift", 0.5f);
                setParamValue (fm, "unison", (float) u);
                setParamValue (fm, "uniDetune", 12.0f);
                setParamValue (fm, "uniSpread", 80.0f);
                const auto a = renderEvents (fm, ch, 3.0);
                const juce::String label = "unison" + juce::String (u) + "_" + safeName (fm.getBankVoiceNames()[0]);
                ok &= report (label, a);
                writeWav (outDir.getChildFile (label + ".wav"), a);
            }
        }
    }

    fm.initVoice();
    return ok;
}
} // namespace

// マニュアルの図: 一時フォルダーに同梱の音色を置き、決まった状態の画面を撮って PNG にする（--manual-shots <出力先>）
//   本物の Voices と settings.json には触れない。英語の図は --lang-en を付けて撮る
juce::File writeSampleSyx (const juce::File& file)
{
    // 初期音色 32 個（名前だけ変える）の 32 音色バンク。取り込みの画面の図に使う（他社の音色データは使わない）
    juce::MemoryBlock data;
    for (int v = 0; v < 32; ++v)
    {
        juce::uint8 voice[128] = {};
        for (int op = 0; op < 6; ++op)  // OP6 から OP1 の順
        {
            auto* o = voice + op * 17;
            o[0] = o[1] = o[2] = o[3] = 99;   // R1〜R4
            o[4] = o[5] = o[6] = 99;          // L1〜L3
            o[7] = 0;                         // L4
            o[8] = 39;                        // Break Point（C3）
            o[12] = (juce::uint8) (7 << 3);   // Detune 7（ずらさない）
            o[14] = op == 5 ? 99 : 0;         // Output Level（OP1 だけ鳴らす）
            o[15] = (juce::uint8) (1 << 1);   // Coarse 1、Ratio
        }
        for (int i = 0; i < 4; ++i)
        {
            voice[102 + i] = 99;  // Pitch EG Rate
            voice[106 + i] = 50;  // Pitch EG Level
        }
        voice[111] = (juce::uint8) (1 << 3);  // Osc Key Sync
        voice[112] = 35;                      // LFO Speed
        voice[116] = (juce::uint8) ((3 << 4) | 1);
        voice[117] = 24;                      // Transpose 0
        const auto name = ("SAMPLE " + juce::String (v + 1).paddedLeft ('0', 2)).paddedRight (' ', 10);
        for (int i = 0; i < 10; ++i)
            voice[118 + i] = (juce::uint8) name[i];
        data.append (voice, sizeof (voice));
    }
    int sum = 0;
    for (size_t i = 0; i < data.getSize(); ++i)
        sum += static_cast<const juce::uint8*> (data.getData())[i];
    juce::MemoryBlock syx;
    const juce::uint8 head[] = { 0xF0, 0x43, 0x00, 0x09, 0x20, 0x00 };
    syx.append (head, sizeof (head));
    syx.append (data.getData(), data.getSize());
    const juce::uint8 tail[] = { (juce::uint8) ((128 - (sum & 0x7F)) & 0x7F), 0xF7 };
    syx.append (tail, sizeof (tail));
    file.replaceWithData (syx.getData(), syx.getSize());
    return file;
}

bool manualShots (DiapasonProcessor& fm, const juce::File& outDir)
{
    const auto root = outDir.getChildFile ("work");
    root.deleteRecursively();
    VoiceFile::folderOverride() = root.getChildFile ("Voices");
    AppSettings::fileOverride() = root.getChildFile ("settings.json");
    VoiceFile::displayRootOverride() = juce::String::fromUTF8 ("C:\\Users\\you\\Documents\\Etudes ouvertes\\AD-6\\Voices");  // 図に撮った人のパスを写さない
    const auto factory = juce::File::getCurrentWorkingDirectory().getChildFile ("Voices").getChildFile (FactoryVoices::kBank);
    FactoryVoices::folder().createDirectory();
    for (const auto& f : factory.findChildFiles (juce::File::findFiles, false, juce::String ("*") + VoiceFile::kExtension))
        f.copyFileTo (FactoryVoices::folder().getChildFile (f.getFileName()));
    const auto mine = VoiceFile::defaultFolder().getChildFile ("My Voices");
    mine.createDirectory();
    for (const char* n : { "Copper Lead", "Felt Keys", "Silk Strings" })
        FactoryVoices::folder().getChildFile (juce::String (n) + ".hfm").copyFileTo (mine.getChildFile (juce::String (n) + " 2.hfm"));

    juce::String msg;
    auto load = [&] (const char* name) { return fm.loadVoice (FactoryVoices::folder().getChildFile (juce::String (name) + ".hfm"), msg); };
    // 音を出しておく（スコープ・波形の図のため）。押したままにする
    auto play = [&] (std::vector<int> notes, double seconds)
    {
        juce::AudioBuffer<float> buf (2, kBlock);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        buf.clear();
        fm.processBlock (buf, midi);
        for (int b = 0; b < (int) (seconds * kSr / kBlock); ++b)
        {
            midi.clear();
            if (b == 0)
                for (int n : notes)
                    midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
            buf.clear();
            fm.processBlock (buf, midi);
        }
    };
    int count = 0;
    // setup で画面を整え、crop で切り出す範囲（空ならエディター全体）を返す
    auto shot = [&] (const juce::String& name, std::function<void (DiapasonEditor&)> setup,
                     std::function<juce::Rectangle<int> (DiapasonEditor&)> crop = {})
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor { fm.createEditorIfNeeded() };
        auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
        ed.setMiniKeyboardShown (true);
        ed.setMiniScopeShown (false);
        setup (ed);
        ed.refreshForTest();
        ed.tickForTest();
        auto area = crop ? crop (ed).getIntersection (ed.getLocalBounds()) : ed.getLocalBounds();
        const auto img = ed.createComponentSnapshot (area, true, 1.0f);
        auto png = outDir.getChildFile (name + ".png");
        png.deleteFile();
        if (auto os = png.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "PNG: " << png.getFullPathName() << "  " << area.toString() << "\n";
        fm.editorBeingDeleted (editor.get());
        ++count;
    };
    auto boundsOf = [] (DiapasonEditor& ed, juce::Component& c) { return ed.getLocalArea (&c, c.getLocalBounds()); };
    auto findAlgorithm = [] (juce::Component& parent) -> juce::Component*
    {
        std::function<juce::Component* (juce::Component&)> walk = [&] (juce::Component& c) -> juce::Component*
        {
            if (dynamic_cast<AlgorithmView*> (&c) != nullptr)
                return &c;
            for (auto* child : c.getChildren())
                if (auto* found = walk (*child))
                    return found;
            return nullptr;
        };
        return walk (parent);
    };
    // オペレーターの行（first〜last）の範囲。左右はエディターの幅いっぱい
    auto rows = [&] (DiapasonEditor& ed, int first, int last)
    {
        const auto a = boundsOf (ed, ed.getOscWaveView (first)), b = boundsOf (ed, ed.getOscWaveView (last));
        return juce::Rectangle<int> (0, a.getY() - 8, ed.getWidth(), b.getBottom() - a.getY() + 16);
    };

    load ("Bimetal Pad");
    play ({ 60, 64, 67 }, 0.5);
    shot ("overview", [] (DiapasonEditor& ed) { ed.setPage (0); });
    outDir.getChildFile ("screen.png").deleteFile();
    outDir.getChildFile ("overview.png").copyFileTo (outDir.getChildFile ("screen.png"));  // 番号なし（README の画面写真）
    {
        // 図 1 に番号を描き込む（マニュアルの 2 章の番号と合わせる。位置は 100% の画面の座標）
        const auto file = outDir.getChildFile ("overview.png");
        auto img = juce::ImageFileFormat::loadFrom (file);
        if (img.isValid())
        {
            {
            juce::Graphics g (img);  // 閉じたときに画像へ反映される（Windows の描画）
            const std::pair<int, juce::Point<float>> badges[] = {
                { 1, { 300.0f, 65.0f } },   // 音色の操作
                { 2, { 516.0f, 22.0f } },   // .syx の読み込み
                { 3, { 20.0f, 96.0f } },    // 全体のつまみ
                { 4, { 944.0f, 54.0f } },   // アルゴリズムの図
                { 5, { 10.0f, 212.0f } },   // ページの切り替え
                { 6, { 958.0f, 212.0f } },  // Mini Keyboard / Mini Scope
            };
            for (const auto& [n, c] : badges)
            {
                const auto r = juce::Rectangle<float> (24.0f, 24.0f).withCentre (c);
                g.setColour (juce::Colour (0xffffd23f));
                g.fillEllipse (r);
                g.setColour (juce::Colours::black);
                g.drawEllipse (r, 1.5f);
                g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
                g.drawText (juce::String (n), r, juce::Justification::centred);
            }
            }
            file.deleteFile();
            if (auto os = file.createOutputStream())
                juce::PNGImageFormat().writeImageToStream (img, *os);
        }
    }
    shot ("algorithm", [] (DiapasonEditor& ed) { ed.setPage (0); },
          [&] (DiapasonEditor& ed) { auto* a = findAlgorithm (ed); return a != nullptr ? boundsOf (ed, *a).expanded (6) : juce::Rectangle<int>(); });
    shot ("main-row", [] (DiapasonEditor& ed) { ed.setPage (0); }, [&] (DiapasonEditor& ed) { return rows (ed, 0, 0); });
    shot ("eg", [] (DiapasonEditor& ed) { ed.setPage (DiapasonEditor::kEgPage); });
    shot ("eg-zoom", [] (DiapasonEditor& ed) { ed.setPage (DiapasonEditor::kEgPage); ed.openEgZoom (0); });
    shot ("key-scaling", [] (DiapasonEditor& ed) { ed.setPage (1); });
    shot ("lfo-pitch-eg", [] (DiapasonEditor& ed) { ed.setPage (2); });
    shot ("effects", [] (DiapasonEditor& ed) { ed.setPage (5); });
    shot ("about", [] (DiapasonEditor& ed) { ed.setPage (0); ed.openAbout(); });

    // 波形: OP1〜5 の Shape を順に変える（Analog: Sin / Tri 50% / Tri / Saw 50% / Saw、Digital: Sine〜Quarter）
    for (const bool digital : { false, true })
    {
        fm.initVoice();
        for (int op = 1; op <= 5; ++op)
        {
            const auto prefix = "op" + juce::String (op) + "_";
            setParamValue (fm, (prefix + "on").toRawUTF8(), 1.0f);
            setParamValue (fm, (prefix + "osc").toRawUTF8(), digital ? 1.0f : 0.0f);
            setParamValue (fm, (prefix + "shape").toRawUTF8(), 0.5f * (float) (op - 1));
            setParamValue (fm, (prefix + "level").toRawUTF8(), 99.0f);
        }
        shot (digital ? "shape-digital" : "shape-analog", [] (DiapasonEditor& ed) { ed.setPage (0); },
              [&] (DiapasonEditor& ed) { return rows (ed, 0, 4); });
    }

    load ("Copper Lead");
    play ({ 57 }, 0.6);
    // Scope は 3D。1 音ずつ重ねて、3 秒ぶんの変化を見せる
    {
        auto scopeShot = [&] (DiapasonEditor& ed)
        {
            ed.setPage (3);
            auto& scope = ed.getScopeView();
            scope.setView3D (true);
            juce::AudioBuffer<float> buf (2, kBlock);
            juce::MidiBuffer midi;
            const int notes[] { 45, 57, 64, 69 };
            for (int k = 0; k < 64; ++k)
            {
                for (int b = 0; b < (int) (0.05 * kSr / kBlock); ++b)
                {
                    midi.clear();
                    if (b == 0 && k % 16 == 0)
                    {
                        midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
                        midi.addEvent (juce::MidiMessage::noteOn (1, notes[k / 16], (juce::uint8) 100), 0);
                    }
                    buf.clear();
                    fm.processBlock (buf, midi);
                }
                scope.refreshForTest();
            }
            fm.scope3D = true;  // 画面の更新で 2D に戻らないように
        };
        shot ("scope", scopeShot);
        fm.scope3D = false;
    }

    // Arp: 描いた並びを弾いているところ
    {
        load ("Felt Keys");
        for (int k = 0; k < ArpParam::kSteps; ++k)
        {
            setParamValue (fm, ArpParam::stepId (ArpParam::velocity, k).toRawUTF8(), k % 4 == 0 ? 100.0f : 45.0f + 5.0f * (float) (k % 7));
            setParamValue (fm, ArpParam::stepId (ArpParam::gate, k).toRawUTF8(), k == 5 ? 100.0f : 30.0f + 8.0f * (float) (k % 6));
            setParamValue (fm, ArpParam::stepId (ArpParam::octave, k).toRawUTF8(), k == 3 || k == 12 ? 1.0f : k == 10 ? -1.0f : 0.0f);
            setParamValue (fm, ArpParam::stepId (ArpParam::play, k).toRawUTF8(), k == 6 || k == 9 ? 0.0f : 1.0f);
        }
        setParamValue (fm, "arpMode", 2.0f);
        setParamValue (fm, "arpOct", 1.0f);
        setParamValue (fm, "arpOn", 1.0f);
        play ({ 60, 64, 67 }, 0.55);
        shot ("arp", [] (DiapasonEditor& ed) { ed.setPage (DiapasonEditor::kArpPage); });
        fm.initVoice();
    }

    play ({}, 0.5);  // ここから先は音を離した画面

    // 音律: ミーントーンの鍵盤（色でずれを表す）
    {
        Tuning::Settings just;
        just.preset = "meantone";
        fm.setTuning (just, msg);
        shot ("tuning-keyboard", [] (DiapasonEditor& ed) { ed.setPage (2); },
              [&] (DiapasonEditor& ed) { return juce::Rectangle<int> (0, boundsOf (ed, ed.getKeyboard()).getY() - 6, ed.getWidth(), ed.getKeyboard().getHeight() + 12); });
        fm.setTuning (Tuning::Settings(), msg);
    }

    // Library: 一覧・名前を付けて保存・整理・取り込み
    load ("Copper Lead");
    shot ("library", [] (DiapasonEditor& ed) { ed.setPage (4); ed.getLibrary().moveSelection (0); });
    shot ("save-as", [] (DiapasonEditor& ed) { ed.setPage (0); ed.saveVoiceAs(); });
    shot ("organizer", [] (DiapasonEditor& ed) { ed.setPage (4); ed.getLibrary().setOrganizing (true); });
    const auto syx = writeSampleSyx (root.getChildFile ("Sample.syx"));
    shot ("import", [&] (DiapasonEditor& ed) { ed.setPage (4); ed.getLibrary().openImport (syx); });

    // 付録 A（パラメーターの一覧）の図: ページごとに、つまみに番号を振る（オペレーターは OP1 だけ）。
    //   番号は図の中で上から下・左から右の順。対応は params.json に書き、tools/build_manual.py が表に番号を入れる
    {
        // 説明（ParamHelp）の名前。OP1 と Pitch EG の R1 / L1 だけを残し、ほかは空（番号を振らない）
        auto helpKey = [] (const juce::String& id) -> juce::String
        {
            if (id.startsWith ("op"))
            {
                if (! id.startsWith ("op1_"))
                    return {};
                const auto k = id.fromFirstOccurrenceOf ("_", false, false);
                if (k == "r1" || k == "l1")
                    return k.substring (0, 1);
                if (k.length() == 2 && (k[0] == 'r' || k[0] == 'l'))
                    return {};
                return k;
            }
            if (id == "peg_r1" || id == "peg_l1")
                return id.dropLastCharacters (1);
            if (id.startsWith ("peg_"))
                return {};
            return id;
        };
        // つまみ以外（上段のメニューとチェック）は、説明の文が同じものを探す
        std::map<juce::String, juce::String> byHelp;
        for (auto* prm : fm.getParameters())
            if (auto* wp = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm))
                if (const auto key = helpKey (wp->paramID); key.isNotEmpty())
                    byHelp[ParamHelp::text (wp->paramID)] = key;

        struct Figure { const char* name; int page; };
        const Figure figures[] = { { "params-main", 0 }, { "params-eg", DiapasonEditor::kEgPage }, { "params-keyscaling", 1 },
                                   { "params-lfo", 2 }, { "params-arp", DiapasonEditor::kArpPage }, { "params-effects", 5 } };
        auto* params = new juce::DynamicObject();
        juce::Array<juce::var> figureList;
        load ("Copper Lead");
        for (const auto& fig : figures)
        {
            std::unique_ptr<juce::AudioProcessorEditor> editor { fm.createEditorIfNeeded() };
            auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
            ed.setMiniKeyboardShown (false);
            ed.setMiniScopeShown (false);
            ed.setPage (fig.page);
            ed.refreshForTest();
            ed.tickForTest();
            // 見えている操作部品を集める（エディターまで親がすべて見えているもの）
            std::vector<std::pair<juce::String, juce::Rectangle<int>>> found;
            std::set<juce::String> knobKeys;  // つまみは左下、スイッチは右、ほか（メニュー・チェック）は左
            std::map<juce::String, juce::Rectangle<int>> switchRects;  // 並べる順はつまみ全体の位置、番号はスイッチの横
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
            {
                if (! c.isVisible())
                    return;
                juce::String key;
                if (auto* k = dynamic_cast<Knob*> (&c))
                {
                    key = helpKey (k->getParamId());
                    if (key.isEmpty())
                        return;  // OP2〜6 などのつまみ（中の部品も見ない）
                    // 切り替えスイッチのつまみは、スイッチの右に番号（左だと隣のつまみや図に重なる）
                    for (auto* child : c.getChildren())
                        if (dynamic_cast<SlideSwitch*> (child) != nullptr && child->isVisible())
                        {
                            switchRects[key] = ed.getLocalArea (child, child->getLocalBounds());
                            if (! params->hasProperty (juce::Identifier (key)))
                                found.push_back ({ key, ed.getLocalArea (&c, c.getLocalBounds()) });
                            return;
                        }
                    knobKeys.insert (key);
                }
                else if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (&c))
                    if (auto it = byHelp.find (t->getTooltip()); it != byHelp.end())
                        key = it->second;
                if (key.isNotEmpty())
                {
                    if (! params->hasProperty (juce::Identifier (key)))
                        found.push_back ({ key, ed.getLocalArea (&c, c.getLocalBounds()) });
                    return;
                }
                for (auto* child : c.getChildren())
                    walk (*child);
            };
            for (auto* child : ed.getChildren())  // エディター自体は画面に出していないので、子から
                walk (*child);
            if (found.empty())
            {
                fm.editorBeingDeleted (editor.get());
                continue;
            }
            // 上から下（20 px ごとの帯）、左から右の順に番号。同じ名前は最初の 1 つだけ
            std::sort (found.begin(), found.end(), [] (const auto& a, const auto& b)
            {
                const int ya = a.second.getY() / 20, yb = b.second.getY() / 20;
                return ya != yb ? ya < yb : a.second.getX() < b.second.getX();
            });
            {
                std::set<juce::String> seen;
                found.erase (std::remove_if (found.begin(), found.end(), [&] (const auto& f) { return ! seen.insert (f.first).second; }),
                             found.end());
            }
            // 切り出す範囲: 番号を振った部品が入る範囲（左右はエディターの幅いっぱい）
            juce::Rectangle<int> area;
            for (const auto& f : found)
                area = area.isEmpty() ? f.second : area.getUnion (f.second);
            area = juce::Rectangle<int> (0, juce::jmax (0, area.getY() - 30), ed.getWidth(), area.getHeight() + 42)
                       .getIntersection (ed.getLocalBounds());
            auto img = ed.createComponentSnapshot (area, true, 1.0f);
            {
                juce::Graphics g (img);  // 閉じたときに画像へ反映される
                int n = 0;
                for (const auto& f : found)
                {
                    ++n;
                    // つまみは左下（値の欄の左）、メニューとチェックは左。名前の文字に重ならないように
                    const auto sw = switchRects.find (f.first);
                    const auto b = (sw != switchRects.end() ? sw->second : f.second).toFloat() - area.getTopLeft().toFloat();
                    const auto r = sw != switchRects.end()          ? juce::Rectangle<float> (b.getCentreX() + 19.0f, b.getY() + 1.0f, 19.0f, 19.0f)
                                 : knobKeys.count (f.first) > 0 ? juce::Rectangle<float> (b.getX() - 8.0f, b.getBottom() - 20.0f, 19.0f, 19.0f)
                                                                : juce::Rectangle<float> (b.getX() - 21.0f, b.getCentreY() - 9.5f, 19.0f, 19.0f);
                    g.setColour (juce::Colour (0xffffd23f));
                    g.fillEllipse (r);
                    g.setColour (juce::Colours::black);
                    g.drawEllipse (r, 1.2f);
                    g.setFont (juce::FontOptions (n >= 10 ? 11.0f : 13.0f, juce::Font::bold));
                    g.drawText (juce::String (n), r, juce::Justification::centred);
                    auto* entry = new juce::DynamicObject();
                    entry->setProperty ("figure", fig.name);
                    entry->setProperty ("n", n);
                    params->setProperty (juce::Identifier (f.first), juce::var (entry));
                }
            }
            auto png = outDir.getChildFile (juce::String (fig.name) + ".png");
            png.deleteFile();
            if (auto os = png.createOutputStream())
                juce::PNGImageFormat().writeImageToStream (img, *os);
            std::cout << "PNG: " << png.getFullPathName() << "  " << (int) found.size() << " controls\n";
            figureList.add (fig.name);
            fm.editorBeingDeleted (editor.get());
            ++count;
        }
        auto* out = new juce::DynamicObject();
        out->setProperty ("figures", figureList);
        out->setProperty ("params", juce::var (params));
        outDir.getChildFile ("params.json").replaceWithText (juce::JSON::toString (juce::var (out)), false, false, "\n");
    }

    VoiceFile::folderOverride() = juce::File();
    AppSettings::fileOverride() = juce::File();
    root.deleteRecursively();
    std::cout << count << " images\n";
    return true;
}

// DAW とのやりとり（DF-8 の見直しで見つかった不具合が、AD-6 にもないか）:
//   バイパス・停止のあとの鳴りっぱなし、CC 120 / 121、遅いテンポのディレイ、Break Point の文字入力、つまみを急に動かしたときのプチッ
bool hostTest()
{
    bool ok = true;
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    auto report = [&] (const char* name, bool pass, const juce::String& detail)
    {
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << U (name) << ": " << detail << "\n";
    };
    auto blocks = [] (double sec) { return (int) (sec * kSr / kBlock); };
    auto on = [] (int note) { return juce::MidiMessage::noteOn (1, note, (juce::uint8) 100); };
    auto off = [] (int note) { return juce::MidiMessage::noteOff (1, note); };
    auto cc = [] (int number, int value) { return juce::MidiMessage::controllerEvent (1, number, value); };
    auto make = []
    {
        std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
        proc->setPlayConfigDetails (0, 2, kSr, kBlock);
        proc->prepareToPlay (kSr, kBlock);
        auto& fm = dynamic_cast<DiapasonProcessor&> (*proc);
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        return proc;
    };
    auto peak = [] (const juce::AudioBuffer<float>& a, int fromBlock, int n) { return a.getMagnitude (fromBlock * kBlock, n * kBlock); };

    // 1) バイパスのあいだに離した鍵は、戻したときに鳴り続けない。入り切りでプチッと鳴らない
    {
        auto proc = make();
        juce::AudioBuffer<float> all (2, 60 * kBlock), buf (2, kBlock);
        for (int b = 0; b < 60; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)  midi.addEvent (on (69), 0);
            if (b == 30) midi.addEvent (off (69), 0);
            buf.clear();
            if (b >= 20 && b < 40)
                proc->processBlockBypassed (buf, midi);
            else
                proc->processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                all.copyFrom (ch, b * kBlock, buf, ch, 0, kBlock);
        }
        const float before = peak (all, 10, 10), stopped = peak (all, 22, 18), after = peak (all, 40, 20);
        const float normal = maxJump (all, 10 * kBlock, 20 * kBlock), sw = maxJump (all, 19 * kBlock, 24 * kBlock);
        report ("バイパス: 止まり、あいだに離した鍵は戻しても鳴らない", before > 0.05f && stopped == 0.0f && after < 1.0e-4f, juce::String (after, 5));
        report ("バイパス: 入れたときにプチッと鳴らない", sw < normal * 1.3f, juce::String (sw / normal, 2));
    }

    // 1b) ホストが処理を止めている間（REAPER で FX のチェックを外したときなど。processBlock は呼ばれず、reset だけが来る）に
    //     離した鍵とペダルは、戻したときに残らない。次の音は鳴る
    for (const bool pedal : { false, true })
    {
        auto proc = make();
        juce::AudioBuffer<float> all (2, 80 * kBlock), buf (2, kBlock);
        for (int b = 0; b < 80; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0 && pedal) midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
            if (b == 0)  midi.addEvent (on (69), 0);
            if (b == 20) proc->reset();  // ここで止まり、離した知らせは届かない
            if (b == 50) midi.addEvent (on (69), 0);
            if (b == 55) midi.addEvent (off (69), 0);
            buf.clear();
            proc->processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                all.copyFrom (ch, b * kBlock, buf, ch, 0, kBlock);
        }
        const float before = peak (all, 10, 10), after = peak (all, 21, 28), next = peak (all, 51, 4), end = peak (all, 75, 5);
        report (pedal ? "ホストが止めた間に離した鍵とペダルが残らない" : "ホストが止めた間に離した鍵が残らない",
                before > 0.05f && after < 1.0e-4f && next > 0.05f && end < 0.01f,
                juce::String (before, 4) + " / " + juce::String (after, 5) + " / " + juce::String (next, 4) + " / " + juce::String (end, 5));
    }

    // 2) 鍵とペダルを押したまま準備し直しても、鳴り続けない
    {
        auto proc = make();
        runMidi (*proc, { { 0, 0, cc (64, 127) }, { 1, 0, on (60) } }, 20);
        proc->prepareToPlay (kSr, kBlock);
        const auto a = runMidi (*proc, {}, 20);
        const auto b = runMidi (*proc, { { 0, 0, on (60) }, { 10, 0, off (60) } }, blocks (1.0));
        report ("準備し直し: 前の音とペダルが残らない", peak (a, 0, 20) < 1.0e-5f && peak (b, blocks (1.0) - 8, 8) < 1.0e-4f, juce::String (peak (a, 0, 20), 5));
    }

    // 3) CC 120 は、長い余韻とディレイ・リバーブも止める。そのあとの音は普通に鳴り、エフェクトも戻る
    {
        auto proc = make();
        auto& fm = dynamic_cast<DiapasonProcessor&> (*proc);
        setParamValue (fm, "op1_r4", 20.0f);
        for (auto* id : { "delayOn", "reverbOn" })
            setParamValue (fm, id, 1.0f);
        setParamValue (fm, "delayFeedback", 90.0f);
        const auto a = runMidi (fm, { { 0, 0, on (60) }, { 60, 0, off (60) }, { 70, 0, cc (120, 0) } }, 100);
        const auto b = runMidi (fm, { { 0, 0, on (60) } }, 90);
        const auto c = runMidi (fm, { { 0, 0, cc (120, 0) }, { 5, 0, on (60) }, { 40, 0, cc (120, 0) }, { 41, 0, on (64) } }, 60);
        report ("CC 120: 余韻もエフェクトの響きもすぐ止まる", peak (a, 60, 10) > 0.02f && peak (a, 75, 25) < 1.0e-5f, juce::String (peak (a, 75, 25), 5));
        report ("CC 120: そのあとの音は鳴る", peak (b, 20, 60) > 0.05f && peak (c, 45, 10) > 0.05f, juce::String (peak (b, 20, 60), 3));
    }

    // 4) CC 121 で、ホイール・ベンド・アフタータッチ・ペダルが戻る（音が何もしていないときとビット単位で同じ）
    {
        auto run = [&] (bool moved)
        {
            auto proc = make();
            auto& fm = dynamic_cast<DiapasonProcessor&> (*proc);
            setParamValue (fm, "lfoSpeed", 60.0f);
            setParamValue (fm, "atPitch", 99.0f);
            setParamValue (fm, "bcPitch", 99.0f);
            std::vector<TimedMidi> e;
            if (moved)
                e = { { 0, 0, cc (1, 127) }, { 0, 0, cc (2, 127) }, { 0, 0, cc (64, 127) }, { 0, 0, juce::MidiMessage::pitchWheel (1, 16383) },
                      { 0, 0, juce::MidiMessage::channelPressureChange (1, 127) }, { 1, 0, cc (121, 0) } };
            e.push_back ({ 2, 0, on (60) });
            e.push_back ({ 40, 0, off (60) });
            return runMidi (fm, e, 100);
        };
        const auto a = run (false), b = run (true);
        float diff = 0.0f;
        for (int n = 0; n < a.getNumSamples(); ++n)
            diff = juce::jmax (diff, std::abs (a.getSample (0, n) - b.getSample (0, n)));
        report ("CC 121: ホイール・ブレス・ベンド・アフタータッチ・ペダルが戻る", diff == 0.0f, juce::String (diff, 5));
    }

    // 5) 遅いテンポでも、同期したディレイの返りが拍に合う（1/2 は 50 BPM で 2.4 秒。長さが足りないので半分の 1.2 秒）
    {
        struct Slow final : juce::AudioPlayHead
        {
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo p;
                p.setBpm (50.0);
                return p;
            }
        } head;
        auto proc = make();
        auto& fm = dynamic_cast<DiapasonProcessor&> (*proc);
        fm.setPlayHead (&head);
        setParamValue (fm, "delayOn", 1.0f);
        setParamValue (fm, "delaySync", 1.0f);
        setParamValue (fm, "delayMix", 50.0f);
        setParamValue (fm, "delayFeedback", 0.0f);
        runMidi (fm, {}, 60);  // 長さが落ち着くまで
        const auto a = runMidi (fm, { { 0, 0, on (69) }, { 6, 0, off (69) } }, blocks (2.6));
        int first = -1;
        for (int n = (int) (0.3 * kSr); n < a.getNumSamples() && first < 0; ++n)
            if (std::abs (a.getSample (0, n)) > 0.01f)
                first = n;
        fm.setPlayHead (nullptr);
        report ("ディレイの同期: 50 BPM の 1/2 が拍に合う", std::abs (first / kSr - 1.2) < 0.01, juce::String (first / kSr, 3) + U (" 秒"));
    }

    // 6) Break Point: 表示した音名を、そのまま読み戻せる
    {
        auto proc = make();
        auto* p = dynamic_cast<DiapasonProcessor&> (*proc).apvts.getParameter ("op1_breakPoint");
        int bad = 0;
        for (int v = 0; v <= 99; ++v)
        {
            const float n = p->convertTo0to1 ((float) v);
            bad += std::abs (p->getValueForText (p->getText (n, 64)) - n) > 1.0e-4f;
        }
        const auto read = [p] (const char* t) { return juce::roundToInt (p->convertFrom0to1 (p->getValueForText (t))); };
        report ("Break Point: 音名と番号の文字を読める", bad == 0 && read ("c3") == 39 && read ("Bb2") == 37 && read ("39") == 39,
                juce::String (bad) + U (" 個が合わない"));
    }

    // 7) 鳴らしながらつまみを端から端へ動かしても、プチッと鳴らない（2 階の差分の大きさを、動かす前と比べる）
    {
        struct Move { const char *id, *onId; float from, to; float with; const char* withId; };
        const Move moves[] = {
            { "tremoloDepth", "tremoloOn", 0, 100, 0, "tremoloMode" }, { "tremoloMode", "tremoloOn", 0, 1, 100, "tremoloDepth" },
            { "chorusDepth", "chorusOn", 0, 100, 100, "chorusMix" },   { "chorusMix", "chorusOn", 0, 100, 50, "chorusDepth" },
            { "delayMix", "delayOn", 0, 100, 50, "delayFeedback" },    { "delayPingPong", "delayOn", 0, 1, 100, "delayMix" },
            { "reverbMix", "reverbOn", 0, 100, 50, "reverbSize" },     { "reverbSize", "reverbOn", 20, 80, 100, "reverbMix" },
            { "reverbPreDelay", "reverbOn", 5, 150, 100, "reverbMix" }, { "reverbWidth", "reverbOn", 0, 100, 100, "reverbMix" },
        };
        for (const auto& m : moves)
        {
            auto proc = make();
            auto& fm = dynamic_cast<DiapasonProcessor&> (*proc);
            setParamValue (fm, m.onId, 1.0f);
            setParamValue (fm, m.withId, m.with);
            setParamValue (fm, m.id, m.from);
            // 200 Hz あたりの正弦波。動かす前・動かしたとき・動かした後で比べる
            const auto a = runMidi (fm, { { 0, 0, on (55) } }, 240, [&] (int b) { if (b == 120) setParamValue (fm, m.id, m.to); });
            const auto rough = [&a] (int from, int to)
            {
                float worst = 0.0f;
                for (int ch = 0; ch < 2; ++ch)
                    for (int n = from * kBlock + 2; n < to * kBlock; ++n)
                        worst = juce::jmax (worst, std::abs (a.getSample (ch, n) - 2.0f * a.getSample (ch, n - 1) + a.getSample (ch, n - 2)));
                return worst;
            };
            const float base = juce::jmax (rough (100, 119), rough (200, 240)), moving = rough (119, 180);
            report (m.id, moving < base * 4.0f, U ("動かしたとき / ふだん = ") + juce::String (moving / base, 1));
        }
    }
    return ok;
}

// アルペジエーターの検査（--arp <出力フォルダ>）: 並びと時刻、入り切りの引き継ぎ、DAW との同期、MPE・音律、保存、Arp ページと Scope の 3D
struct ArpEvent { long t; bool on; int note, channel; };

struct ArpRun
{
    Arpeggiator arp;
    Arpeggiator::Settings s;
    std::vector<ArpEvent> events;
    long now = 0;
    static constexpr double kNone = std::numeric_limits<double>::quiet_NaN();
    ArpRun() { arp.prepare (48000.0); }  // 120 BPM の 1/16 = 6000 サンプル
    void press (std::initializer_list<int> notes) { for (int n : notes) arp.keyDown (n, 1.0f, 1); }
    void release (std::initializer_list<int> notes) { for (int n : notes) arp.keyUp (n, 1); }
    void run (long len, double ppq = kNone, int block = 256)
    {
        const long start = now;
        while (now < start + len)
        {
            const int n = (int) std::min<long> (block, start + len - now);
            arp.beginBlock (s, ppq + (double) (now - start) / 24000.0);
            arp.advance (n, [&] (int off, bool on, int note, float, int ch) { events.push_back ({ now + off, on, note, ch }); });
            now += n;
        }
    }
    std::vector<int> notes() const { std::vector<int> v; for (auto& e : events) if (e.on) v.push_back (e.note); return v; }
    std::vector<long> times() const { std::vector<long> v; for (auto& e : events) if (e.on) v.push_back (e.t); return v; }
};

bool arpTest (const juce::File& outDir)
{
    using Notes = std::vector<int>;
    using Times = std::vector<long>;
    using juce::MidiMessage;
    bool ok = true;
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    auto report = [&] (const juce::String& name, bool pass, const juce::String& detail = {})
    {
        ok &= pass;
        std::cout << (pass ? "OK  " : "NG  ") << name << (detail.isEmpty() ? juce::String() : ": " + detail) << "\n";
    };
    auto list = [] (const auto& v) { juce::StringArray a; for (auto x : v) a.add (juce::String (x)); return a.joinIntoString (" "); };

    // ---- 1) 並びと時刻（音源なし）
    {
        ArpRun r;
        r.run (100);
        r.press ({ 64, 60, 67 });
        r.run (36000);
        report (U ("Up: 低い順に、押した瞬間から 1/16 ごと"), r.notes() == Notes { 60, 64, 67, 60, 64, 67 } && r.times() == Times { 100, 6100, 12100, 18100, 24100, 30100 }, list (r.times()));
        report (U ("GATE 50% は半分で止まる"), r.events.size() > 1 && ! r.events[1].on && r.events[1].note == 60 && r.events[1].t == 3100);
        r.release ({ 60, 64, 67 });
        r.events.clear();
        r.run (12000);
        const bool stopped = r.notes().empty();
        r.press ({ 62 });
        r.events.clear();
        const long again = r.now;
        r.run (12000);
        report (U ("離すと止まり、押し直すとすぐ始まる"), stopped && r.times() == Times { again, again + 6000 }, list (r.times()));
    }
    {
        const std::tuple<int, int, Notes, Notes> modes[] = {
            { Arpeggiator::Up, 2, { 60, 64, 67 }, { 60, 64, 67, 72, 76, 79, 60 } },
            { Arpeggiator::Down, 1, { 60, 64, 67 }, { 67, 64, 60, 67, 64, 60, 67 } },
            { Arpeggiator::UpDown, 1, { 60, 64, 67 }, { 60, 64, 67, 64, 60, 64, 67 } },
            { Arpeggiator::Played, 1, { 67, 60, 64 }, { 67, 60, 64, 67, 60, 64, 67 } },
        };
        for (const auto& [mode, octaves, keys, expected] : modes)
        {
            ArpRun r;
            r.s.mode = mode;
            r.s.octaves = octaves;
            for (int n : keys)
                r.arp.keyDown (n, 1.0f, 1);
            r.run (42000);
            report (U ("順番 ") + juce::String (mode), r.notes() == expected, list (r.notes()));
        }
        ArpRun c;
        c.s.mode = Arpeggiator::Chord;
        c.s.octaves = 2;
        c.press ({ 60, 64 });
        c.run (12000);
        report (U ("Chord: 全部の音を、オクターブを替えながら"), c.notes() == Notes { 60, 64, 72, 76 } && c.times() == Times { 0, 0, 6000, 6000 }, list (c.notes()));
        // 手で弾いた和音: 少しずれて押した鍵も最初の拍に入り、一緒に止まる。遅すぎる鍵は次の拍から
        ArpRun j;
        j.s.mode = Arpeggiator::Chord;
        j.press ({ 60 });
        j.run (500);
        j.press ({ 64 });
        j.run (700);
        j.press ({ 67 });
        j.run (1500);
        j.press ({ 71 });
        j.run (3700);
        Times offs;
        for (const auto& e : j.events)
            if (! e.on && e.t < 6000)
                offs.push_back (e.t);
        report (U ("Chord: ずれて押した鍵も最初の拍に入る（50 ms まで）"), j.notes() == Notes { 60, 64, 67, 60, 64, 67, 71 }
                    && j.times() == Times { 0, 500, 1200, 6000, 6000, 6000, 6000 } && offs == Times { 3000, 3000, 3000 },
                list (j.times()) + " / " + list (offs));
        // 弾いている途中の和音の替わり目では、鳴っている拍に足さない
        ArpRun q;
        q.s.mode = Arpeggiator::Chord;
        q.press ({ 60 });
        q.run (6100);
        q.press ({ 64 });
        q.run (6000);
        report (U ("Chord: 途中で足した鍵は次の拍から"), q.times() == Times { 0, 6000, 12000, 12000 }, list (q.times()));
        ArpRun e;
        e.s.octaves = 2;
        e.s.octaveKeys = 19;
        e.press ({ 60, 66 });
        e.run (24000);
        report (U ("19 音の音律: オクターブは鍵盤 19 個分"), e.notes() == Notes { 60, 66, 79, 85 }, list (e.notes()));
    }
    {
        ArpRun r;
        r.s.length = 3;
        r.s.steps[1].play = false;
        r.s.steps[2].oct = 1;
        r.press ({ 60, 64, 67 });
        r.run (36000);
        report (U ("長さ 3、休みとオクターブ"), r.notes() == Notes { 60, 76, 67, 72 } && r.times() == Times { 0, 12000, 18000, 30000 }, list (r.times()));
        ArpRun w;
        w.s.swing = 1.0f;
        w.press ({ 60 });
        w.run (18000);
        report ("Swing", w.times() == Times { 0, 9000, 12000 }, list (w.times()));
        ArpRun t;
        t.s.steps[0].gate = 1.0f;
        t.press ({ 60, 64 });
        t.run (6010);
        bool legato = false;
        for (size_t i = 0; i + 1 < t.events.size(); ++i)
            legato |= t.events[i].on && t.events[i].note == 64 && t.events[i].t == 6000 && ! t.events[i + 1].on && t.events[i + 1].note == 60 && t.events[i + 1].t == 6000;
        report (U ("Tie: 次の音を鳴らしてから、前の音を止める"), legato);
    }
    {
        ArpRun r;
        r.s.latch = true;
        r.run (1);
        r.press ({ 60, 64 });
        r.run (3000);
        r.release ({ 60, 64 });
        r.events.clear();
        r.run (12000);
        const bool kept = r.notes() == Notes { 64, 60 };
        r.press ({ 48 });
        r.events.clear();
        r.run (12000);
        report (U ("Latch: 離しても続き、次の和音で入れ替わる"), kept && r.notes() == Notes { 48, 48 }, list (r.notes()));
        ArpRun p;
        p.arp.setPedal (true);
        p.press ({ 60, 64 });
        p.release ({ 60, 64 });
        p.run (12000);
        const bool held = p.notes() == Notes { 60, 64 };
        p.arp.setPedal (false);
        p.events.clear();
        p.run (12000);
        report (U ("ペダル: 踏んでいる間は、離した鍵も並びに残る"), held && p.notes().empty());
    }
    {
        ArpRun r;  // ppq 0.1 = 0.4 拍目 → 次の拍は 3600 サンプル後
        r.press ({ 60 });
        r.run (12000, 0.1, 400);
        const bool wait = r.times() == Times { 3600, 9600 };
        r.events.clear();
        const long loop = r.now;
        r.run (12000, 0.0, 400);  // ループで曲の頭へ戻った
        report (U ("再生中は曲の拍に合い、ループで飛んでも合う"), wait && r.times() == Times { loop, loop + 6000 }, list (r.times()));
    }
    {
        // 同じ高さの鍵が 2 つのチャンネルで重なる / アルペジオの音は、鍵のチャンネルで鳴って止まる
        ArpRun r;
        r.arp.keyDown (60, 1.0f, 2);
        r.arp.keyDown (64, 1.0f, 3);
        r.run (12000);
        bool channels = r.events.size() >= 4;
        for (auto& e : r.events)
            channels &= e.channel == (e.note == 60 ? 2 : 3);
        r.arp.keyDown (60, 1.0f, 5);
        r.arp.keyUp (60, 2);
        const bool still = r.arp.isDown (60);
        r.arp.keyUp (60, 5);
        report (U ("チャンネルを保つ"), channels && still && ! r.arp.isDown (60));
    }
    for (const int block : { 1, 97, 512 })
    {
        ArpRun r;
        r.s.mode = Arpeggiator::Random;
        r.s.octaves = 3;
        r.s.length = 7;
        for (int k = 0; k < Arpeggiator::kSteps; ++k)
            r.s.steps[k].gate = k % 5 == 0 ? 1.0f : 0.1f + 0.03f * (float) k;
        r.press ({ 50, 57, 62, 65 });
        r.run (96000, ArpRun::kNone, block);
        r.release ({ 50, 57, 62, 65 });
        r.run (24000, ArpRun::kNone, block);
        int balance[128] {};
        bool good = r.events.size() > 20;
        for (auto& e : r.events)
        {
            balance[e.note] += e.on ? 1 : -1;
            good &= balance[e.note] >= 0 && balance[e.note] <= 1;
        }
        for (int b : balance)
            good &= b == 0;
        report (U ("どの音も 1 回ずつ止まる（ブロック ") + juce::String (block) + U ("）"), good, juce::String ((int) r.events.size()));
    }

    // ---- 2) 音源を通して
    auto make = []
    {
        std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
        proc->setPlayConfigDetails (0, 2, kSr, kBlock);
        proc->prepareToPlay (kSr, kBlock);
        auto& fm = dynamic_cast<DiapasonProcessor&> (*proc);
        fm.initVoice();
        setParamValue (fm, "drift", 0.0f);
        setParamValue (fm, "op1_r4", 90.0f);
        return proc;
    };
    auto get = [] (std::unique_ptr<juce::AudioProcessor>& p) -> DiapasonProcessor& { return dynamic_cast<DiapasonProcessor&> (*p); };
    auto on = [] (int n, int ch = 1) { return MidiMessage::noteOn (ch, n, (juce::uint8) 100); };
    auto off = [] (int n, int ch = 1) { return MidiMessage::noteOff (ch, n); };
    auto cc = [] (int number, int value, int ch = 1) { return MidiMessage::controllerEvent (ch, number, value); };
    auto peak = [] (const juce::AudioBuffer<float>& a, double from, double to) { return a.getMagnitude ((int) (from * kSr), (int) ((to - from) * kSr)); };
    auto blockAt = [] (double sec) { return (int) (sec * kSr / kBlock); };
    auto noteAt = [] (const juce::AudioBuffer<float>& a, double t) { return 69.0 + 12.0 * std::log2 (freqAt (a, t) / 440.0); };
    auto near = [] (double a, double b) { return std::abs (a - b) < 0.3; };
    auto tieAll = [] (DiapasonProcessor& fm) { for (int k = 0; k < ArpParam::kSteps; ++k) setParamValue (fm, ArpParam::stepId (ArpParam::gate, k).toRawUTF8(), 100.0f); };
    const std::vector<int> chord { 60, 64, 67 };
    {
        auto proc = make();
        setParamValue (get (proc), "arpOn", 1.0f);
        std::vector<TimedMidi> e;
        for (int n : chord)
            e.push_back ({ 0, 0, on (n) });
        const auto a = runMidi (*proc, e, blockAt (1.0));
        std::vector<int> heard;
        for (int k = 0; k < 6; ++k)
            heard.push_back (juce::roundToInt (noteAt (a, 0.125 * k + 0.035)));
        report (U ("音: 120 BPM の 1/16 で C E G"), heard == Notes { 60, 64, 67, 60, 64, 67 }, list (heard));
        report (U ("音: GATE の間は休む"), peak (a, 0.11, 0.123) < 0.02f && get (proc).arpStepShown.load() >= 0, juce::String (peak (a, 0.11, 0.123), 4));
    }
    {
        // 切っている間は、拍の値が何であっても音がビット単位で同じ
        auto run = [&] (bool changed)
        {
            auto proc = make();
            auto& fm = get (proc);
            if (changed)
                for (int k = 0; k < ArpParam::kSteps; ++k)
                {
                    setParamValue (fm, ArpParam::stepId (ArpParam::velocity, k).toRawUTF8(), 10.0f);
                    setParamValue (fm, ArpParam::stepId (ArpParam::octave, k).toRawUTF8(), 2.0f);
                }
            return runMidi (fm, { { 0, 7, on (60) }, { 10, 3, cc (64, 127) }, { 20, 0, off (60) }, { 30, 9, on (64) }, { 60, 0, cc (64, 0) }, { 80, 0, off (64) } }, 120);
        };
        const auto a = run (false), b = run (true);
        float diff = 0.0f;
        for (int n = 0; n < a.getNumSamples(); ++n)
            diff = juce::jmax (diff, std::abs (a.getSample (0, n) - b.getSample (0, n)));
        report (U ("Off: 音に影響しない"), diff == 0.0f && a.getMagnitude (0, a.getNumSamples()) > 0.05f);
    }
    {
        // 入り切り: 弾いている途中で切っても、鳴り残りも鳴らない鍵もない
        const int tOff = blockAt (0.5), tUp = blockAt (0.8), end = blockAt (1.6);
        struct Case { const char* name; std::function<void (DiapasonProcessor&)> setup; std::vector<TimedMidi> events; int offAt; bool sounding; };
        std::vector<TimedMidi> held, early, pedal, sost;
        for (int n : chord)
        {
            held.push_back ({ 0, 0, on (n) });
            held.push_back ({ tUp, 0, off (n) });
            early.push_back ({ 0, 0, on (n) });
            early.push_back ({ blockAt (0.3), 0, off (n) });
        }
        pedal = early;
        pedal.insert (pedal.begin(), { 0, 0, cc (64, 127) });
        pedal.push_back ({ tUp, 0, cc (64, 0) });
        sost = held;
        sost.push_back ({ blockAt (0.2), 0, cc (66, 127) });
        sost.push_back ({ tUp, 0, cc (66, 0) });
        const auto none = [] (DiapasonProcessor&) {};
        const Case cases[] = {
            { "鍵を押したまま切る", none, held, tOff, true },
            { "離してから切る", none, early, tOff, false },
            { "Latch の間に切る", [] (DiapasonProcessor& f) { setParamValue (f, "arpLatch", 1.0f); }, early, tOff, false },
            { "Tie の間に切る", [&] (DiapasonProcessor& f) { tieAll (f); }, held, tOff, true },
            { "ペダルで残した並びを切る", none, pedal, tOff, false },
            { "ソステヌート", none, sost, tOff, true },
            { "Mono", [] (DiapasonProcessor& f) { setParamValue (f, "playMode", 1.0f); }, held, tOff, true },
            { "Legato と Tie", [&] (DiapasonProcessor& f) { setParamValue (f, "playMode", 2.0f); tieAll (f); }, held, tOff, true },
            { "Unison", [] (DiapasonProcessor& f) { setParamValue (f, "unison", 4.0f); }, held, tOff, true },
        };
        for (const auto& c : cases)
        {
            auto proc = make();
            auto& fm = get (proc);
            c.setup (fm);
            setParamValue (fm, "arpOn", 1.0f);
            const auto a = runMidi (fm, c.events, end, [&] (int b) { if (b == c.offAt) setParamValue (fm, "arpOn", 0.0f); });
            const float mid = peak (a, 0.6, 0.75), after = peak (a, 1.2, 1.55);
            const auto b = runMidi (fm, { { 0, 0, on (72) }, { blockAt (0.3), 0, off (72) } }, blockAt (1.0));
            report (U ("入り切り: ") + U (c.name), (mid > 0.02f) == c.sounding && after < 1.0e-4f && peak (b, 0.1, 0.25) > 0.02f && peak (b, 0.7, 0.95) < 1.0e-4f,
                    juce::String (mid, 3) + " / " + juce::String (after, 5));
        }
        // 途中で入れる: じかに鳴っていた和音が止まり、並びになる。ペダルで伸ばしていた音も止まる
        for (const bool withPedal : { false, true })
        {
            auto proc = make();
            auto& fm = get (proc);
            auto e = held;
            if (withPedal)
            {
                e.push_back ({ 0, 0, cc (64, 127) });
                e.push_back ({ 0, 0, on (40) });
                e.push_back ({ blockAt (0.2), 0, off (40) });
                e.push_back ({ tUp, 0, cc (64, 0) });
            }
            const auto a = runMidi (fm, e, end, [&] (int b) { if (b == tOff) setParamValue (fm, "arpOn", 1.0f); });
            const double t0 = tOff * kBlock / kSr;
            const bool line = near (noteAt (a, t0 + 0.04), 60) && near (noteAt (a, t0 + 0.165), 64) && peak (a, t0 + 0.11, t0 + 0.123) < 0.02f;
            report (withPedal ? U ("途中で入れる（ペダルを踏んだまま）") : U ("途中で入れる"), line && peak (a, 1.3, 1.55) < 1.0e-4f, juce::String (noteAt (a, t0 + 0.04), 2));
        }
    }
    {
        // CC 123 / 120: 止まって、鍵も忘れる。そのあと弾けばまた鳴る
        for (const int number : { 123, 120 })
        {
            auto proc = make();
            auto& fm = get (proc);
            setParamValue (fm, "arpOn", 1.0f);
            setParamValue (fm, "arpLatch", 1.0f);
            tieAll (fm);
            const auto a = runMidi (fm, { { 0, 0, on (60, 3) }, { 0, 0, on (64, 4) }, { 50, 0, cc (number, 0) }, { blockAt (1.2), 0, on (67) } }, blockAt (1.6));
            report ("CC " + juce::String (number), peak (a, 0.1, 0.25) > 0.02f && peak (a, 0.8, 1.15) < 1.0e-4f && peak (a, 1.25, 1.5) > 0.02f, juce::String (peak (a, 0.8, 1.15), 5));
        }
    }
    {
        // バイパス: あいだに離した鍵は、戻しても並びに残らない。押さえたままなら続く
        for (const bool releaseIt : { true, false })
        {
            auto proc = make();
            auto& fm = get (proc);
            setParamValue (fm, "arpOn", 1.0f);
            juce::AudioBuffer<float> buf (2, kBlock);
            float stopped = 0.0f, after = 0.0f;
            for (int b = 0; b < 240; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0) midi.addEvent (on (60), 0);
                if (b == 100 && releaseIt) midi.addEvent (off (60), 0);
                buf.clear();
                if (b >= 60 && b < 140) fm.processBlockBypassed (buf, midi);
                else fm.processBlock (buf, midi);
                if (b >= 65 && b < 140) stopped = juce::jmax (stopped, buf.getMagnitude (0, kBlock));
                if (b >= 145) after = juce::jmax (after, buf.getMagnitude (0, kBlock));
            }
            report (releaseIt ? U ("バイパス: あいだに離した鍵は残らない") : U ("バイパス: 押さえていた鍵は続く"), stopped == 0.0f && (after > 0.02f) != releaseIt, juce::String (after, 4));
        }
        // ホストが処理を止めたとき（reset）: 鍵は離したことになり、Latch の並びは続く（REAPER は再生を始めるときにも呼ぶ）
        for (const bool latch : { false, true })
        {
            auto proc = make();
            auto& fm = get (proc);
            setParamValue (fm, "arpOn", 1.0f);
            setParamValue (fm, "arpLatch", latch ? 1.0f : 0.0f);
            const auto a = runMidi (fm, { { 0, 0, on (60) } }, 240, [&] (int b) { if (b == 100) fm.reset(); });
            const float before = a.getMagnitude (60 * kBlock, 40 * kBlock), after = a.getMagnitude (110 * kBlock, 130 * kBlock);
            report (latch ? U ("ホストが止めたとき: Latch の並びは続く") : U ("ホストが止めたとき: 押さえていた鍵は残らない"), before > 0.02f && (after > 0.02f) == latch, juce::String (after, 5));
        }
        // 準備し直しで、Latch の並びも忘れる
        auto proc = make();
        auto& fm = get (proc);
        setParamValue (fm, "arpOn", 1.0f);
        setParamValue (fm, "arpLatch", 1.0f);
        runMidi (fm, { { 0, 0, on (60) }, { 20, 0, off (60) } }, 60);
        fm.prepareToPlay (kSr, kBlock);
        const auto a = runMidi (fm, {}, 60);
        report (U ("準備し直し: 並びが残らない"), a.getMagnitude (0, a.getNumSamples()) < 1.0e-5f);
    }
    {
        // DAW の拍とテンポ。テンポが分からないときは Tempo のつまみ（ディレイの同期も同じ）
        struct Head final : juce::AudioPlayHead
        {
            double bpm = 90.0, ppq = 0.1;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo p;
                p.setBpm (bpm);
                p.setPpqPosition (ppq);
                p.setIsPlaying (true);
                return p;
            }
        } head;
        auto firstSound = [] (const juce::AudioBuffer<float>& a, int from)
        {
            for (int n = from; n < a.getNumSamples(); ++n)
                if (std::abs (a.getSample (0, n)) > 0.004f)
                    return n / kSr;
            return -1.0;
        };
        auto proc = make();
        auto& fm = get (proc);
        fm.setPlayHead (&head);
        setParamValue (fm, "arpOn", 1.0f);
        const auto a = runMidi (fm, { { 0, 0, on (69) } }, blockAt (0.5), [&] (int b) { head.ppq = 0.1 + b * kBlock / kSr * 1.5; });
        fm.setPlayHead (nullptr);
        const double first = firstSound (a, 0), second = firstSound (a, (int) (0.23 * kSr));  // 次の 1/16 = ppq 0.25 → 0.1 秒、その次は 0.2667 秒
        report (U ("DAW の拍に合う（90 BPM）"), std::abs (first - 0.1) < 0.003 && std::abs (second - 0.26667) < 0.003 && fm.hasHostTempo() && std::abs (fm.getHostBpm() - 90.0) < 1.0e-6,
                juce::String (first, 4) + ", " + juce::String (second, 4));

        auto solo = make();
        auto& f2 = get (solo);
        const bool def = f2.getHostBpm() == 120.0 && ! f2.hasHostTempo();
        setParamValue (f2, "arpOn", 1.0f);
        setParamValue (f2, "arpBpm", 60.0f);
        const auto b = runMidi (f2, { { 0, 0, on (69) } }, blockAt (0.6));
        const double next = firstSound (b, (int) (0.2 * kSr));
        report (U ("Tempo のつまみ（60 BPM の 1/16 は 0.25 秒）"), def && std::abs (next - 0.25) < 0.003, juce::String (next, 4));
        setParamValue (f2, "arpOn", 0.0f);
        runMidi (f2, { { 0, 0, cc (120, 0) } }, 40);
        setParamValue (f2, "delayOn", 1.0f);
        setParamValue (f2, "delaySync", (float) Fx::delaySyncNames().indexOf ("1/4"));
        setParamValue (f2, "delayMix", 50.0f);
        setParamValue (f2, "delayFeedback", 0.0f);
        runMidi (f2, {}, 60);
        const auto d = runMidi (f2, { { 0, 0, on (69) }, { 6, 0, off (69) } }, blockAt (1.4));
        const double echo = firstSound (d, (int) (0.4 * kSr));
        report (U ("ディレイの同期も Tempo のつまみに合う（60 BPM の 1/4 は 1 秒）"), std::abs (echo - 1.0) < 0.01, juce::String (echo, 4));
    }
    {
        // MPE: その鍵のベンドは、その鍵から作った音だけに掛かる。離した後も鳴り残らない
        auto proc = make();
        auto& fm = get (proc);
        setParamValue (fm, "mpe", 1.0f);
        setParamValue (fm, "arpOn", 1.0f);
        const auto bend = MidiMessage::pitchWheel (2, 8192 + 8192 * 2 / 48);  // 2 半音
        const auto a = runMidi (fm, { { 0, 0, on (60, 2) }, { 0, 1, bend }, { 0, 2, on (67, 3) }, { blockAt (0.5), 0, off (60, 2) }, { blockAt (0.5), 0, off (67, 3) } }, blockAt (1.0));
        report (U ("MPE: 鍵ごとのベンド"), near (noteAt (a, 0.035), 62) && near (noteAt (a, 0.16), 67) && peak (a, 0.75, 0.95) < 1.0e-4f,
                juce::String (noteAt (a, 0.035), 2) + ", " + juce::String (noteAt (a, 0.16), 2));
        // 19 平均律: Range 2 は 1 オクターブ上（鍵盤 19 個分）
        auto edo = make();
        auto& f2 = get (edo);
        juce::String err;
        Tuning::Settings ts;
        ts.preset = "19edo";
        f2.setTuning (ts, err);
        setParamValue (f2, "arpOn", 1.0f);
        setParamValue (f2, "arpOct", 1.0f);
        const auto b = runMidi (f2, { { 0, 0, on (60) } }, blockAt (0.4));
        const double low = freqAt (b, 0.035), high = freqAt (b, 0.16);
        report (U ("19 平均律: Range がちょうど 1 オクターブ"), std::abs (high / low - 2.0) < 0.02, juce::String (high / low, 3));
    }

    // ---- 3) 保存・Init・元に戻す
    {
        auto proc = make();
        auto& fm = get (proc);
        auto raw = [&fm] (const juce::String& id) { return fm.apvts.getRawParameterValue (id)->load(); };
        const std::pair<const char*, float> values[] = { { "arpOn", 1 }, { "arpMode", 4 }, { "arpOct", 2 }, { "arpRate", 1 }, { "arpLatch", 1 }, { "arpLen", 11 }, { "arpSwing", 35 },
                                                         { "arpBpm", 97 }, { "arpV3", 42 }, { "arpG5", 100 }, { "arpO7", -2 }, { "arpS32", 0 } };
        auto apply = [&] { for (const auto& [id, v] : values) setParamValue (fm, id, v); };
        auto matches = [&] { bool m = true; for (const auto& [id, v] : values) m &= std::abs (raw (id) - v) < 0.01f; return m; };
        auto isDefault = [&]
        {
            for (auto* p : fm.getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p); rp != nullptr && rp->getParameterID().startsWith ("arp") && std::abs (rp->getValue() - rp->getDefaultValue()) > 1.0e-6f)
                    return false;
            return true;
        };
        const auto file = outDir.getChildFile ("arp_voice.hfm");
        juce::String msg;
        VoiceFile::Info info;
        info.name = "Arp Test";
        info.tags.add ("Arp");
        apply();
        fm.saveVoice (file, info, msg);
        fm.initVoice();
        const bool init = isDefault();
        fm.loadVoice (file, msg);
        report (U ("音色に保存して読み込む、Init で初期値"), init && matches() && fm.getVoiceInfo().tags.contains ("Arp"), msg);

        auto json = juce::JSON::parse (file.loadFileAsString());
        auto* params = json.getProperty ("params", {}).getDynamicObject();
        juce::StringArray remove;
        for (const auto& p : params->getProperties())
            if (p.name.toString().startsWith ("arp"))
                remove.add (p.name.toString());
        for (const auto& n : remove)
            params->removeProperty (juce::Identifier (n));
        const auto oldFile = outDir.getChildFile ("arp_old.hfm");
        oldFile.replaceWithText (juce::JSON::toString (json));
        fm.loadVoice (oldFile, msg);
        report (U ("値の無い古いファイルは Off、足りない値として知らせない"), remove.size() == 136 && isDefault() && ! msg.contains (U ("足りない")), juce::String (remove.size()) + ", " + msg);

        apply();
        fm.scope3D = true;
        juce::MemoryBlock state;
        fm.getStateInformation (state);
        auto other = make();
        auto& fb = get (other);
        fb.setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (const auto& [id, v] : values)
            same &= std::abs (fb.apvts.getRawParameterValue (id)->load() - v) < 0.01f;
        report (U ("プロジェクトに保存（アルペジエーターと Scope の 3D）"), same && fb.scope3D.load() && ! fb.apvts.state.hasProperty ("scope3D"));
        fm.scope3D = false;

        DX7Sysex::Voice v {};
        bool arpOff = false;
        for (const auto& [id, value] : DiapasonProcessor::syxVoiceValues (v, false))
            arpOff |= id == "arpOn" && value == 0.0f;
        report (U (".syx の音色では Off"), arpOff);

        fm.clearHistory();
        fm.resetArpSteps();
        const bool reset = raw ("arpV3") == 100.0f && raw ("arpG5") == 50.0f && raw ("arpO7") == 0.0f && raw ("arpS32") == 1.0f && raw ("arpLen") == 11.0f;
        fm.undo();
        report (U ("Reset Steps は拍だけを戻し、元に戻すは 1 回"), reset && matches() && ! fm.canUndo());
        auto* gate = fm.apvts.getParameter ("arpG1");
        report (U ("GATE の文字"), gate->getText (1.0f, 16) == "Tie" && gate->getValueForText ("tie") == 1.0f && std::abs (gate->convertFrom0to1 (gate->getValueForText ("30%")) - 30.0f) < 0.01f, gate->getText (0.3f, 16));
        file.deleteFile();
        oldFile.deleteFile();
    }

    // ---- 4) 画面
    {
        auto proc = make();
        auto& fm = get (proc);
        auto raw = [&fm] (const juce::String& id) { return fm.apvts.getRawParameterValue (id)->load(); };
        std::unique_ptr<juce::AudioProcessorEditor> editor (fm.createEditorAndMakeActive());
        auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
        auto shot = [&] (const char* name)
        {
            auto png = outDir.getChildFile (juce::String (name) + ".png");
            png.deleteFile();
            if (auto os = png.createOutputStream())
                juce::PNGImageFormat().writeImageToStream (ed.createComponentSnapshot (ed.getLocalBounds()), *os);
            std::cout << "PNG: " << png.getFullPathName() << "\n";
        };
        ed.setPage (DiapasonEditor::kArpPage);
        auto& page = ed.getArpView();
        auto& grid = page.getGrid();
        report (U ("Arp ページが開き、拍の並びが収まる"), page.isVisible() && ! ed.getScopeView().isVisible() && fm.editorPage.load() == DiapasonEditor::kArpPage
                    && grid.laneArea (ArpParam::play).getBottom() <= grid.getHeight(),
                juce::String (grid.laneArea (ArpParam::play).getBottom()) + " / " + juce::String (grid.getHeight()));

        auto mouse = [&] (juce::Point<float> p, int clicks = 1)
        {
            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0,
                                     &grid, &grid, juce::Time::getCurrentTime(), p, juce::Time::getCurrentTime(), clicks, false);
        };
        auto at = [&] (int lane, int step, float height) { const auto c = grid.cell (lane, step).reduced (0.0f, 3.0f); return juce::Point<float> (c.getCentreX(), c.getBottom() - height * c.getHeight()); };
        fm.clearHistory();
        grid.mouseDown (mouse (at (ArpParam::velocity, 0, 0.99f)));
        grid.mouseDrag (mouse (at (ArpParam::velocity, 8, 0.2f)));
        grid.mouseUp (mouse (at (ArpParam::velocity, 8, 0.2f)));
        const float mid = raw ("arpV5");
        report (U ("なぞって描く: 飛ばした拍も埋まり、元に戻すは 1 回"), raw ("arpV1") > 95.0f && std::abs (raw ("arpV9") - 20.0f) < 3.0f && mid > 50.0f && mid < 70.0f && raw ("arpV10") == 100.0f
                    && fm.undo() && raw ("arpV5") == 100.0f && raw ("arpV9") == 100.0f && ! fm.canUndo(), juce::String (mid, 1));
        grid.mouseDown (mouse (at (ArpParam::play, 2, 0.5f)));
        grid.mouseDrag (mouse (at (ArpParam::play, 4, 0.5f)));
        grid.mouseUp (mouse (at (ArpParam::play, 4, 0.5f)));
        grid.mouseDown (mouse (at (ArpParam::octave, 1, 1.0f)));
        grid.mouseUp (mouse (at (ArpParam::octave, 1, 1.0f)));
        grid.mouseDown (mouse (at (ArpParam::gate, 0, 1.0f)));
        grid.mouseUp (mouse (at (ArpParam::gate, 0, 1.0f)));
        const juce::Point<float> number (grid.cell (0, 11).getCentreX(), 8.0f);
        grid.mouseDown (mouse (number));
        grid.mouseUp (mouse (number));
        report (U ("休み・オクターブ・Tie・長さをクリックで"), raw ("arpS2") == 1.0f && raw ("arpS3") + raw ("arpS4") + raw ("arpS5") == 0.0f && raw ("arpO2") == 2.0f && raw ("arpG1") == 100.0f && raw ("arpLen") == 12.0f,
                juce::String (raw ("arpO2")) + ", " + juce::String (raw ("arpG1")) + ", " + juce::String (raw ("arpLen")));
        grid.mouseDoubleClick (mouse (at (ArpParam::octave, 1, 1.0f), 2));
        grid.mouseUp (mouse (at (ArpParam::octave, 1, 1.0f), 2));
        const bool back = raw ("arpO2") == 0.0f;
        page.getResetButton().onClick();
        report (U ("ダブルクリックと Reset Steps"), back && raw ("arpG1") == 50.0f && raw ("arpS3") == 1.0f && raw ("arpLen") == 12.0f);

        const auto offColour = ed.getArpPageButton().findColour (juce::TextButton::textColourOnId);
        setParamValue (fm, "arpOn", 1.0f);
        ed.tickForTest();
        report (U ("入れている間はページ名が橙"), offColour != UIColours::carrier && ed.getArpPageButton().findColour (juce::TextButton::textColourOnId) == UIColours::carrier);

        // 描いた並びを弾いている画面
        setParamValue (fm, "arpMode", 2.0f);
        setParamValue (fm, "arpOct", 1.0f);
        setParamValue (fm, "arpLen", 16.0f);
        for (int k = 0; k < ArpParam::kSteps; ++k)
        {
            setParamValue (fm, ArpParam::stepId (ArpParam::velocity, k).toRawUTF8(), k % 4 == 0 ? 100.0f : 45.0f + 5.0f * (float) (k % 7));
            setParamValue (fm, ArpParam::stepId (ArpParam::gate, k).toRawUTF8(), k == 5 ? 100.0f : 20.0f + 10.0f * (float) (k % 6));
            setParamValue (fm, ArpParam::stepId (ArpParam::octave, k).toRawUTF8(), k == 3 ? 1.0f : k == 10 ? -1.0f : k == 7 ? 2.0f : 0.0f);
            setParamValue (fm, ArpParam::stepId (ArpParam::play, k).toRawUTF8(), k == 6 || k == 9 ? 0.0f : 1.0f);
        }
        std::vector<TimedMidi> e;
        for (int n : chord)
            e.push_back ({ 0, 0, on (n) });
        runMidi (fm, e, blockAt (0.55));
        page.refreshForTest();
        report (U ("今の拍"), fm.arpStepShown.load() == 4, juce::String (fm.arpStepShown.load()));
        shot ("arp_ja");
        Lang::set (Lang::Id::en, false);
        ed.applyLanguage();
        shot ("arp_en");
        Lang::set (Lang::Id::ja, false);
        ed.applyLanguage();

        // Scope: 2D ↔ 3D。3 秒ぶんの履歴。消えた音が奥へ流れ去るまで描き続け、そのあとは休む
        ed.setPage (3);
        auto& scope = ed.getScopeView();
        for (int k = 0; k < 70; ++k)
        {
            runMidi (fm, {}, 5);
            scope.refreshForTest();
        }
        report (U ("Scope: 3 秒ぶんの履歴"), scope.getHistorySize() == 60, juce::String (scope.getHistorySize()));
        shot ("scope_2d");
        auto& sw = scope.getViewSwitch();
        auto click = [&] (bool right)
        {
            const juce::Point<float> p ((float) sw.getWidth() * (right ? 0.75f : 0.25f), (float) sw.getHeight() * 0.5f);
            sw.mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &sw, &sw,
                                            juce::Time::getCurrentTime(), p, juce::Time::getCurrentTime(), 1, false));
        };
        click (true);
        const bool to3D = scope.isView3D() && fm.scope3D.load();
        shot ("scope_3d");
        // 描く時間（20 回/秒で描くので、画面の仕事をふさがない長さに）。2D と比べる
        auto paintMs = [&scope]
        {
            // 画面の GPU の描画を使わず、CPU だけで描かせる（画像の書き出しの時間を含めないように。いちばん遅い場合の目安）
            juce::Image image (juce::Image::ARGB, scope.getWidth(), scope.getHeight(), true, juce::SoftwareImageType());
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int k = 0; k < 20; ++k)
            {
                juce::Graphics g (image);
                scope.paintEntireComponent (g, true);
            }
            return (juce::Time::getMillisecondCounterHiRes() - t0) / 20.0;
        };
        paintMs();
        const double ms3 = paintMs();
        scope.setView3D (false);
        const double ms2 = paintMs();
        scope.setView3D (true);
        report (U ("Scope: 3D を描く時間"), ms3 < 25.0, juce::String (ms3, 1) + " ms (2D " + juce::String (ms2, 1) + " ms)");
        fm.scope3D = false;
        ed.tickForTest();
        const bool follows = ! scope.isView3D();
        click (true);
        click (false);
        report (U ("Scope: クリックで切り替え、プロジェクトの設定にも従う"), to3D && follows && ! scope.isView3D() && ! fm.scope3D.load());
        runMidi (fm, { { 0, 0, cc (120, 0) } }, 200);
        int refreshed = 0;
        for (int k = 0; k < 120; ++k)
        {
            runMidi (fm, {}, 5);
            refreshed += scope.refreshForTest() ? 1 : 0;
        }
        report (U ("Scope: 音が流れ去ってから休む"), refreshed >= 60 && refreshed < 119, juce::String (refreshed));
        fm.editorBeingDeleted (editor.get());
    }
    return ok;
}

// 複数のインスタンス: 3 つを同時に作って画面も開き、別々のスレッドで違う音色（1 つは別の音律）を鳴らす。
//   1 つだけで鳴らしたときと音がビット単位で同じなら、インスタンスどうしで干渉していない
bool multiInstanceTest()
{
    auto U = [] (const char* t) { return juce::String::fromUTF8 (t); };
    const auto factory = juce::File::getCurrentWorkingDirectory().getChildFile ("Voices").getChildFile (FactoryVoices::kBank);
    const char* names[] = { "Copper Lead", "Bimetal Pad", "Glass Tine" };
    auto make = [&] (int i)
    {
        std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
        proc->setPlayConfigDetails (0, 2, kSr, kBlock);
        proc->prepareToPlay (kSr, kBlock);
        auto& fm = dynamic_cast<DiapasonProcessor&> (*proc);
        juce::String msg;
        fm.loadVoice (factory.getChildFile (juce::String (names[i]) + ".hfm"), msg);
        setParamValue (fm, "playMode", 0.0f);
        if (i == 2)
        {
            Tuning::Settings meantone;
            meantone.preset = "meantone";
            fm.setTuning (meantone, msg);
        }
        return proc;
    };
    auto play = [] (juce::AudioProcessor& proc) { return renderNotes (proc, { 48, 55, 60, 64 }, 1.0, 1.5); };

    // 1 つずつ（ほかのインスタンスがない状態）
    std::vector<juce::AudioBuffer<float>> refs;
    for (int i = 0; i < 3; ++i)
    {
        auto proc = make (i);
        refs.push_back (play (*proc));
    }

    // 3 つ同時。画面を開いたまま、3 つのスレッドで同時に鳴らす（3 回くり返す）
    bool same = true;
    float worst = 0.0f;
    for (int round = 0; round < 3; ++round)
    {
        std::vector<std::unique_ptr<juce::AudioProcessor>> procs;
        std::vector<std::unique_ptr<juce::AudioProcessorEditor>> editors;
        for (int i = 0; i < 3; ++i)
        {
            procs.push_back (make (i));
            editors.emplace_back (procs.back()->createEditorIfNeeded());
        }
        std::vector<juce::AudioBuffer<float>> outs (3);
        std::vector<std::thread> threads;
        for (int i = 0; i < 3; ++i)
            threads.emplace_back ([&, i] { outs[(size_t) i] = play (*procs[(size_t) i]); });
        for (auto& t : threads)
            t.join();
        for (int i = 0; i < 3; ++i)
        {
            const auto& a = outs[(size_t) i];
            const auto& b = refs[(size_t) i];
            if (a.getNumSamples() != b.getNumSamples())
            {
                same = false;
                continue;
            }
            for (int ch = 0; ch < 2; ++ch)
                for (int n = 0; n < a.getNumSamples(); ++n)
                    worst = std::max (worst, std::abs (a.getSample (ch, n) - b.getSample (ch, n)));
        }
        for (int i = 0; i < 3; ++i)
        {
            procs[(size_t) i]->editorBeingDeleted (editors[(size_t) i].get());
            editors[(size_t) i].reset();
        }
    }
    same = same && worst == 0.0f;
    std::cout << (same ? "OK  " : "NG  ")
              << U ("複数のインスタンス: 3 つ同時（画面あり・別スレッド・1 つは別の音律）でも、1 つずつ鳴らしたときと音がビット単位で同じ（3 回）")
              << ": " << juce::String (worst) << "\n";
    return same;
}

// 紹介動画の音: 台本（1 行 1 命令、先頭は秒）どおりに鳴らして WAV に書き出す（--video <台本> <出力.wav>）
//   <秒> init                      … Init に戻す
//   <秒> load <音色.hfm>            … 音色を読み込む
//   <秒> set <id> <値>              … パラメーターを実際の値で設定
//   <秒> ramp <id> <始め> <終わり> <長さ秒> … 一定の速さで動かす（ブロックごと）
//   <秒> on <ノート> <ベロシティ> / <秒> off <ノート>
//   <秒> page <番号>               … 画面のページ（DiapasonEditor::setPage の番号）
//   <秒> scope3d <0/1>             … Scope ページを 3D で見るか
//   <秒> keys <0/1>                … 1 なら Mini Scope の代わりに Mini Keyboard を出す
//   <秒> snap <倍率>               … 画面の PNG の大きさ（1 = 幅 1200）
//   <秒> end                       … 全体の長さ
//   frames を渡すと、f0〜f1 秒の画面（Mini Keyboard を隠し、Mini Scope を出す）を fps ごとに PNG で保存する
struct VideoFrames { juce::File dir; double t0 = 0, t1 = 0, fps = 30; };

bool renderVideoScript (DiapasonProcessor& fm, const juce::File& script, const juce::File& outWav, const VideoFrames* frames = nullptr)
{
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    std::vector<ScopeView*> scopes;
    int frameNo = 0;
    double nextScope = 0.0;
    int page = -1;            // 台本の page（なければ今のページのまま）
    bool showKeys = false;    // 台本の keys
    float snapScale = 1.0f;   // 台本の snap
    auto applyView = [&]
    {
        auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
        ed.setMiniKeyboardShown (showKeys);
        ed.setMiniScopeShown (! showKeys);
        if (page >= 0)
            ed.setPage (page);
    };
    auto captureUpTo = [&] (double tNow)
    {
        if (frames == nullptr)
            return;
        while (true)
        {
            const double tf = frames->t0 + frameNo / frames->fps;
            if (tf > frames->t1 || tf > tNow)
                return;
            if (editor == nullptr)
            {
                // 音色を読み込んだ後で画面を作る（名前やつまみが今の音色になる）
                fm.miniKeyboardShown = showKeys;
                fm.miniScopeShown = ! showKeys;
                editor.reset (fm.createEditorIfNeeded());
                auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
                applyView();
                ed.refreshForTest();
                ed.tickForTest();
                std::function<void (juce::Component&)> find = [&] (juce::Component& c)
                {
                    if (auto* s = dynamic_cast<ScopeView*> (&c))
                        scopes.push_back (s);
                    for (auto* child : c.getChildren())
                        find (*child);
                };
                find (*editor);
                frames->dir.createDirectory();
                nextScope = tf;
            }
            while (nextScope <= tf)  // スコープは本物と同じ 1 秒 20 回で更新
            {
                for (auto* s : scopes)
                    if (s->isVisible())
                        s->refreshForTest();
                nextScope += 1.0 / 20.0;
            }
            // タイマーは動かないので、つまみ・音色名・アルペジエーターの位置もここで合わせる
            auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
            ed.tickForTest();
            ed.getArpView().refreshForTest();
            const auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, snapScale);
            auto png = frames->dir.getChildFile (juce::String::formatted ("frame_%05d.png", frameNo));
            png.deleteFile();
            if (auto os = png.createOutputStream())
                juce::PNGImageFormat().writeImageToStream (img, *os);
            ++frameNo;
        }
    };

    struct Cmd { double t; juce::StringArray a; };
    std::vector<Cmd> cmds;
    double total = 0.0;
    for (auto line : juce::StringArray::fromLines (script.loadFileAsString()))
    {
        line = line.upToFirstOccurrenceOf ("#", false, false).trim();
        if (line.isEmpty())
            continue;
        auto a = juce::StringArray::fromTokens (line, " \t", "\"");
        a.removeEmptyStrings();
        for (auto& s : a)
            s = s.unquoted();
        const double t = a[0].getDoubleValue();
        if (a[1] == "end")
            total = t;
        cmds.push_back ({ t, a });
    }
    std::stable_sort (cmds.begin(), cmds.end(), [] (const Cmd& x, const Cmd& y) { return x.t < y.t; });
    if (total <= 0.0)
    {
        std::cout << "NG  end がない\n";
        return false;
    }

    auto param = [&] (const juce::String& id) -> juce::RangedAudioParameter*
    {
        auto* p = fm.apvts.getParameter (id);
        if (p == nullptr)
            std::cout << "NG  パラメーターがない: " << id << "\n";
        return p;
    };
    auto setReal = [&] (const juce::String& id, float v)
    {
        if (auto* p = param (id))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    };

    struct Ramp { juce::String id; double t0, dur; float from, to; };
    std::vector<Ramp> ramps;
    bool ok = true;
    const int blocks = (int) std::ceil (total * kSr / kBlock);
    juce::AudioBuffer<float> all (2, blocks * kBlock), buf (2, kBlock);
    juce::MidiBuffer midi;
    size_t next = 0;
    for (int b = 0; b < blocks; ++b)
    {
        const double tb = (double) b * kBlock / kSr, te = (double) (b + 1) * kBlock / kSr;
        midi.clear();
        for (; next < cmds.size() && cmds[next].t < te; ++next)
        {
            const auto& c = cmds[next];
            const auto& op = c.a[1];
            const int pos = juce::jlimit (0, kBlock - 1, (int) ((c.t - tb) * kSr));
            if (op == "init")
                fm.initVoice();
            else if (op == "load")
            {
                juce::String msg;
                if (! fm.loadVoice (juce::File (c.a[2]), msg))
                {
                    std::cout << "NG  " << c.a[2] << ": " << msg << "\n";
                    ok = false;
                }
            }
            else if (op == "set")
                setReal (c.a[2], c.a[3].getFloatValue());
            else if (op == "scope3d")
                fm.scope3D = c.a[2].getIntValue() != 0;
            else if (op == "snap")
                snapScale = c.a[2].getFloatValue();
            else if (op == "page" || op == "keys")
            {
                if (op == "page")
                    page = c.a[2].getIntValue();
                else
                    showKeys = c.a[2].getIntValue() != 0;
                if (editor != nullptr)
                    applyView();
            }
            else if (op == "ramp")
                ramps.push_back ({ c.a[2], c.t, c.a[5].getDoubleValue(), c.a[3].getFloatValue(), c.a[4].getFloatValue() });
            else if (op == "on")
                midi.addEvent (juce::MidiMessage::noteOn (1, c.a[2].getIntValue(), (juce::uint8) c.a[3].getIntValue()), pos);
            else if (op == "off")
                midi.addEvent (juce::MidiMessage::noteOff (1, c.a[2].getIntValue()), pos);
        }
        for (const auto& r : ramps)
            if (tb >= r.t0 && tb <= r.t0 + r.dur + (double) kBlock / kSr)
            {
                const double x = juce::jlimit (0.0, 1.0, (tb - r.t0) / juce::jmax (1e-6, r.dur));
                setReal (r.id, r.from + (r.to - r.from) * (float) x);
            }
        buf.clear();
        fm.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch)
            all.copyFrom (ch, b * kBlock, buf, ch, 0, kBlock);
        captureUpTo (te);
    }
    if (editor != nullptr)
        fm.editorBeingDeleted (editor.get());
    editor.reset();
    if (frames != nullptr)
        std::cout << "frames " << frameNo << "\n";
    writeWav (outWav, all);
    std::cout << (ok ? "OK  " : "NG  ") << outWav.getFullPathName() << "\n";
    return ok;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    FactoryVoices::autoInstallEnabled() = false;  // 画面を作っても本物の Voices に書き出さない
    DiapasonEditor::testScale() = 1.0f;          // 画面は 100% で作る（settings.json の拡大率を見ない）
    DiapasonEditor::ignoreScreenLimit() = true;  // この PC の画面の大きさに左右されない

    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    proc->setPlayConfigDetails (0, 2, kSr, kBlock);
    proc->prepareToPlay (kSr, kBlock);
    auto& fm = dynamic_cast<DiapasonProcessor&> (*proc);
    bool allOk = true;

    // --as-digital: .syx の音色を Digital で鳴らす（引数の並びからは取り除く）
    std::vector<char*> args (argv, argv + argc);
    const auto asDigital = std::remove_if (args.begin(), args.end(), [] (char* a) { return juce::String (a) == "--as-digital"; });
    const bool syxDigital = asDigital != args.end();
    args.erase (asDigital, args.end());
    const auto fbFreqArg = std::remove_if (args.begin(), args.end(), [] (char* a) { return juce::String (a) == "--fb-freq"; });
    const bool fbFreq = fbFreqArg != args.end();
    args.erase (fbFreqArg, args.end());
    // 画面の言語: 検査は日本語の文言で確かめるので既定は日本語（設定には書かない）。--lang en で英語の画面
    const auto langEnArg = std::remove_if (args.begin(), args.end(), [] (char* a) { return juce::String (a) == "--lang-en"; });
    Lang::set (langEnArg != args.end() ? Lang::Id::en : Lang::Id::ja, false);
    args.erase (langEnArg, args.end());
    std::vector<std::pair<juce::String, float>> overrides;
    for (size_t a = 1; a + 1 < args.size();)
    {
        if (juce::String (args[a]) == "--set")
        {
            const juce::String kv (args[a + 1]);
            overrides.emplace_back (kv.upToFirstOccurrenceOf ("=", false, false), kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
            args.erase (args.begin() + (std::ptrdiff_t) a, args.begin() + (std::ptrdiff_t) a + 2);
        }
        else
            ++a;
    }
    argc = (int) args.size();
    argv = args.data();

    // ---- CPU負荷 / 差し替えテスト ----
    // --bench: CPU 負荷。48 / 96 kHz で、Init・同梱の音色・重い設定（ユニゾン 8 とエフェクト全部）
    if (argc >= 2 && juce::String (argv[1]) == "--bench")
    {
        juce::String msg;
        const auto factory = juce::File::getCurrentWorkingDirectory().getChildFile ("Voices").getChildFile (FactoryVoices::kBank);
        struct Case { const char* name; std::function<void()> setup; };
        const Case cases[] = {
            { "Init", [&] { fm.initVoice(); setParamValue (fm, "playMode", 0.0f); } },  // Init は Play Mode を残すので Poly に
            { "Copper Lead (Analog)", [&] { fm.loadVoice (factory.getChildFile ("Copper Lead.hfm"), msg); } },
            { "Bimetal Pad (Hybrid)", [&] { fm.loadVoice (factory.getChildFile ("Bimetal Pad.hfm"), msg); } },
            { "Glass Tine (Digital)", [&] { fm.loadVoice (factory.getChildFile ("Glass Tine.hfm"), msg); } },
            { "Heavy: Copper Lead + Unison 8 + all FX", [&]
              {
                  fm.loadVoice (factory.getChildFile ("Copper Lead.hfm"), msg);
                  setParamValue (fm, "unison", 8.0f);
                  for (const char* id : { "fxEnable", "tremoloOn", "chorusOn", "delayOn", "reverbOn" })
                      setParamValue (fm, id, 1.0f);
              } },
        };
        for (const double sr : { 48000.0, 96000.0 })
            for (const auto& c : cases)
            {
                c.setup();
                std::cout << "== " << c.name << "  @ " << (int) sr << " Hz ==\n";
                benchmark (fm, sr);
            }
        return 0;
    }
    if (argc >= 3 && juce::String (argv[1]) == "--steal")
    {
        const juce::File outDir { juce::String (argv[2]) };
        outDir.createDirectory();
        fm.initVoice();
        const bool ok = stealTest (fm, outDir);
        std::cout << (ok ? "OK" : "NG") << "\n";
        return ok ? 0 : 1;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--unison")
    {
        const juce::File outDir { juce::String (argv[2]) };
        outDir.createDirectory();
        const bool ok = unisonTest (fm, outDir, argc >= 4 ? juce::File (juce::String (argv[3])) : juce::File());
        return ok ? 0 : 1;
    }

    if (args.size() >= 3 && juce::String (args[1]) == "--manual-shots")
    {
        const juce::File outDir { juce::String (args[2]) };
        outDir.createDirectory();
        return manualShots (fm, outDir) ? 0 : 1;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--library")
    {
        const juce::File outDir { juce::String (argv[2]) };
        outDir.createDirectory();
        const bool ok = libraryTest (fm, outDir) & organizerTest (fm, outDir) & importTest (fm, outDir) & voiceFolderTest (fm, outDir) & oscColumnTest (fm, outDir) & miniKeyboardTest (fm, outDir) & factoryVoicesTest (outDir);
        std::cout << (ok ? "OK" : "NG") << "\n";
        return ok ? 0 : 1;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--voice")
    {
        const juce::File outDir { juce::String (argv[2]) };
        outDir.createDirectory();
        const bool ok = voiceFileTest (fm, outDir);
        snapshot (*proc, outDir, "voice_main", 0);
        snapshot (*proc, outDir, "voice_save", 0, -1, true);
        std::cout << (ok ? "OK" : "NG") << "\n";
        return ok ? 0 : 1;
    }

    // --video <台本> <出力.wav>: 紹介動画の音
    //   続けて <画面の出力フォルダー> <開始秒> <終了秒> <fps> を渡すと、その間の画面も PNG で保存する
    if (argc >= 4 && juce::String (argv[1]) == "--video")
    {
        VideoFrames vf;
        if (argc >= 8)
            vf = { juce::File (juce::String (argv[4])), juce::String (argv[5]).getDoubleValue(),
                   juce::String (argv[6]).getDoubleValue(), juce::String (argv[7]).getDoubleValue() };
        return renderVideoScript (fm, juce::File (juce::String (argv[2])), juce::File (juce::String (argv[3])), argc >= 8 ? &vf : nullptr) ? 0 : 1;
    }

    // --audition <.hfm のフォルダー> <出力先>: 同梱の音色の試し弾き（WAV と、保存し直した .hfm）
    if (argc >= 4 && juce::String (argv[1]) == "--audition")
    {
        const juce::File outDir { juce::String (argv[3]) };
        outDir.createDirectory();
        const bool ok = auditionVoices (fm, juce::File (juce::String (argv[2])), outDir);
        std::cout << (ok ? "OK" : "NG") << "\n";
        return ok ? 0 : 1;
    }

    // --lang-switch <出力フォルダ>: 日本語で開いた画面を英語に切り替え、文言が入れ替わるかと画面（PNG）
    if (argc >= 3 && juce::String (argv[1]) == "--lang-switch")
    {
        const juce::File outDir { juce::String (argv[2]) };
        outDir.createDirectory();
        Lang::set (Lang::Id::ja, false);
        std::unique_ptr<juce::AudioProcessorEditor> editor { fm.createEditorIfNeeded() };
        auto& ed = dynamic_cast<DiapasonEditor&> (*editor);
        ed.setPage (4);
        auto& lib = ed.getLibrary();
        bool ok = true;
        auto check = [&] (const juce::String& name, bool good, const juce::String& detail)
        {
            std::cout << (good ? "OK  " : "NG  ") << name << "  " << detail << "\n";
            ok &= good;
        };
        auto shot = [&] (const juce::String& tag)
        {
            auto png = outDir.getChildFile ("lang_" + tag + ".png");
            png.deleteFile();
            if (auto os = png.createOutputStream())
                juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), *os);
        };
        auto findButton = [&] (juce::Component& root, const juce::String& text)
        {
            std::function<bool (juce::Component&)> find = [&] (juce::Component& c)
            {
                if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getButtonText() == text)
                    return true;
                for (auto* child : c.getChildren())
                    if (find (*child))
                        return true;
                return false;
            };
            return find (root);
        };
        check ("JA: Library のボタン", findButton (lib, juce::String::fromUTF8 ("再読込")), "");
        shot ("ja");
        Lang::set (Lang::Id::en, false);
        ed.applyLanguage();
        check ("EN: Library のボタン", findButton (lib, "Rescan") && ! findButton (lib, juce::String::fromUTF8 ("再読込")), "");
        check ("EN: 整理画面のボタン（矢印が化けない）", findButton (lib.getOrganizer(), juce::String::fromUTF8 ("Copy \xe2\x86\x92")), "");
        check ("EN: ノブの説明", ParamHelp::text ("op1_coarse").startsWith ("Coarse\nFrequency ratio"), ParamHelp::text ("op1_coarse"));
        shot ("en");
        lib.setOrganizing (true);
        {
            // 選択中の項目（カテゴリーの「なし」）の表示も替わる
            bool none = false;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c)
            {
                if (auto* box = dynamic_cast<juce::ComboBox*> (&c); box != nullptr && box->getText() == "(none)")
                    none = true;
                for (auto* child : c.getChildren())
                    find (*child);
            };
            find (lib.getOrganizer());
            check ("EN: 選択中のコンボボックスの表示", none, "");
        }
        shot ("en_organizer");
        lib.setOrganizing (false);
        Lang::set (Lang::Id::ja, false);
        ed.applyLanguage();
        check ("JA に戻す", findButton (lib, juce::String::fromUTF8 ("再読込")) && ParamHelp::text ("op1_coarse").contains (juce::String::fromUTF8 ("倍率")), "");
        shot ("ja_back");
        fm.editorBeingDeleted (editor.get());
        editor.reset();
        std::cout << (ok ? "OK" : "NG") << "\n";
        return ok ? 0 : 1;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--arp")
    {
        const juce::File outDir { juce::String (argv[2]) };
        outDir.createDirectory();
        const bool ok = arpTest (outDir);
        std::cout << (ok ? "OK" : "NG") << "\n";
        return ok ? 0 : 1;
    }

    if (argc >= 2 && juce::String (argv[1]) == "--review")
    {
        const bool ok = reviewTest (fm) & hostTest() & multiInstanceTest() & aboutTest (fm);
        std::cout << (ok ? "OK" : "NG") << "\n";
        return ok ? 0 : 1;
    }

    if (argc >= 2 && juce::String (argv[1]) == "--realtime")
    {
        const bool ok = realtimeTest();
        std::cout << (ok ? "OK" : "NG") << "\n";
        return ok ? 0 : 1;
    }

    // --scope-bench: ミニスコープの 1 回分の更新にかかる時間と、無音・停止で計算を省けているか
    if (argc >= 2 && juce::String (argv[1]) == "--scope-bench")
    {
        fm.initVoice();
        ScopeView view (fm.scopeTap, true);
        view.setSize (700, 120);
        juce::AudioBuffer<float> buf (2, kBlock);
        juce::MidiBuffer midi;
        auto run = [&] (double seconds, int note, bool on)
        {
            for (int b = 0; b < (int) (seconds * kSr / kBlock); ++b)
            {
                midi.clear();
                if (b == 0 && note > 0)
                    midi.addEvent (on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, note), 0);
                buf.clear();
                proc->processBlock (buf, midi);
            }
        };
        bool ok = true;
        for (int note : { 28, 69 })
        {
            run (1.0, note, true);
            const int n = 200;
            const auto t0 = juce::Time::getHighResolutionTicks();
            int worked = 0;
            for (int i = 0; i < n; ++i)
            {
                run (1.0 / 20.0, 0, true);
                worked += view.refreshForTest() ? 1 : 0;
            }
            const double ms = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) * 1000.0 / n;
            std::cout << "note " << note << ": " << juce::String (ms, 3) << " ms / tick (incl. audio), worked " << worked << "/" << n << "\n";
            ok &= worked == n;
            run (3.0, note, false);
        }
        // 処理だけを測る（音は止めない）
        run (1.0, 28, true);
        {
            const int n = 200;
            double total = 0.0;
            for (int i = 0; i < n; ++i)
            {
                run (1.0 / 20.0, 0, true);
                const auto t0 = juce::Time::getHighResolutionTicks();
                view.refreshForTest();
                total += juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
            }
            std::cout << "refresh only (note 28): " << juce::String (total * 1000.0 / n, 3) << " ms / tick\n";
        }
        // 処理が呼ばれなくなったとき: しばらくで止まる
        int stale = 0;
        for (int i = 0; i < 200; ++i)
            stale += view.refreshForTest() ? 1 : 0;
        std::cout << "no new audio: worked " << stale << "/200\n";
        ok &= stale > 0 && stale <= 41;
        // 無音: スペクトルが落ちきったら止まる
        run (0.1, 28, false);
        int quietWorked = 0, lastWork = -1;
        for (int i = 0; i < 400; ++i)
        {
            run (1.0 / 20.0, 0, true);
            if (view.refreshForTest())
            {
                ++quietWorked;
                lastWork = i;
            }
        }
        std::cout << "silence: worked " << quietWorked << "/400, last at tick " << lastWork << "\n";
        ok &= lastWork >= 0 && lastWork < 399;
        // 音が戻れば再開
        run (0.2, 69, true);
        const bool resumed = view.refreshForTest();
        std::cout << "resume: " << (resumed ? "yes" : "no") << "\n";
        ok &= resumed;
        std::cout << (ok ? "OK" : "NG") << "\n";
        return ok ? 0 : 1;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--scope")
    {
        const juce::File outDir { juce::String (argv[2]) };
        outDir.createDirectory();
        std::vector<int> notes { 69 };
        juce::String tag = "scope_init";
        if (argc >= 5)
        {
            juce::MemoryBlock mb;
            juce::String msg;
            const juce::File syx { juce::String (argv[3]) };
            if (! syx.loadFileAsData (mb) || ! fm.loadSyx (mb, syx.getFileNameWithoutExtension(), msg))
                return 1;
            fm.setSyxOscDigital (syxDigital);
            fm.applyBankVoice (juce::String (argv[4]).getIntValue() - 1);
            tag = "scope_" + syx.getFileNameWithoutExtension() + "_" + juce::String (argv[4]);
            if (argc >= 6)
            {
                notes.clear();
                for (const auto& t : juce::StringArray::fromTokens (argv[5], ",", ""))
                    notes.push_back (t.getIntValue());
            }
        }
        else
            fm.initVoice();

        juce::AudioBuffer<float> buf (2, kBlock);
        juce::MidiBuffer midi;
        for (int b = 0; b < (int) (0.6 * kSr / kBlock); ++b)
        {
            midi.clear();
            if (b == 0)
                for (int n : notes)
                    midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
            buf.clear();
            proc->processBlock (buf, midi);
        }
        snapshot (*proc, outDir, tag, 3);
        snapshot (*proc, outDir, tag + "_main", 0);  // 画面下のミニスコープ
        return 0;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--digital")
    {
        const juce::File outDir { juce::String (argv[2]) };
        outDir.createDirectory();
        const bool ok = digitalTest (fm, outDir);
        return ok ? 0 : 1;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--mono")
    {
        const juce::File outDir { juce::String (argv[2]) };
        outDir.createDirectory();
        const bool ok = monoTest (fm, outDir);
        return ok ? 0 : 1;
    }

    // ---- .syx モード ----
    if (argc >= 4 && juce::String (argv[1]) == "--syx")
    {
        const juce::File syx { juce::String (argv[2]) };
        const juce::File outDir { juce::String (argv[3]) };
        outDir.createDirectory();

        juce::MemoryBlock mb;
        juce::String msg;
        if (! syx.loadFileAsData (mb) || ! fm.loadSyx (mb, syx.getFileNameWithoutExtension(), msg))
        {
            std::cout << "読み込み失敗: " << msg << "\n";
            return 1;
        }
        std::cout << syx.getFileName() << ": " << msg << "\n";

        // 5つ目の引数: 鳴らすノート番号（カンマ区切り）。省略時は和音
        std::vector<int> notes { 48, 60, 64 };
        if (argc >= 5)
        {
            notes.clear();
            for (const auto& t : juce::StringArray::fromTokens (argv[4], ",", ""))
                notes.push_back (t.getIntValue());
        }

        fm.setSyxOscDigital (syxDigital);
        const auto names = fm.getBankVoiceNames();
        for (int i = 0; i < names.size(); ++i)
        {
            fm.applyBankVoice (i);
            if (fbFreq)
                setParamValue (fm, "fbMode", 1.0f);
            for (const auto& [id, v] : overrides)
                setParamValue (fm, id.toRawUTF8(), v);
            const auto all = renderNotes (*proc, notes, 2.0, 2.5);
            const auto label = juce::String (i + 1).paddedLeft ('0', 2) + " " + names[i];
            allOk &= report (label, all);
            writeWav (outDir.getChildFile (syx.getFileNameWithoutExtension() + "_" + juce::String (i + 1).paddedLeft ('0', 2)
                                           + "_" + safeName (names[i]) + ".wav"), all);
        }
        fm.applyBankVoice (0);
        for (int page = 0; page < 4; ++page) // Main, Keyboard / Osc, LFO / Pitch EG, Scope
            snapshot (*proc, outDir, "syx_page" + juce::String (page + 1), page);
        snapshot (*proc, outDir, "syx_egzoom_op1", 0, 0);
        snapshot (*proc, outDir, "syx_egzoom_pitch", 0, 6);
        snapshot (*proc, outDir, "syx_egzoom_all", 0, 7);
        return allOk ? 0 : 1;
    }

    // ---- 初期音色モード ----
    const juce::File outDir = argc > 1 ? juce::File (juce::String (argv[1]))
                                       : juce::File::getCurrentWorkingDirectory().getChildFile ("renders");
    outDir.createDirectory();

    fm.initVoice();
    const auto all = renderNotes (*proc, { 60, 64, 67 }, 2.0, 2.5);
    allOk &= report ("Init", all);
    writeWav (outDir.getChildFile ("init.wav"), all);
    snapshot (*proc, outDir, "init");

    // オペレーター On/Off: キャリアのOP1をOffにすると無音、モジュレーターをOffにした画面も保存
    fm.toggleOperator (0);
    const float offPeak = renderNotes (*proc, { 60 }, 0.5, 0.1).getMagnitude (0, 0, (int) (0.6 * kSr / kBlock) * kBlock);
    std::cout << (offPeak < 1.0e-4f ? "OK  " : "NG  ") << "OP1 off -> peak " << offPeak << "\n";
    allOk &= offPeak < 1.0e-4f; // -80dB未満（直前の音のフィルター残りは許容）
    fm.toggleOperator (0);
    fm.toggleOperator (2);
    fm.toggleOperator (4);
    snapshot (*proc, outDir, "opoff");
    fm.initVoice();

    // 引数2つ目以降のアルゴリズム番号の結線図
    for (int a = 2; a < argc; ++a)
    {
        fm.apvts.getParameter ("algorithm")->setValueNotifyingHost (
            fm.apvts.getParameter ("algorithm")->convertTo0to1 ((float) juce::String (argv[a]).getIntValue()));
        snapshot (*proc, outDir, "alg" + juce::String (argv[a]));
    }
    return allOk ? 0 : 1;
}
