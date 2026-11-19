// 確認用ツール: 音色をオフラインで鳴らし、ピーク/RMS/NaNを表示してWAVに書き出す。
// 使い方:
//   AnalogFMRender.exe <出力フォルダ> [アルゴリズム番号...]   … 初期音色＋画面のスナップショット
//   AnalogFMRender.exe --syx <file.syx> <出力フォルダ> [ノート,...] … .syx の全音色（＋画面3ページ）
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
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    proc->setPlayConfigDetails (0, 2, kSr, kBlock);
    proc->prepareToPlay (kSr, kBlock);
    auto& fm = dynamic_cast<AnalogFMProcessor&> (*proc);
    bool allOk = true;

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

    // 引数2つ目以降のアルゴリズム番号の結線図
    for (int a = 2; a < argc; ++a)
    {
        fm.apvts.getParameter ("algorithm")->setValueNotifyingHost (
            fm.apvts.getParameter ("algorithm")->convertTo0to1 ((float) juce::String (argv[a]).getIntValue()));
        snapshot (*proc, outDir, "alg" + juce::String (argv[a]));
    }
    return allOk ? 0 : 1;
}
