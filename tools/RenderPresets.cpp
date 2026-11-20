// 確認用ツール: 音色をオフラインで鳴らし、ピーク/RMS/NaNを表示してWAVに書き出す。
// 使い方:
//   AnalogFMRender.exe <出力フォルダ> [アルゴリズム番号...]   … 初期音色＋画面のスナップショット
//   AnalogFMRender.exe --syx <file.syx> <出力フォルダ> [ノート,...] … .syx の全音色（＋画面3ページ）
//   AnalogFMRender.exe --bench                                  … CPU負荷（同時発音数ごと）
//   AnalogFMRender.exe --steal <出力フォルダ>                    … 音の差し替え時のクリック検査
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <iostream>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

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

void snapshot (juce::AudioProcessor& proc, const juce::File& outDir, const juce::String& tag, int page = 0)
{
    // 画面はタイマーで更新されるため、毎回作り直して最新の状態を反映させる
    std::unique_ptr<juce::AudioProcessorEditor> editor { proc.createEditorIfNeeded() };
    if (editor == nullptr)
        return;
    if (auto* fmEditor = dynamic_cast<AnalogFMEditor*> (editor.get()))
        fmEditor->setPage (page);
    const auto img = editor->createComponentSnapshot (editor->getLocalBounds());
    auto png = outDir.getChildFile ("editor_" + tag + ".png");
    png.deleteFile();
    if (auto os = png.createOutputStream())
        juce::PNGImageFormat().writeImageToStream (img, *os);
    std::cout << "PNG: " << png.getFullPathName() << "\n";
    proc.editorBeingDeleted (editor.get());
}
void setParamValue (AnalogFMProcessor& fm, const char* id, float value)
{
    auto* p = fm.apvts.getParameter (id);
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}

// CPU負荷: N音を押しっぱなしで10秒分処理し、実時間に対する割合を測る
void benchmark (AnalogFMProcessor& fm)
{
    setParamValue (fm, "voices", 32.0f);
    juce::AudioBuffer<float> buf (2, kBlock);
    juce::MidiBuffer midi;
    constexpr double seconds = 10.0;
    const int blocks = (int) (seconds * kSr / kBlock);
    double base = 0.0;

    for (int n : { 0, 1, 4, 8, 16, 32 })
    {
        midi.clear();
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
        midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        for (int b = 0; b < (int) (2.0 * kSr / kBlock); ++b)
        {
            buf.clear();
            fm.processBlock (buf, midi);
            midi.clear();
        }
    }
}

// 音の差し替え: 同時発音数4で8音を0.25秒ずつずらして押し、差し替えの瞬間の段差を調べる
bool stealTest (AnalogFMProcessor& fm, const juce::File& outDir)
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
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    proc->setPlayConfigDetails (0, 2, kSr, kBlock);
    proc->prepareToPlay (kSr, kBlock);
    auto& fm = dynamic_cast<AnalogFMProcessor&> (*proc);
    bool allOk = true;

    // ---- CPU負荷 / 差し替えテスト ----
    if (argc >= 2 && juce::String (argv[1]) == "--bench")
    {
        fm.initVoice();
        benchmark (fm);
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

        const auto names = fm.getBankVoiceNames();
        for (int i = 0; i < names.size(); ++i)
        {
            fm.applyBankVoice (i);
            const auto all = renderNotes (*proc, notes, 2.0, 2.5);
            const auto label = juce::String (i + 1).paddedLeft ('0', 2) + " " + names[i];
            allOk &= report (label, all);
            writeWav (outDir.getChildFile (syx.getFileNameWithoutExtension() + "_" + juce::String (i + 1).paddedLeft ('0', 2)
                                           + "_" + safeName (names[i]) + ".wav"), all);
        }
        fm.applyBankVoice (0);
        for (int page = 0; page < 3; ++page)
            snapshot (*proc, outDir, "syx_page" + juce::String (page + 1), page);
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
