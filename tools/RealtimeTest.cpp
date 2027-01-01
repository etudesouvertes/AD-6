// processBlock の中でメモリを確保・解放しないことの検査（DiapasonRender --realtime）。
// 確保と解放は、ほかのスレッドのロックを待ったり時間が読めなかったりするので、まれな音切れのもとになる。
// DAW と同じように、音はメッセージスレッドとは別のスレッドで鳴らし、そのあいだメッセージスレッドも動かす。
#include "AllocationWatch.h"
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdlib>
#include <functional>
#include <iostream>
#include <thread>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace
{
using Midi = juce::MidiMessage;

struct Head final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (133.0);
        p.setPpqPosition (ppq);
        p.setIsPlaying (true);
        return p;
    }
    double ppq = 0.0;
};

struct Case
{
    juce::String name;
    std::function<void (DiapasonProcessor&)> setup = [] (auto&) {};
    // ブロックごと（音のスレッド。数える範囲の外）
    std::function<void (DiapasonProcessor&, int block, juce::MidiBuffer&, juce::Random&)> each;
    std::function<void (DiapasonProcessor&, int round)> onMessageThread {};  // 鳴らしている間、くり返し
    double seconds = 2.0, sampleRate = 48000.0;
    int block = 256, prepared = 0, channels = 2;  // prepared: prepareToPlay で伝える大きさ（0 なら block と同じ）
    bool playing = false, editor = false, bypass = false;
};

void set (DiapasonProcessor& fm, const juce::String& id, float value)
{
    auto* p = fm.apvts.getParameter (id);
    if (p == nullptr)
    {
        std::cout << "unknown parameter: " << id << "\n";
        std::exit (2);
    }
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}

// 和音の弾き直しと、ホイール・ペダル・ベンド・アフタータッチ
void play (DiapasonProcessor&, int b, juce::MidiBuffer& midi, juce::Random& rng)
{
    const auto at = [&rng] { return rng.nextInt (32); };
    if (b % 6 == 0)
        for (int i = 0; i < 4; ++i)
            midi.addEvent (Midi::noteOn (1, 36 + rng.nextInt (48), (juce::uint8) (1 + rng.nextInt (127))), at());
    if (b % 6 == 4)
        for (int n = 36; n < 84; n += 1 + rng.nextInt (3))
            midi.addEvent (Midi::noteOff (1, n), at());
    midi.addEvent (Midi::pitchWheel (1, rng.nextInt (16384)), at());
    midi.addEvent (Midi::controllerEvent (1, 1 + rng.nextInt (2), rng.nextInt (128)), at());
    midi.addEvent (Midi::channelPressureChange (1, rng.nextInt (128)), at());
    midi.addEvent (Midi::aftertouchChange (1, 36 + rng.nextInt (48), rng.nextInt (128)), at());
    if (b % 25 == 10) midi.addEvent (Midi::controllerEvent (1, 64, 127), 0);
    if (b % 25 == 20) midi.addEvent (Midi::controllerEvent (1, 64, 0), 0);
}

bool run (const Case& c)
{
    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    auto& fm = dynamic_cast<DiapasonProcessor&> (*proc);
    Head head;
    if (c.playing)
        fm.setPlayHead (&head);
    fm.setPlayConfigDetails (0, c.channels, c.sampleRate, c.prepared > 0 ? c.prepared : c.block);
    fm.initVoice();
    c.setup (fm);
    fm.prepareToPlay (c.sampleRate, c.prepared > 0 ? c.prepared : c.block);
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    if (c.editor)
        editor.reset (fm.createEditorIfNeeded());
    AllocationWatch::pumpMessages();

    AllocationWatch::Record record;
    float peak = 0.0f;
    std::atomic<bool> done { false };
    std::thread audio ([&]
    {
        juce::Random rng (1);
        juce::AudioBuffer<float> buffer (c.channels, c.block);
        const int blocks = (int) (c.seconds * c.sampleRate / c.block);
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            midi.ensureSize (2048);  // JUCE の VST3 と同じ大きさを先に取っておく（画面の鍵盤の音は、このバッファーに足される）
            c.each (fm, b, midi, rng);
            {
                const AllocationWatch::Scope watch (record);
                if (c.bypass && b % 40 >= 20)
                    fm.processBlockBypassed (buffer, midi);
                else
                    fm.processBlock (buffer, midi);
            }
            peak = juce::jmax (peak, buffer.getMagnitude (0, c.block));
            head.ppq += c.block / c.sampleRate * 133.0 / 60.0;
            if (b % 8 == 0)
                std::this_thread::yield();
        }
        done = true;
    });
    for (int round = 0; ! done; ++round)
    {
        if (c.onMessageThread)
            c.onMessageThread (fm, round);
        AllocationWatch::pumpMessages();
        juce::Thread::sleep (1);
    }
    audio.join();
    AllocationWatch::pumpMessages();
    if (editor != nullptr)
        fm.editorBeingDeleted (editor.get());
    editor.reset();
    fm.setPlayHead (nullptr);

    // 音が出ていなければ、確かめたことにならない
    const bool sounded = peak > 1.0e-3f && std::isfinite (peak), clean = record.allocations == 0 && record.frees == 0;
    std::cout << (clean && sounded ? "OK  " : "NG  ") << c.name << ": " << record.allocations << " allocations, " << record.frees << " frees"
              << (sounded ? "" : "  (no sound)") << "\n";
    for (const auto& line : AllocationWatch::describe (record))
        std::cout << "      " << line << "\n";
    return clean && sounded;
}

// 数える仕組みそのものの検査: malloc・new・realloc・JUCE の配列を見つけ、スコープの外とほかのスレッドは数えない
bool watchWorks()
{
    auto count = [] (const std::function<void()>& work)
    {
        AllocationWatch::Record r;
        {
            const AllocationWatch::Scope watch (r);
            work();
        }
        return std::pair { r.allocations, r.frees };
    };
    void* volatile p = nullptr;
    const bool heap = count ([&] { p = std::malloc (100); std::free (p); }) == std::pair { 1, 1 };
    const bool object = count ([&] { p = ::operator new (100); ::operator delete (p); }) == std::pair { 1, 1 };
    const bool array = count ([&] { juce::HeapBlock<float> h (64); p = h.get(); h.realloc (100000); p = h.get(); }).first >= 2;
    const bool buffer = count ([&] { juce::AudioBuffer<float> b (2, 512); p = b.getWritePointer (0); }).first >= 1;
    const bool nothing = count ([] {}) == std::pair { 0, 0 };
    bool otherThread = false;
    {
        std::atomic<int> step { 0 };
        std::thread other ([&] { while (step == 0) std::this_thread::yield(); void* volatile q = std::malloc (100); std::free (q); step = 2; });
        otherThread = count ([&] { step = 1; while (step != 2) std::this_thread::yield(); }) == std::pair { 0, 0 };
        other.join();
    }
    const bool ok = heap && object && array && buffer && nothing && otherThread;
    std::cout << (ok ? "OK  " : "NG  ") << "the watch itself: malloc " << heap << ", new " << object << ", HeapBlock " << array
              << ", AudioBuffer " << buffer << ", nothing " << nothing << ", other thread " << otherThread << "\n";
    return ok;
}

// 音を作る側から頼んだ切り替えが、しばらくするとメッセージスレッドで行われること。SysEx を除いても、ほかの音は変わらないこと
bool deferredChanges()
{
    auto make = []
    {
        std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
        proc->setPlayConfigDetails (0, 2, 48000.0, 256);
        proc->prepareToPlay (48000.0, 256);
        return proc;
    };
    auto send = [] (juce::AudioProcessor& proc, std::initializer_list<Midi> messages)
    {
        std::thread ([&]
        {
            juce::AudioBuffer<float> buffer (2, 256);
            juce::MidiBuffer midi;
            for (const auto& m : messages)
                midi.addEvent (m, 0);
            proc.processBlock (buffer, midi);
        }).join();
    };
    auto wait = [] (const std::function<bool()>& ready)
    {
        for (int i = 0; i < 100 && ! ready(); ++i)
        {
            AllocationWatch::pumpMessages();
            juce::Thread::sleep (10);
        }
        return ready();
    };
    const auto mcm = [] (int channels) { return std::array { Midi::controllerEvent (1, 101, 0), Midi::controllerEvent (1, 100, 6), Midi::controllerEvent (1, 6, channels) }; };

    auto proc = make();
    auto& fm = dynamic_cast<DiapasonProcessor&> (*proc);
    auto mpe = [&fm] { return fm.apvts.getRawParameterValue ("mpe")->load() > 0.5f; };
    send (fm, { Midi::programChange (1, 5) });
    const bool program = fm.getCurrentProgram() == 0 && wait ([&] { return fm.getCurrentProgram() == 5; });
    const auto on = mcm (15), off = mcm (0);
    send (fm, { on[0], on[1], on[2] });
    const bool mpeOn = wait (mpe);
    send (fm, { off[0], off[1], off[2] });
    const bool mpeOff = wait ([&] { return ! mpe(); });
    std::thread ([&fm] { fm.setCurrentProgram (7); }).join();
    const bool host = wait ([&] { return fm.getCurrentProgram() == 7; });

    // 頼んだあとにプロジェクトを開いたら、取り消す
    juce::MemoryBlock state;
    fm.getStateInformation (state);
    send (fm, { Midi::programChange (1, 3), on[0], on[1], on[2] });
    fm.setStateInformation (state.getData(), (int) state.getSize());
    wait ([] { return false; });
    const bool cancelled = fm.getCurrentProgram() == 7 && ! mpe();

    auto render = [&make] (bool sysEx)
    {
        auto p = make();
        set (dynamic_cast<DiapasonProcessor&> (*p), "drift", 0.0f);
        static const juce::uint8 data[24] { 0x43 };
        std::vector<float> out;
        juce::AudioBuffer<float> buffer (2, 256);
        for (int b = 0; b < 40; ++b)
        {
            juce::MidiBuffer midi;
            if (sysEx) midi.addEvent (Midi::createSysExMessage (data, (int) sizeof data), 0);
            if (b == 0) midi.addEvent (Midi::noteOn (1, 60, (juce::uint8) 100), 0);
            if (b == 20) midi.addEvent (Midi::noteOff (1, 60), 0);
            p->processBlock (buffer, midi);
            out.insert (out.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + 256);
        }
        return out;
    };
    const auto plain = render (false);
    const bool same = plain == render (true) && *std::max_element (plain.begin(), plain.end()) > 0.01f;

    const bool ok = program && mpeOn && mpeOff && host && cancelled && same;
    std::cout << (ok ? "OK  " : "NG  ") << "deferred changes: program change " << program << ", MPE on " << mpeOn << " / off " << mpeOff
              << ", program from another thread " << host << ", cancelled by a project " << cancelled << ", SysEx leaves the sound alone " << same << "\n";
    return ok;
}
}

bool realtimeTest()
{
    if (! AllocationWatch::install())
    {
        std::cout << "NG  could not watch memory allocation\n";
        return false;
    }
    if (! watchWorks())
        return false;

    std::vector<Case> cases;
    auto add = [&cases] (Case c) { if (! c.each) c.each = play; cases.push_back (std::move (c)); };
    const auto allFx = [] (DiapasonProcessor& fm) { for (auto* id : { "fxEnable", "tremoloOn", "chorusOn", "delayOn", "reverbOn" }) set (fm, id, 1.0f); };

    for (const double sr : { 44100.0, 96000.0 })
        for (const int block : { 32, 512 })
            add ({ .name = "poly, " + juce::String (sr, 0) + " Hz, block " + juce::String (block), .sampleRate = sr, .block = block });
    add ({ .name = "mono output", .channels = 1 });
    add ({ .name = "blocks larger than announced", .block = 1024, .prepared = 256 });
    add ({ .name = "32 voices, unison 8", .setup = [] (auto& fm) { set (fm, "voices", 32); set (fm, "unison", 8); } });
    add ({ .name = "mono / legato / glide", .each = [] (auto& fm, int b, auto& midi, auto& rng)
           {
               if (b % 50 == 0) { set (fm, "playMode", (float) (b / 50 % 3)); set (fm, "glideMode", (float) (b / 50 % 2)); }
               play (fm, b, midi, rng);
           } });
    // DAW のオートメーション: 毎ブロック、つまみをでたらめに動かす（同時に鳴る数と音量は残す）
    add ({ .name = "every parameter automated", .each = [] (auto& fm, int b, auto& midi, auto& rng)
           {
               const auto& all = fm.getParameters();
               for (int i = 0; i < 8; ++i)
                   if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (all[rng.nextInt (all.size())]); p->getParameterID() != "masterGain" && p->getParameterID() != "volume")
                       p->setValueNotifyingHost (rng.nextFloat());
               play (fm, b, midi, rng);
           }, .seconds = 8.0, .playing = true });
    add ({ .name = "all effects, synced to the DAW", .setup = [allFx] (auto& fm) { allFx (fm); set (fm, "delaySync", 3); set (fm, "tremoloSync", 3); }, .playing = true });
    add ({ .name = "arpeggiator on / off / latch", .each = [] (auto& fm, int b, auto& midi, auto& rng)
           {
               if (b % 60 == 0) { set (fm, "arpOn", b / 60 % 3 != 2 ? 1.0f : 0.0f); set (fm, "arpLatch", (float) (b / 60 % 2)); set (fm, "arpOct", 2); }
               play (fm, b, midi, rng);
           }, .seconds = 4.0, .playing = true });
    // MPE のコントローラー: 10 本の指が、それぞれ 200 Hz でベンド・スライド・圧力を送る
    add ({ .name = "MPE, 10 fingers, block 4096", .setup = [] (auto& fm) { set (fm, "mpe", 1); }, .each = [] (auto&, int b, auto& midi, auto& rng)
           {
               for (int f = 0; f < 10; ++f)
               {
                   const int ch = 2 + f;
                   midi.addEvent (b % 2 == 0 ? Midi::noteOn (ch, 40 + f * 3, (juce::uint8) 100) : Midi::noteOff (ch, 40 + f * 3), 0);
                   for (int at = 0; at < 4096; at += 240)
                   {
                       midi.addEvent (Midi::pitchWheel (ch, rng.nextInt (16384)), at);
                       midi.addEvent (Midi::controllerEvent (ch, 74, rng.nextInt (128)), at);
                       midi.addEvent (Midi::channelPressureChange (ch, rng.nextInt (128)), at);
                   }
               }
           }, .block = 4096 });
    add ({ .name = "CC 120 / 121 / 123", .each = [] (auto& fm, int b, auto& midi, auto& rng)
           {
               play (fm, b, midi, rng);
               if (b % 20 == 15) midi.addEvent (Midi::controllerEvent (1, b / 20 % 3 == 0 ? 120 : b / 20 % 3 == 1 ? 121 : 123, 0), 40);
           } });
    add ({ .name = "DAW bypass on / off", .setup = allFx, .bypass = true });
    add ({ .name = "host stops processing (reset)", .setup = allFx, .each = [] (auto& fm, int b, auto& midi, auto& rng)
           {
               if (b % 40 == 0) { set (fm, "arpOn", (float) (b / 40 % 2)); fm.reset(); }
               play (fm, b, midi, rng);
           } });
    add ({ .name = "editor open", .editor = true });
    add ({ .name = "keys played on the screen", .onMessageThread = [] (auto& fm, int round)
           {
               if (round % 2 == 0) fm.keyboardState.noteOn (1, 40 + round / 2 % 40, 0.8f);
               else                fm.keyboardState.noteOff (1, 40 + round / 2 % 40, 0.0f);
           }, .editor = true });
    add ({ .name = "voices and tunings loaded while playing", .onMessageThread = [] (auto& fm, int round)
           {
               fm.setCurrentProgram (1 + round % (fm.getNumPrograms() - 1));
               Tuning::Settings t;
               t.preset = round % 2 == 0 ? "meantone" : "equal";
               juce::String error;
               fm.setTuning (t, error);
           }, .seconds = 6.0 });
    add ({ .name = "MIDI program change", .each = [] (auto& fm, int b, auto& midi, auto& rng)
           {
               if (b % 40 == 20) midi.addEvent (Midi::programChange (1, 1 + b / 40), 0);
               play (fm, b, midi, rng);
           } });
    add ({ .name = "MPE configuration message", .each = [] (auto& fm, int b, auto& midi, auto& rng)
           {
               if (b % 40 == 20)
                   for (auto [cc, v] : { std::pair { 101, 0 }, { 100, 6 }, { 6, b / 40 % 2 == 0 ? 15 : 0 } })
                       midi.addEvent (Midi::controllerEvent (1, cc, v), 0);
               play (fm, b, midi, rng);
           } });
    add ({ .name = "SysEx", .each = [] (auto& fm, int b, auto& midi, auto& rng)
           {
               static const juce::uint8 data[24] { 0x43 };
               if (b % 10 == 0) midi.addEvent (Midi::createSysExMessage (data, (int) sizeof data), 0);
               play (fm, b, midi, rng);
           } });

    bool ok = deferredChanges();
    for (const auto& c : cases)
        ok &= run (c);

    // 同梱の音色を全部
    int bad = 0, programs = 0;
    {
        std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
        programs = proc->getNumPrograms();
    }
    for (int i = 1; i < programs; ++i)
    {
        std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
        proc->setPlayConfigDetails (0, 2, 48000.0, 256);
        proc->setCurrentProgram (i);
        proc->prepareToPlay (48000.0, 256);
        AllocationWatch::Record record;
        juce::AudioBuffer<float> buffer (2, 256);
        juce::Random rng (i);
        for (int b = 0; b < 100; ++b)
        {
            juce::MidiBuffer midi;
            play (dynamic_cast<DiapasonProcessor&> (*proc), b, midi, rng);
            const AllocationWatch::Scope watch (record);
            proc->processBlock (buffer, midi);
        }
        if (record.allocations + record.frees > 0)
        {
            ++bad;
            std::cout << "      " << proc->getProgramName (i) << "\n";
            for (const auto& line : AllocationWatch::describe (record))
                std::cout << "      " << line << "\n";
        }
    }
    std::cout << (bad == 0 && programs > 1 ? "OK  " : "NG  ") << "factory voices: " << programs - 1 << " played, " << bad << " with allocations\n";
    return ok && bad == 0 && programs > 1;
}
