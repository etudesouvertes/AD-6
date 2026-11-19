// 各プリセットをオフラインで鳴らし、ピーク/RMS/NaNを表示してWAVに書き出す確認用ツール。
// 使い方: AnalogFMRender.exe <出力フォルダ>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <iostream>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const juce::File outDir = argc > 1 ? juce::File (juce::String (argv[1]))
                                       : juce::File::getCurrentWorkingDirectory().getChildFile ("renders");
    outDir.createDirectory();

    constexpr double sr = 48000.0;
    constexpr int block = 512;
    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    proc->setPlayConfigDetails (0, 2, sr, block);
    proc->prepareToPlay (sr, block);

    juce::WavAudioFormat wav;
    bool allOk = true;

    for (int prog = 0; prog < proc->getNumPrograms(); ++prog)
    {
        proc->setCurrentProgram (prog);
        const auto name = proc->getProgramName (prog);

        // 低音系は低い音、それ以外は和音（C4-E4-G4）
        std::vector<int> notes { 60, 64, 67 };
        if (name == "Bass") notes = { 36 };
        if (name == "Timpani") notes = { 41 };

        const int holdBlocks = (int) (2.0 * sr / block), tailBlocks = (int) (2.5 * sr / block);
        juce::AudioBuffer<float> all (2, (holdBlocks + tailBlocks) * block);
        juce::AudioBuffer<float> buf (2, block);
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
            proc->processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                all.copyFrom (ch, b * block, buf, ch, 0, block);
        }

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
        const float lastPeak = all.getMagnitude (0, all.getNumSamples() - block, block);

        const bool ok = nans == 0 && peak > 0.01f && peak < 1.0f;
        allOk &= ok;
        std::cout << (ok ? "OK  " : "NG  ") << name.paddedRight (' ', 14)
                  << " peak " << juce::String (juce::Decibels::gainToDecibels (peak), 1).paddedLeft (' ', 6) << " dB"
                  << "  rms " << juce::String (rmsDb, 1).paddedLeft (' ', 6) << " dB"
                  << "  tail " << juce::String (juce::Decibels::gainToDecibels (lastPeak, -120.0f), 1).paddedLeft (' ', 6) << " dB"
                  << "  nan " << nans << "\n";

        auto file = outDir.getChildFile (juce::String (prog).paddedLeft ('0', 2) + "_" + name.replaceCharacter (' ', '_') + ".wav");
        file.deleteFile();
        if (std::unique_ptr<juce::OutputStream> stream = file.createOutputStream())
        {
            auto opts = juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24);
            if (auto writer = wav.createWriterFor (stream, opts))
                writer->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
        }
    }

    std::cout << "WAV: " << outDir.getFullPathName() << "\n";

    // 画面のスナップショット（レイアウト確認用）
    // 引数2つ目以降にアルゴリズム番号を並べると、その結線図も書き出す
    // （画面はタイマーで更新されるため、毎回作り直して最新の状態を反映させる）
    auto snapshot = [&] (const juce::String& tag)
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor { proc->createEditorIfNeeded() };
        if (editor == nullptr)
            return;
        const auto img = editor->createComponentSnapshot (editor->getLocalBounds());
        auto png = outDir.getChildFile ("editor_" + tag + ".png");
        png.deleteFile();
        if (auto os = png.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "PNG: " << png.getFullPathName() << "\n";
        proc->editorBeingDeleted (editor.get());
    };

    proc->setCurrentProgram (1);
    snapshot ("preset");

    for (int a = 2; a < argc; ++a)
        for (auto* p : proc->getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p); rp != nullptr && rp->getParameterID() == "algorithm")
            {
                rp->setValueNotifyingHost (rp->convertTo0to1 ((float) juce::String (argv[a]).getIntValue()));
                snapshot ("alg" + juce::String (argv[a]));
            }

    return allOk ? 0 : 1;
}
