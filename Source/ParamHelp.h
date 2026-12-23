#pragma once

#include "Lang.h"

// ノブにマウスを重ねたときの説明（パラメーターID ごと、日英）。1 行目は略さない名前
namespace ParamHelp
{
inline juce::String text (const juce::String& paramIdIn)
{
    using Lang::tr;
    // オペレーター（op1_coarse → coarse）とピッチEG（peg_r1 → peg_r）
    auto id = paramIdIn;
    if (id.startsWith ("op") && id.containsChar ('_'))
        id = id.fromFirstOccurrenceOf ("_", false, false);
    const bool pitchEg = id.startsWith ("peg_");

    if (pitchEg && id.startsWith ("peg_r"))
        return tr ("Pitch EG Rate " "\n" "ピッチEG の各段の速さ（大きいほど速い）。R4 は鍵盤を離した後",
                   "Pitch EG Rate" "\n" "Speed of each pitch EG stage (higher = faster). R4 applies after key release");
    if (pitchEg && id.startsWith ("peg_l"))
        return tr ("Pitch EG Level" "\n" "各段で向かう音程。50 が元の音程、上下で最大 ±4 オクターブ",
                   "Pitch EG Level" "\n" "Pitch each stage moves toward. 50 = original pitch, up to ±4 octaves");

    if (id == "r1" || id == "r2" || id == "r3" || id == "r4")
        return tr ("EG Rate" "\n" "各段の速さ（大きいほど速い）。R1 = 立ち上がり、R2・R3 = 減衰、R4 = 鍵盤を離した後",
                   "EG Rate" "\n" "Speed of each stage (higher = faster). R1 = attack, R2/R3 = decay, R4 = after key release");
    if (id == "l1" || id == "l2" || id == "l3" || id == "l4")
        return tr ("EG Level" "\n" "各段で向かうレベル。L3 = 押している間に保つレベル、L4 = 離した後の行き先",
                   "EG Level" "\n" "Level each stage moves toward. L3 = level held while the key is down, L4 = level after release");

    struct Entry { const char* id; const char* ja; const char* en; };
    static const Entry entries[] = {
        // オペレーター
        { "coarse", "Coarse" "\n" "周波数の倍率（0 = 0.5 倍、1 = 1 倍、2 = 2 倍…）。Fixed のときは 1 / 10 / 100 / 1000 Hz",
                    "Coarse" "\n" "Frequency ratio (0 = ×0.5, 1 = ×1, 2 = ×2 …). In Fixed mode: 1 / 10 / 100 / 1000 Hz" },
        { "fine", "Fine" "\n" "倍率を細かく上げる（99 でほぼ 2 倍）。Fixed のときは周波数を細かく上げる",
                  "Fine" "\n" "Fine increase of the ratio (99 ≈ ×2). In Fixed mode, fine increase of the frequency" },
        { "detune", "Detune" "\n" "音程をわずかにずらす（−7〜+7）。他のオペレーターとうなりを作る",
                    "Detune" "\n" "Slight pitch offset (−7 to +7), for beating against other operators" },
        { "level", "Output Level" "\n" "オペレーターの出力。キャリアなら音量、モジュレーターなら変調の深さ（倍音の量）",
                   "Output Level" "\n" "Operator output: volume for a carrier, modulation depth (brightness) for a modulator" },
        { "velSens", "Velocity Sensitivity" "\n" "強く弾くほど出力が増える度合い（0 = 弾く強さに関係なし）",
                     "Velocity Sensitivity" "\n" "How much harder playing raises the output (0 = ignores velocity)" },
        { "mode", "Osc Mode" "\n" "Ratio: 弾いた音程に合わせる / Fixed: 音程に関係なく決まった周波数",
                  "Osc Mode" "\n" "Ratio: follows the played pitch / Fixed: a set frequency regardless of pitch" },
        { "rateScale", "Rate Scaling" "\n" "高い鍵ほど EG を速くする（0 = すべての鍵で同じ）",
                       "Rate Scaling" "\n" "Makes the EG faster on higher keys (0 = same on all keys)" },
        { "breakPoint", "Break Point" "\n" "鍵盤のスケーリングの境目の鍵。ここから左右に離れるほど出力を変える",
                        "Break Point" "\n" "Key where level scaling starts. The output changes further left and right of it" },
        { "leftDepth", "Left Depth" "\n" "境目より低い鍵での出力の変化の量",
                       "Left Depth" "\n" "Amount of output change below the break point" },
        { "rightDepth", "Right Depth" "\n" "境目より高い鍵での出力の変化の量",
                        "Right Depth" "\n" "Amount of output change above the break point" },
        { "leftCurve", "Left Curve" "\n" "境目より低い側の変化のかたち。− は下げる、+ は上げる。LIN = 直線、EXP = 離れるほど急に",
                       "Left Curve" "\n" "Shape of the change below the break point. − lowers, + raises. LIN = linear, EXP = steeper further away" },
        { "rightCurve", "Right Curve" "\n" "境目より高い側の変化のかたち。− は下げる、+ は上げる。LIN = 直線、EXP = 離れるほど急に",
                        "Right Curve" "\n" "Shape of the change above the break point. − lowers, + raises. LIN = linear, EXP = steeper further away" },
        { "ams", "Amp Mod Sensitivity" "\n" "LFO（AMD）とモジュレーションホイール（Amp）で出力を揺らす度合い（0〜3）",
                 "Amp Mod Sensitivity" "\n" "How much the LFO (AMD) and mod wheel (Amp) move this operator's output (0–3)" },
        { "shape", "Shape" "\n" "Analog: サイン波（Sin）→ 三角波（Tri）→ のこぎり波（Saw）。Tri から先は頂点が片側へ寄っていき、倍音が増える / Digital: Sine → Half → Alt → Alt Abs → Quarter の順に波形が変わる（途中は混ぜる）",
                   "Shape" "\n" "Analog: sine (Sin) → triangle (Tri) → saw (Saw); past Tri the peak leans to one side and harmonics increase / Digital: waveform Sine → Half → Alt → Alt Abs → Quarter (blended in between)" },
        { "drive", "Drive" "\n" "Analog: 波形を歪ませて倍音を足す / Digital: このオペレーター専用のフィードバック。0〜7 は全体の Feedback と同じ強さで、両方掛かれば足し合わせる",
                   "Drive" "\n" "Analog: saturates the waveform to add harmonics / Digital: feedback for this operator only. 0–7 matches the global Feedback; both add up" },
        { "osc", "Osc Type" "\n" "Analog: 周波数変調（FM）。Shape（Sin〜Saw）・Drive・Drift が効く / Digital: DX7 と同じ位相変調（PM）。Shape は波形（Sine〜Quarter）、Drive はそのオペレーターのフィードバック",
                 "Osc Type" "\n" "Analog: frequency modulation (FM); Shape (Sin–Saw), Drive and Drift apply / Digital: phase modulation (PM) as on the DX7; Shape picks the waveform (Sine–Quarter), Drive is this operator's own feedback" },
        { "on", "On" "\n" "オペレーターを鳴らすか（OP 名のクリックでも切り替え）",
                "On" "\n" "Whether the operator sounds (also toggled by clicking the OP name)" },

        // 全体
        { "algorithm", "Algorithm" "\n" "6 つのオペレーターのつなぎ方（1〜32）。右の図の下の段（キャリア）が音として出る",
                       "Algorithm" "\n" "How the six operators are connected (1–32). The bottom row in the diagram (carriers) is what you hear" },
        { "feedback", "Feedback" "\n" "図の線で戻っているオペレーターが自分を変調する量。上げるほど鋸歯状波からノイズへ",
                      "Feedback" "\n" "How much the looped operator in the diagram modulates itself. Higher moves toward sawtooth, then noise" },
        { "fmMode", "FM Mode" "\n" "Analog の周波数変調の方式（Digital では効かない）" "\n"
                    "Linear TZ: 周波数がマイナスまで振れる / Linear: 0 Hz で止める / Exponential: 音程（オクターブ）で揺らす",
                    "FM Mode" "\n" "How Analog operators are frequency-modulated (no effect on Digital)" "\n"
                    "Linear TZ: through zero, frequency can go negative / Linear: stops at 0 Hz / Exponential: modulates pitch in octaves" },
        { "fbMode", "Analog FB Mode" "\n" "Analog オペレーターのフィードバック" "\n"
                    "Phase: DX7 と同じ（音程が安定） / Freq: 周波数を揺らす（音程が下がり荒れた音になる）",
                    "Analog FB Mode" "\n" "Feedback of Analog operators" "\n"
                    "Phase: same as the DX7 (stable pitch) / Freq: modulates frequency (pitch drops, rougher sound)" },
        { "drift", "Drift" "\n" "Analog の音程のゆらぎ。音ごとのずれと、ゆっくりした揺れ（Digital では効かない）",
                   "Drift" "\n" "Pitch instability of Analog operators: a per-note offset plus slow wander (no effect on Digital)" },
        { "transpose", "Transpose" "\n" "音程を半音単位でずらす（±24）",
                       "Transpose" "\n" "Shifts the pitch in semitones (±24)" },
        { "keySync", "Osc Key Sync" "\n" "On: 弾くたびにオシレーターの位相を 0 から始める（アタックがそろう） / Off: 回り続けたまま",
                     "Osc Key Sync" "\n" "On: restarts the oscillator phase on every note (consistent attack) / Off: free-running" },
        { "voices", "Voices" "\n" "同時に鳴らせる音の数（音色には保存しない）",
                    "Voices" "\n" "Maximum number of simultaneous notes (not saved with the voice)" },
        { "unison", "Unison" "\n" "1 音に重ねるボイスの数。Voices のうちからこの数ずつ使う",
                    "Unison" "\n" "Number of voices stacked per note, taken from the Voices count" },
        { "uniDetune", "Unison Detune" "\n" "重ねたボイスの音程の開き（セント）",
                       "Unison Detune" "\n" "Pitch spread between the stacked voices (cents)" },
        { "uniSpread", "Unison Spread" "\n" "重ねたボイスの左右の広がり",
                       "Unison Spread" "\n" "Stereo width of the stacked voices" },
        { "volume", "Voice Volume" "\n" "この音色の音量。音色に保存する",
                    "Voice Volume" "\n" "Volume of this voice, saved with the voice" },
        { "masterGain", "Master Gain" "\n" "全体の音量。音色には保存しない",
                        "Master Gain" "\n" "Overall output volume, not saved with the voice" },

        // LFO
        { "lfoWave", "LFO Wave" "\n" "LFO の波形。S&H はランダムな階段状",
                     "LFO Wave" "\n" "LFO waveform. S&H = random steps" },
        { "lfoSpeed", "LFO Speed" "\n" "LFO の速さ（Tempo が Off のとき）",
                      "LFO Speed" "\n" "LFO rate (when Tempo is Off)" },
        { "mpe", "MPE" "\n" "On: チャンネル 1 を全体用、2〜16 を 1 音ずつ用として、音ごとにピッチベンド・プレッシャー・スライドを掛ける。"
                 "MPE の設定のメッセージ（MCM）を受けると自動で切り替わる。プロジェクトに保存（音色には入らない）",
                 "MPE" "\n" "On: channel 1 is global and channels 2-16 carry one note each, so pitch bend, pressure and slide apply per note. "
                 "Switches automatically on an MPE Configuration Message. Saved with the project, not in voices" },
        { "mpeBend", "MPE Bend" "\n" "1 音ずつのピッチベンドの幅（半音、標準 48）。全体用チャンネルのベンドは Bend Range",
                     "MPE Bend" "\n" "Per-note pitch bend range (semitones, 48 by default). Bend on the global channel uses Bend Range" },
        { "mpeSlide", "Slide" "\n" "スライド（CC74）でモジュレーターの音量を上げ下げして明るさを変える深さ。64 で変化なし。MPE では 1 音ずつ",
                      "Slide" "\n" "How much slide (CC74) raises or lowers the modulator levels to change brightness. 64 leaves it unchanged; per note with MPE" },
        { "lfoTempo", "LFO Tempo" "\n" "DAW のテンポに合わせた 1 周の長さ（D = 付点、T = 3 連）。Off なら Speed で決める。"
                      "Sync が Off なら、再生中は曲の拍の位置に揺れを合わせる。テンポが分からないときは Arp ページの Tempo",
                      "LFO Tempo" "\n" "One cycle in note values of the DAW tempo (D = dotted, T = triplet); Off uses Speed. "
                      "With Sync off, the LFO is locked to the beat while playing. Uses Tempo on the Arp page when the DAW tempo is unknown" },
        { "lfoDelay", "LFO Delay" "\n" "弾いてから LFO がかかり始めるまでの時間（だんだん深くなる）",
                      "LFO Delay" "\n" "Time after a note starts before the LFO fades in" },
        { "lfoPmd", "LFO Pitch Mod Depth" "\n" "LFO で音程を揺らす深さ（ビブラート）。Pitch Sens と掛け合わせる",
                    "LFO Pitch Mod Depth" "\n" "Depth of LFO pitch modulation (vibrato), scaled by Pitch Sens" },
        { "lfoAmd", "LFO Amp Mod Depth" "\n" "LFO で音量を揺らす深さ（トレモロ）。オペレーターごとの AMS が 0 なら効かない",
                    "LFO Amp Mod Depth" "\n" "Depth of LFO amplitude modulation (tremolo). Only affects operators with AMS above 0" },
        { "lfoSync", "LFO Key Sync" "\n" "On: 弾くたびに LFO を始めから / Off: 回り続けたまま",
                     "LFO Key Sync" "\n" "On: restarts the LFO on every note / Off: free-running" },
        { "pms", "Pitch Mod Sensitivity" "\n" "LFO（PMD）とモジュレーションホイール（Pitch）で音程を揺らす度合い（0〜7）",
                 "Pitch Mod Sensitivity" "\n" "How much the LFO (PMD) and mod wheel (Pitch) move the pitch (0–7)" },

        // ピッチベンドとコントローラー
        { "bendRange", "Pitch Bend Range" "\n" "ピッチベンドで動く幅（半音、0〜12）。音色に保存する",
                       "Pitch Bend Range" "\n" "How far the pitch bend moves the pitch (semitones, 0–12), saved with the voice" },
        { "mwPitch", "Mod Wheel Pitch" "\n" "ホイールを上げたときのビブラートの深さ（LFO を使う）",
                     "Mod Wheel Pitch" "\n" "Vibrato depth added by the mod wheel (uses the LFO)" },
        { "mwAmp", "Mod Wheel Amp" "\n" "ホイールを上げたときのトレモロの深さ（LFO と AMS を使う）",
                   "Mod Wheel Amp" "\n" "Tremolo depth added by the mod wheel (uses the LFO and AMS)" },
        { "atPitch", "Aftertouch Pitch" "\n" "鍵盤を押し込んだとき（アフタータッチ）のビブラートの深さ（LFO を使う）",
                     "Aftertouch Pitch" "\n" "Vibrato depth added by aftertouch (uses the LFO)" },
        { "atAmp", "Aftertouch Amp" "\n" "鍵盤を押し込んだとき（アフタータッチ）のトレモロの深さ（LFO と AMS を使う）",
                   "Aftertouch Amp" "\n" "Tremolo depth added by aftertouch (uses the LFO and AMS)" },
        { "bcPitch", "Breath Pitch" "\n" "ブレスコントローラー（CC2）を吹いたときのビブラートの深さ（LFO を使う）",
                     "Breath Pitch" "\n" "Vibrato depth added by the breath controller (CC2, uses the LFO)" },
        { "bcAmp", "Breath Amp" "\n" "ブレスコントローラー（CC2）を吹いたときのトレモロの深さ（LFO と AMS を使う）",
                   "Breath Amp" "\n" "Tremolo depth added by the breath controller (CC2, uses the LFO and AMS)" },

        // 演奏
        { "playMode", "Play Mode" "\n" "Poly: 和音 / Mono: 単音、弾くたびにアタック / Legato: 単音、つなげて弾くとアタックし直さない",
                      "Play Mode" "\n" "Poly: chords / Mono: one note, new attack every note / Legato: one note, no new attack when notes overlap" },
        { "glideTime", "Glide Time" "\n" "前の音から次の音へ滑らかに移る時間（0 = なし）。音程の差に関係なく同じ時間",
                       "Glide Time" "\n" "Time to slide from the previous note to the next (0 = off), the same for any interval" },
        { "glideMode", "Glide Mode" "\n" "Always: いつもグライド / Fingered: つなげて弾いたときだけ",
                       "Glide Mode" "\n" "Always: glide on every note / Fingered: only when notes overlap" },
        { "masterTune", "Master Tune" "\n" "A4 の高さ（415〜466 Hz、初期値 440 Hz）。全体の音程をずらす。音色には保存しない",
                        "Master Tune" "\n" "Pitch of A4 (415–466 Hz, default 440 Hz). Shifts the whole instrument, not saved with the voice" },

        // エフェクト
        { "fxEnable", "FX" "\n" "エフェクト全体の On / Off。Off にすると、どの音色でもエフェクトをかけない（後段に自分のエフェクトを掛けるとき）。音色には保存しない",
                      "FX" "\n" "Turns all effects on or off. When Off, no voice uses its effects (for using your own effects after AD-6). Not saved with the voice" },
        { "tremoloOn", "Tremolo" "\n" "トレモロ / オートパンを使う",
                       "Tremolo" "\n" "Turns the tremolo / auto-pan on" },
        { "tremoloMode", "Tremolo Mode" "\n" "Tremolo: 左右とも音量が揺れる / Auto-Pan: 左右に振れる（モノラル出力では聞こえない）",
                         "Tremolo Mode" "\n" "Tremolo: the level wobbles / Auto-Pan: the sound moves between left and right (not heard on a mono output)" },
        { "tremoloRate", "Tremolo Rate" "\n" "揺れの速さ（Hz）。Sync が Off のときに使う",
                         "Tremolo Rate" "\n" "Speed of the wobble (Hz), used when Sync is Off" },
        { "tremoloSync", "Tremolo Sync" "\n" "DAW のテンポに合わせた 1 周の長さ（D = 付点、T = 3 連）。再生中は曲の拍の位置に揺れを合わせる。テンポが分からないときは Arp ページの Tempo",
                         "Tremolo Sync" "\n" "One cycle in note values of the DAW tempo (D = dotted, T = triplet), locked to the beat while playing. Uses Tempo on the Arp page when the DAW tempo is unknown" },
        { "tremoloDepth", "Tremolo Depth" "\n" "揺れの深さ。100% で音量が 0 まで下がる / 左右の端まで振れる",
                          "Tremolo Depth" "\n" "Depth of the wobble. At 100% the level drops to silence / the sound reaches the far left and right" },
        { "tremoloShape", "Tremolo Shape" "\n" "揺れの形。0% でなめらか（サイン波）、上げるほどカチッと切り替わる（矩形に近い）",
                          "Tremolo Shape" "\n" "Shape of the wobble. 0% is smooth (sine), higher values switch more abruptly (closer to square)" },
        { "chorusOn", "Chorus" "\n" "コーラスを使う",
                      "Chorus" "\n" "Turns the chorus on" },
        { "chorusRate", "Chorus Rate" "\n" "コーラスの揺れの速さ（Hz）",
                        "Chorus Rate" "\n" "Speed of the chorus modulation (Hz)" },
        { "chorusDepth", "Chorus Depth" "\n" "コーラスの揺れの深さ",
                         "Chorus Depth" "\n" "Depth of the chorus modulation" },
        { "chorusMix", "Chorus Mix" "\n" "コーラスをかけた音の割合（50% で元の音と半々）",
                       "Chorus Mix" "\n" "Amount of chorused sound (50% is an even blend)" },
        { "delayOn", "Delay" "\n" "ディレイを使う",
                     "Delay" "\n" "Turns the delay on" },
        { "delayTime", "Delay Time" "\n" "返りが来るまでの時間（ms）。Sync が Off のときに使う",
                       "Delay Time" "\n" "Time until the echo (ms), used when Sync is Off" },
        { "delaySync", "Delay Sync" "\n" "DAW のテンポに合わせた長さ（D = 付点、T = 3 連）。テンポが分からないときは Arp ページの Tempo",
                       "Delay Sync" "\n" "Echo time in note values of the DAW tempo (D = dotted, T = triplet). Uses Tempo on the Arp page when the DAW tempo is unknown" },
        { "delayFeedback", "Delay Feedback" "\n" "返りが繰り返す量。上げるほど長く続く",
                           "Delay Feedback" "\n" "How much of the echo repeats. Higher values last longer" },
        { "delayTone", "Delay Tone" "\n" "返りの高音を削る（Hz）。下げるほど返りがこもる",
                       "Delay Tone" "\n" "Cuts the highs of the echoes (Hz). Lower values give darker echoes" },
        { "delayPingPong", "Ping-Pong" "\n" "返りを左右に交互に振る",
                           "Ping-Pong" "\n" "Echoes alternate between left and right" },
        { "delayMix", "Delay Mix" "\n" "返りの音の割合",
                      "Delay Mix" "\n" "Amount of echo in the output" },
        { "reverbOn", "Reverb" "\n" "リバーブを使う",
                      "Reverb" "\n" "Turns the reverb on" },
        { "reverbPreDelay", "Reverb Pre-Delay" "\n" "元の音から残響が始まるまでの間（ms）",
                            "Reverb Pre-Delay" "\n" "Gap before the reverb starts (ms)" },
        { "reverbSize", "Reverb Size" "\n" "空間の大きさ（反射の間隔）。小さいと部屋、大きいとホール",
                        "Reverb Size" "\n" "Size of the space (spacing of reflections). Small is a room, large is a hall" },
        { "reverbDecay", "Reverb Decay" "\n" "残響が −60 dB まで減る時間（秒）",
                         "Reverb Decay" "\n" "Time for the reverb to fall by 60 dB (seconds)" },
        { "reverbDamping", "Reverb Damping" "\n" "残響の高音の減り方（Hz）。下げるほど暗く柔らかい響き",
                           "Reverb Damping" "\n" "How fast the highs fade in the reverb (Hz). Lower values give a darker, softer sound" },
        { "reverbLowCut", "Reverb Low Cut" "\n" "残響に入る低音を削る（Hz）。響きが濁らないように",
                          "Reverb Low Cut" "\n" "Cuts lows going into the reverb (Hz) to keep it clear" },
        { "reverbWidth", "Reverb Width" "\n" "残響の左右の広がり。0% でモノラル",
                         "Reverb Width" "\n" "Stereo width of the reverb. 0% is mono" },
        { "reverbMix", "Reverb Mix" "\n" "残響の割合",
                       "Reverb Mix" "\n" "Amount of reverb in the output" },

        // アルペジエーター
        { "arpOn", "Arpeggiator" "\n" "押さえた和音を、1 音ずつの並びにして鳴らす。音色に保存する",
                   "Arpeggiator" "\n" "Plays the chord you hold as a pattern of single notes. Saved with the voice" },
        { "arpMode", "Arp Mode" "\n" "音の順番。Played は押した順、Random は順不同、Chord は毎回押さえた音を全部鳴らす",
                     "Arp Mode" "\n" "Order of the notes. Played is the order you pressed them, Random has no fixed order, Chord plays all held notes on every step" },
        { "arpOct", "Arp Range" "\n" "何オクターブ上まで登るか",
                    "Arp Range" "\n" "Number of octaves the pattern climbs" },
        { "arpRate", "Arp Rate" "\n" "1 ステップの長さ（T = 3 連）。再生中は曲の拍の位置に合わせる",
                     "Arp Rate" "\n" "Length of one step (T = triplet), locked to the beat while the DAW plays" },
        { "arpLatch", "Arp Latch" "\n" "鍵盤を離しても鳴らし続ける。次の和音を弾くと入れ替わる",
                      "Arp Latch" "\n" "Keeps playing after you let go. The next chord replaces it" },
        { "arpLen", "Arp Length" "\n" "何ステップで繰り返すか（1〜32）。ステップの番号のクリックでも決められる",
                    "Arp Length" "\n" "Number of steps before the pattern repeats (1–32). You can also click a step number" },
        { "arpSwing", "Arp Swing" "\n" "偶数番目のステップを遅らせて、はねさせる（100% で半ステップ）",
                      "Arp Swing" "\n" "Delays every second step (by half a step at 100%)" },
        { "arpBpm", "Tempo" "\n" "テンポ（BPM）。DAW のテンポが分からないとき（Standalone など）に使う。LFO・トレモロ・ディレイのテンポ合わせもこれに従う。音色に保存する",
                    "Tempo" "\n" "Tempo (BPM), used when there is no DAW tempo (Standalone). The tempo-synced LFO, tremolo and delay follow it too. Saved with the voice" },
    };
    for (const auto& e : entries)
        if (id == e.id)
            return tr (e.ja, e.en);
    return {};
}
} // namespace ParamHelp
