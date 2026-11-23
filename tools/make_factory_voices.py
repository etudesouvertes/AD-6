# 同梱の音色（Factory）の下書きを .hfm で書き出す。DX7 の音色は参考にせず、FM の考え方から作る。
# 使い方: python tools/make_factory_voices.py <出力フォルダー>
#   書き出したものを DiapasonRender --audition で試し弾きし、保存し直した完全な .hfm を Voices/Factory に置く。
# 値はつまみの単位（.hfm と同じ）。書かない値はアプリの初期値になる。
import io
import json
import os
import sys

DATE = "2026-11-23T12:00:00.000+09:00"


def op(ratio=(1, 0), level=0, vel=0, r=(99, 99, 99, 99), l=(99, 99, 99, 0), detune=0, osc="Analog",
       shape=0.0, drive=0.0, rs=0, bp=39, ld=0, rd=0, lc="-LIN", rc="-LIN", ams=0, on=True, mode="Ratio"):
    """ratio = (coarse, fine)。周波数比は coarse × (1 + fine/100)、coarse 0 は 0.5"""
    return dict(coarse=ratio[0], fine=ratio[1], detune=detune, level=level, velSens=vel,
                r1=r[0], r2=r[1], r3=r[2], r4=r[3], l1=l[0], l2=l[1], l3=l[2], l4=l[3],
                mode=mode, rateScale=rs, breakPoint=bp, leftDepth=ld, rightDepth=rd,
                leftCurve=lc, rightCurve=rc, ams=ams, shape=shape, drive=drive, on=on, osc=osc)


OFF = dict(on=False, level=0)


def voice(name, category, tags, comment, alg, ops, **glob):
    assert len(ops) == 6
    params = {"algorithm": alg}
    params.update(glob)
    for i, o in enumerate(ops):
        for k, v in o.items():
            params["op%d_%s" % (i + 1, k)] = v
    return {
        "format": "Diapason Voice", "version": 1, "app": "Diapason 0.1.0",
        "name": name, "category": category, "tags": tags, "comment": comment,
        "created": DATE, "modified": DATE, "params": params,
    }


A, D = "Analog", "Digital"

VOICES = [
    # 1. 音叉: 基音のサインが長く残り、打った瞬間だけ整数倍から外れた倍音（音叉の第 2 振動は約 6.25 倍）が鳴る
    voice("Tuning Fork", "Bell", ["明るい", "余韻長め", "金属的"],
          "A pure sine that rings for a long time, with a brief inharmonic strike like a struck fork.",
          5, [
              op((1, 0), 95, vel=2, r=(99, 30, 22, 38), l=(99, 88, 0, 0), osc=D, rs=2),          # 基音
              op((1, 0), 38, vel=4, r=(99, 62, 40, 50), l=(99, 0, 0, 0), osc=D),                # 打った瞬間の丸み
              op((6, 4), 94, vel=5, r=(99, 50, 38, 50), l=(99, 0, 0, 0), osc=D, rs=3),          # 6.24 倍の第 2 振動
              op((14, 0), 66, vel=6, r=(99, 68, 50, 60), l=(99, 0, 0, 0), osc=D),               # 打撃のきらめき
              op((1, 0), 70, vel=1, r=(99, 26, 20, 36), l=(99, 85, 0, 0), detune=3, osc=D, rs=2),  # うなり
              OFF,
          ], feedback=0, drift=0.0, keySync=True),

    # 2. 電気ピアノ: 1:1 の胴鳴りと、11 倍の変調で作るガラスのような打鍵音。強く弾くほど硬く。
    #    3 つ目の組（7 倍の変調、少しずらす）で、余韻にもきらめきを残す
    voice("Glass Tine", "E.Piano", ["明るい", "アタック強め", "金属的"],
          "A clear digital electric piano. Harder playing brings out a glassy, sparkling tine.",
          5, [
              op((1, 0), 92, vel=2, r=(96, 32, 24, 55), l=(99, 80, 0, 0), osc=D, rs=3),
              op((1, 0), 74, vel=4, r=(95, 42, 30, 60), l=(99, 58, 0, 0), osc=D, rs=3),
              op((1, 0), 82, vel=3, r=(98, 45, 30, 55), l=(99, 60, 0, 0), detune=2, osc=D, rs=3,
                 bp=60, rd=30, rc="-EXP"),
              op((11, 0), 90, vel=6, r=(99, 55, 40, 60), l=(99, 0, 0, 0), osc=D, rs=4),
              op((1, 0), 78, vel=3, r=(98, 38, 26, 55), l=(99, 66, 0, 0), detune=-3, osc=D, rs=3),
              op((7, 0), 66, vel=6, r=(99, 40, 30, 60), l=(99, 40, 0, 0), osc=D, rs=4),
          ], feedback=0, drift=0.0, keySync=True),

    # 3. Bimetal パッド: 鳴る側（1・3・5）はアナログで揺れ、変調する側（2・4・6）はデジタルで澄む。ゆっくり立ち上がる
    voice("Bimetal Pad", "Pad", ["温かい", "ゆっくり立ち上がる", "変化する"],
          "Drifting analog carriers under clean digital modulators. Slow, evolving and wide.",
          5, [
              op((1, 0), 92, r=(52, 30, 30, 38), l=(99, 92, 90, 0), detune=-2, osc=A, shape=0.25),
              op((1, 0), 58, vel=2, r=(42, 25, 30, 40), l=(80, 70, 66, 0), osc=D),
              op((2, 0), 85, r=(48, 28, 30, 36), l=(99, 92, 88, 0), detune=2, osc=A, shape=0.15),
              op((3, 0), 46, vel=2, r=(32, 20, 30, 40), l=(70, 80, 72, 0), osc=D),
              op((1, 0), 85, r=(50, 30, 30, 37), l=(99, 92, 88, 0), detune=0, osc=A, shape=0.35),
              op((7, 0), 40, r=(18, 15, 25, 40), l=(60, 75, 60, 0), osc=D),
          ], feedback=0, drift=0.55, unison=2, uniDetune=8.0, uniSpread=80.0,
          lfoWave="Triangle", lfoSpeed=22, lfoPmd=3, pms=3, keySync=False, lfoSync=False),

    # 4. ブラス: 1 つの変調器（6、フィードバックでノコギリ波寄り）から 3 つのアナログの鳴る側へ。
    #    変調の EG で明るさがふくらんで落ち着く。ユニゾンで厚く、ピッチ EG で少ししゃくる
    voice("Brass Section", "Brass", ["明るい", "太い", "ユニゾン"],
          "Analog carriers in unison, driven by one digital modulator. The tone swells like a breath.",
          22, [
              op((0, 0), 82, r=(70, 40, 30, 55), l=(99, 92, 90, 0), osc=A),
              op((1, 0), 65, vel=3, r=(60, 40, 30, 55), l=(90, 75, 70, 0), osc=D),
              op((1, 0), 99, r=(72, 40, 30, 58), l=(99, 94, 92, 0), detune=-3, osc=A, shape=0.1),
              op((1, 0), 97, r=(72, 40, 30, 58), l=(99, 94, 92, 0), detune=0, osc=A, shape=0.1),
              op((1, 0), 97, r=(72, 40, 30, 58), l=(99, 94, 92, 0), detune=3, osc=A, shape=0.1),
              op((1, 0), 88, vel=4, r=(58, 38, 30, 55), l=(95, 82, 78, 0), osc=D),
          ], feedback=6, drift=0.35, unison=2, uniDetune=10.0, uniSpread=60.0,
          peg_r1=78, peg_r2=99, peg_r3=99, peg_r4=70, peg_l1=50, peg_l2=50, peg_l3=50, peg_l4=46,
          lfoWave="Sine", lfoSpeed=34, lfoDelay=60, lfoPmd=4, pms=3, keySync=False, lfoSync=False),

    # 5. ベース: アナログに Drive。1:1 の変調を弾いた瞬間だけ強めて、ピックで弾いたような明るさ。Legato で少し滑る。
    #    1 オクターブ下のサイン寄りの組と、軽いユニゾンで厚みを足す
    voice("Warm Bass", "Bass", ["太い", "温かい", "モノ"],
          "A thick analog bass with drive and a sub octave. Legato notes glide a little.",
          5, [
              op((1, 0), 96, vel=2, r=(99, 40, 30, 70), l=(99, 90, 86, 0), osc=A, shape=0.3, drive=0.45),
              op((1, 0), 78, vel=4, r=(99, 52, 35, 70), l=(99, 64, 56, 0), osc=A),
              op((1, 0), 81, vel=2, r=(99, 40, 30, 70), l=(99, 88, 84, 0), detune=3, osc=A, shape=0.2),
              op((2, 0), 56, vel=3, r=(99, 60, 35, 70), l=(99, 45, 40, 0), osc=A),
              op((0, 0), 89, vel=1, r=(99, 40, 30, 70), l=(99, 92, 90, 0), osc=A, shape=0.4),
              op((1, 0), 40, vel=3, r=(99, 60, 35, 70), l=(99, 40, 35, 0), osc=A),
          ], feedback=0, drift=0.4, unison=2, uniDetune=7.0, uniSpread=30.0,
          playMode="Legato", glideTime=0.06, glideMode="Fingered", keySync=True),

    # 6. 柔らかい鍵盤: 三角寄りの Sin-Tri で丸く。弱く弾くと暗く、強く弾くと少し明るい。
    #    ずらした 3 つ目の組と軽いユニゾンで厚みを足す
    voice("Felt Keys", "Keys", ["柔らかい", "温かい", "太い"],
          "Soft, warm keys with rounded analog oscillators. Brighter when played harder.",
          5, [
              op((1, 0), 99, vel=3, r=(92, 38, 26, 55), l=(99, 72, 0, 0), osc=A, shape=0.6, rs=3),
              op((1, 0), 56, vel=5, r=(90, 50, 30, 60), l=(99, 40, 0, 0), osc=A, rs=3),
              op((2, 0), 82, vel=3, r=(92, 40, 28, 55), l=(99, 66, 0, 0), detune=1, osc=A, shape=0.3, rs=3,
                 bp=60, rd=25, rc="-EXP"),
              op((1, 0), 40, vel=5, r=(90, 55, 30, 60), l=(99, 30, 0, 0), osc=A, rs=3),
              op((1, 0), 95, vel=3, r=(92, 36, 25, 55), l=(99, 74, 0, 0), detune=-3, osc=A, shape=0.5, rs=3),
              op((1, 0), 52, vel=5, r=(90, 50, 30, 60), l=(99, 38, 0, 0), osc=A, rs=3),
          ], feedback=0, drift=0.3, unison=2, uniDetune=6.0, uniSpread=50.0, keySync=False),

    # 7. リード（作り直し）: 1:1 の強い変調でノコギリ波寄りにした 3 つの組を少しずつずらして重ねる。
    #    3 つ目の組は 1 オクターブ上で、フィードバックで少しざらつかせる。Legato でグライド、遅れてかかるビブラート
    voice("Copper Lead", "Lead", ["明るい", "太い", "モノ"],
          "Three detuned analog saw-like pairs, one an octave up. Legato glide and delayed vibrato.",
          5, [
              op((1, 0), 95, vel=1, r=(99, 50, 30, 60), l=(99, 94, 92, 0), osc=A, drive=0.25),
              op((1, 0), 82, vel=3, r=(99, 50, 30, 60), l=(99, 88, 86, 0), osc=A),
              op((1, 0), 90, vel=1, r=(99, 50, 30, 60), l=(99, 94, 92, 0), detune=-4, osc=A),
              op((1, 0), 80, vel=3, r=(99, 50, 30, 60), l=(99, 88, 86, 0), osc=A),
              op((2, 0), 80, vel=1, r=(99, 50, 30, 60), l=(99, 94, 92, 0), detune=4, osc=A),
              op((1, 0), 72, vel=3, r=(99, 50, 30, 60), l=(99, 88, 86, 0), osc=A),
          ], feedback=5, drift=0.4, playMode="Legato", glideTime=0.07, glideMode="Fingered",
          lfoWave="Sine", lfoSpeed=36, lfoDelay=65, lfoPmd=6, pms=4, keySync=True, lfoSync=True),

    # 8. 金属の打撃: デジタルの 6（強いフィードバックでノイズ寄り）→ 5 の金属の響きと、アナログの短い胴鳴り。
    #    鳴った瞬間だけ音程が高い
    voice("Metal Hit", "Percussion", ["金属的", "硬い", "アタック強め"],
          "A short analog body under a noisy digital ring. Pitch drops at the start.",
          31, [
              op((1, 0), 99, vel=3, r=(99, 62, 50, 60), l=(99, 0, 0, 0), osc=A, drive=0.3),
              op((1, 41), 80, vel=3, r=(99, 70, 50, 60), l=(99, 0, 0, 0), osc=A),
              op((2, 38), 72, vel=4, r=(99, 52, 45, 55), l=(99, 0, 0, 0), osc=D),
              op((5, 40), 66, vel=5, r=(99, 58, 45, 55), l=(99, 0, 0, 0), osc=D),
              op((3, 10), 84, vel=4, r=(99, 48, 40, 52), l=(99, 0, 0, 0), osc=D),
              op((7, 30), 70, vel=5, r=(99, 50, 40, 52), l=(99, 0, 0, 0), osc=D),
          ], feedback=7, drift=0.2, keySync=True,
          peg_r1=72, peg_r2=99, peg_r3=99, peg_r4=99, peg_l1=50, peg_l2=50, peg_l3=50, peg_l4=58),
]
ROUND1 = VOICES

ROUND2 = [
    # 9. 弦楽合奏: 1:1 の変調でノコギリ波寄りにした 3 つの組をずらし、ユニゾンで広げる。ゆっくり立ち上がり、遅れてビブラート
    voice("Bowed Ensemble", "Strings", ["温かい", "ゆっくり立ち上がる", "ユニゾン"],
          "A wide analog string ensemble. Slow bow-like attack and delayed vibrato.",
          5, [
              op((1, 0), 92, r=(45, 30, 30, 42), l=(99, 94, 92, 0), detune=-3, osc=A),
              op((1, 0), 84, vel=2, r=(55, 30, 30, 45), l=(99, 94, 90, 0), osc=A),
              op((1, 0), 90, r=(46, 30, 30, 42), l=(99, 94, 92, 0), detune=3, osc=A),
              op((1, 0), 82, vel=2, r=(55, 30, 30, 45), l=(99, 94, 90, 0), osc=A),
              op((2, 0), 80, r=(44, 30, 30, 42), l=(99, 94, 92, 0), detune=0, osc=A),
              op((1, 0), 78, vel=2, r=(55, 30, 30, 45), l=(99, 94, 90, 0), osc=A),
          ], feedback=0, drift=0.45, unison=3, uniDetune=12.0, uniSpread=90.0,
          lfoWave="Sine", lfoSpeed=32, lfoDelay=70, lfoPmd=5, pms=3, keySync=False, lfoSync=False),

    # 10. フルート: 本体はアナログのサイン寄り（1 倍と 2 倍）。吹き始めの息は、デジタルの 6（強いフィードバックでノイズ寄り）→ 5
    voice("Breath Flute", "Woodwind", ["柔らかい", "細い"],
          "A soft analog flute body with a breathy digital chiff at the start.",
          5, [
              op((1, 0), 99, vel=1, r=(70, 40, 30, 60), l=(99, 94, 92, 0), osc=A, shape=0.1),
              op((1, 0), 42, vel=3, r=(65, 40, 30, 60), l=(85, 70, 66, 0), osc=A),
              op((2, 0), 70, vel=1, r=(70, 40, 30, 60), l=(99, 90, 86, 0), osc=A),
              OFF,
              op((1, 0), 72, vel=4, r=(99, 60, 40, 60), l=(99, 40, 28, 0), osc=D),
              op((7, 0), 80, vel=2, r=(99, 50, 40, 60), l=(99, 85, 80, 0), osc=D),
          ], feedback=7, drift=0.35,
          lfoWave="Sine", lfoSpeed=34, lfoDelay=55, lfoPmd=4, pms=3, keySync=False, lfoSync=True),

    # 11. オルガン: 0.5・1・2・3・4 倍を足し合わせ、6（8 倍）の短い変調で鍵盤を押した瞬間のクリック
    voice("Parlor Organ", "Organ", ["明るい", "硬い"],
          "A clean digital organ from summed partials, with a short key click.",
          25, [
              op((0, 0), 92, r=(99, 99, 99, 85), l=(99, 99, 99, 0), osc=D),
              op((1, 0), 99, r=(99, 99, 99, 85), l=(99, 99, 99, 0), osc=D),
              op((2, 0), 88, r=(99, 99, 99, 85), l=(99, 99, 99, 0), osc=D),
              op((3, 0), 78, r=(99, 99, 99, 85), l=(99, 99, 99, 0), osc=D),
              op((4, 0), 76, r=(99, 99, 99, 85), l=(99, 99, 99, 0), osc=D),
              op((8, 0), 80, vel=2, r=(99, 84, 99, 99), l=(99, 0, 0, 0), osc=D),
          ], feedback=0, drift=0.0,
          lfoWave="Sine", lfoSpeed=62, lfoPmd=2, pms=3, keySync=False, lfoSync=False),

    # 12. 木の鍵盤: 基音に、すぐ消える 4 倍と 10 倍の倍音。打った瞬間の短い胴鳴り
    voice("Rosewood", "Mallet", ["柔らかい", "アタック強め"],
          "A wooden mallet: a mellow tone with quickly fading upper partials.",
          5, [
              op((1, 0), 99, vel=3, r=(99, 42, 30, 50), l=(99, 0, 0, 0), osc=D, rs=4),
              op((1, 0), 52, vel=4, r=(99, 75, 40, 60), l=(99, 0, 0, 0), osc=D, rs=4),
              op((4, 0), 86, vel=4, r=(99, 60, 40, 55), l=(99, 0, 0, 0), osc=D, rs=4),
              OFF,
              op((10, 0), 76, vel=5, r=(99, 72, 45, 60), l=(99, 0, 0, 0), osc=D, rs=4),
              OFF,
          ], feedback=0, drift=0.0, keySync=True),

    # 13. はじく音: 変調をはじいた瞬間だけ強めて明るく、すぐ丸く。アナログの揺れで生っぽく
    voice("Nylon Pluck", "Pluck", ["柔らかい", "温かい", "アタック強め"],
          "A plucked analog string. Bright at the pick, then soft and round.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 36, 28, 58), l=(99, 70, 0, 0), osc=A, shape=0.1, rs=3),
              op((1, 0), 88, vel=4, r=(99, 58, 35, 60), l=(99, 40, 0, 0), osc=A, rs=3),
              op((2, 0), 76, vel=2, r=(99, 40, 30, 58), l=(99, 60, 0, 0), detune=2, osc=A, rs=3),
              op((3, 0), 72, vel=5, r=(99, 68, 40, 60), l=(99, 0, 0, 0), osc=A, rs=3),
              OFF, OFF,
          ], feedback=0, drift=0.3, keySync=True),

    # 14. 効果音: デジタルの変調器の量を S&H の LFO で不規則に動かし、アナログの鳴る側で鳴らす。
    #     ピッチ EG でゆっくり上下し、長く伸びる
    voice("Signal Drift", "FX", ["変化する", "金属的", "余韻長め"],
          "Analog carriers under digital modulators that wander at random. Slowly bends in pitch.",
          5, [
              op((1, 0), 90, r=(40, 30, 30, 30), l=(99, 94, 92, 0), detune=-2, osc=A),
              op((3, 50), 66, r=(35, 25, 30, 35), l=(90, 80, 80, 0), osc=D, ams=3),
              op((1, 0), 86, r=(38, 30, 30, 30), l=(99, 94, 92, 0), detune=2, osc=A),
              op((5, 20), 58, r=(30, 22, 30, 35), l=(80, 90, 80, 0), osc=D, ams=2),
              op((0, 0), 80, r=(36, 30, 30, 30), l=(99, 94, 92, 0), osc=A),
              op((7, 70), 54, r=(25, 20, 30, 35), l=(70, 85, 75, 0), osc=D, ams=3),
          ], feedback=3, drift=0.6, unison=2, uniDetune=10.0, uniSpread=100.0,
          peg_r1=22, peg_r2=18, peg_r3=20, peg_r4=30, peg_l1=53, peg_l2=47, peg_l3=50, peg_l4=46,
          lfoWave="S&H", lfoSpeed=40, lfoAmd=55, lfoPmd=0, pms=0, keySync=False, lfoSync=False),

    # 15. デジタルのベース: 弾いた瞬間の硬い変調（1 倍と 3 倍）と、0.5 倍のサインで締まった低音
    voice("Punch Bass", "Bass", ["硬い", "アタック強め", "モノ"],
          "A tight digital FM bass with a hard attack and a clean sub.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 50, 35, 72), l=(99, 86, 80, 0), osc=D),
              op((1, 0), 88, vel=4, r=(99, 66, 40, 72), l=(99, 58, 52, 0), osc=D),
              op((1, 0), 76, vel=2, r=(99, 50, 35, 72), l=(99, 80, 74, 0), osc=D),
              op((3, 0), 82, vel=5, r=(99, 78, 45, 72), l=(99, 0, 0, 0), osc=D),
              op((0, 0), 80, r=(99, 45, 35, 72), l=(99, 92, 90, 0), osc=D),
              OFF,
          ], feedback=0, drift=0.0, playMode="Mono", glideTime=0.0, keySync=True),

    # 16. 温かい電気ピアノ: 鳴る側はアナログで温かく揺れ、打鍵の倍音（13 倍）はデジタルで澄ませる
    voice("Warm Tine", "E.Piano", ["温かい", "柔らかい"],
          "A warm electric piano: drifting analog body, clear digital tine.",
          5, [
              op((1, 0), 97, vel=2, r=(96, 34, 25, 55), l=(99, 78, 0, 0), osc=A, shape=0.15, rs=3),
              op((1, 0), 64, vel=4, r=(95, 45, 30, 60), l=(99, 55, 0, 0), osc=D, rs=3),
              op((1, 0), 89, vel=3, r=(98, 42, 28, 55), l=(99, 62, 0, 0), detune=2, osc=A, rs=3,
                 bp=60, rd=30, rc="-EXP"),
              op((13, 0), 80, vel=6, r=(99, 62, 45, 60), l=(99, 0, 0, 0), osc=D, rs=4),
              op((2, 0), 66, vel=3, r=(98, 45, 28, 55), l=(99, 50, 0, 0), detune=-2, osc=A, rs=3),
              op((1, 0), 50, vel=4, r=(95, 50, 30, 60), l=(99, 40, 0, 0), osc=D, rs=3),
          ], feedback=0, drift=0.3, keySync=False),
]

ROUND3 = [
    # 17. 電子タム: アナログの胴鳴りに、叩いた瞬間の大きな音程の落ち込み。3 は 1.41 倍の変調で皮のにごり、
    #     6（強いフィードバックでノイズ）→ 5 でスティックの当たり
    voice("Synth Tom", "Percussion", ["太い", "アタック強め"],
          "An electronic analog tom with a deep pitch drop. Play it across the keyboard.",
          29, [
              op((1, 0), 99, vel=2, r=(99, 40, 30, 40), l=(99, 0, 0, 0), osc=A, shape=0.3, drive=0.35, rs=1),
              op((1, 50), 60, vel=4, r=(99, 55, 40, 50), l=(99, 0, 0, 0), osc=A, rs=1),
              op((1, 0), 80, vel=4, r=(99, 62, 45, 55), l=(99, 0, 0, 0), osc=A),
              op((1, 41), 76, vel=5, r=(99, 70, 50, 60), l=(99, 0, 0, 0), osc=A),
              op((1, 0), 84, vel=5, r=(99, 80, 60, 75), l=(99, 0, 0, 0), osc=A),
              op((1, 0), 90, vel=4, r=(99, 78, 60, 75), l=(99, 0, 0, 0), osc=A),
          ], feedback=7, drift=0.25, keySync=True,
          peg_r1=62, peg_r2=99, peg_r3=99, peg_r4=99, peg_l1=50, peg_l2=50, peg_l3=50, peg_l4=64),

    # 17b. スチールパン: 1 倍・2 倍・3 倍の鳴る側を少しずつずらし、叩いた瞬間だけ変調を強めて明るく
    voice("Steel Pan", "Percussion", ["明るい", "金属的", "アタック強め"],
          "A bright digital steel pan. Slightly detuned partials and a quick, ringing decay.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 38, 28, 45), l=(99, 0, 0, 0), osc=D, rs=3),
              op((1, 0), 84, vel=5, r=(99, 56, 40, 55), l=(99, 30, 0, 0), osc=D, rs=3),
              op((2, 0), 86, vel=3, r=(99, 42, 30, 48), l=(99, 0, 0, 0), detune=3, osc=D, rs=3),
              op((1, 0), 72, vel=5, r=(99, 58, 40, 55), l=(99, 0, 0, 0), osc=D, rs=3),
              op((3, 1), 74, vel=4, r=(99, 50, 35, 50), l=(99, 0, 0, 0), osc=D, rs=3),
              op((1, 41), 58, vel=6, r=(99, 70, 45, 60), l=(99, 0, 0, 0), osc=D, rs=3),
          ], feedback=0, drift=0.0, keySync=True),

    # 17c. カウベル: 1 倍と 1.48 倍の 2 音を、それぞれ 2 倍で変調して奇数倍音だけの硬い音にする。
    #      最初に強く鳴って、少し残ってから消える
    voice("Cowbell", "Percussion", ["硬い", "金属的", "アタック強め"],
          "A hard digital cowbell: two square-like tones a little over a fifth apart.",
          5, [
              op((1, 0), 97, vel=2, r=(99, 68, 42, 55), l=(99, 80, 0, 0), osc=D),
              op((2, 0), 78, vel=3, r=(99, 66, 42, 55), l=(99, 84, 0, 0), osc=D),
              op((1, 48), 92, vel=2, r=(99, 68, 42, 55), l=(99, 80, 0, 0), osc=D),
              op((2, 96), 74, vel=3, r=(99, 66, 42, 55), l=(99, 84, 0, 0), osc=D),
              OFF, OFF,
          ], feedback=0, drift=0.0, keySync=True),

    # 17d. ウッドブロック: 短く乾いた「コッ」。基音に 3.4 倍の短い変調と、すぐ消える 2.7 倍の鳴る側
    voice("Wood Block", "Percussion", ["硬い", "細い", "アタック強め"],
          "A short, dry analog wood block click.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 64, 50, 60), l=(99, 0, 0, 0), osc=A, rs=2),
              op((3, 40), 70, vel=4, r=(99, 85, 60, 70), l=(99, 0, 0, 0), osc=A, rs=2),
              op((2, 70), 80, vel=3, r=(99, 80, 55, 65), l=(99, 0, 0, 0), osc=A, rs=2),
              op((1, 0), 50, vel=5, r=(99, 88, 60, 70), l=(99, 0, 0, 0), osc=A, rs=2),
              OFF, OFF,
          ], feedback=0, drift=0.2, keySync=True),

    # 17e. ハンドドラム: アナログの胴鳴りと、手で叩いた瞬間のノイズ（デジタルの 6 → 5）。音程はわずかに落ちる
    voice("Hand Drum", "Percussion", ["温かい", "アタック強め"],
          "A warm hand drum: analog skin tone with a noisy digital slap.",
          29, [
              op((1, 0), 99, vel=2, r=(99, 50, 35, 50), l=(99, 0, 0, 0), osc=A, shape=0.2, rs=2),
              op((1, 50), 70, vel=4, r=(99, 62, 45, 55), l=(99, 0, 0, 0), osc=A, rs=2),
              op((1, 0), 82, vel=4, r=(99, 66, 45, 55), l=(99, 0, 0, 0), osc=A, rs=2),
              op((1, 41), 74, vel=5, r=(99, 72, 50, 60), l=(99, 0, 0, 0), osc=A),
              op((2, 0), 90, vel=6, r=(99, 80, 60, 75), l=(99, 0, 0, 0), osc=A),
              op((1, 0), 94, vel=4, r=(99, 78, 60, 75), l=(99, 0, 0, 0), osc=D),
          ], feedback=7, drift=0.3, keySync=True,
          peg_r1=78, peg_r2=99, peg_r3=99, peg_r4=99, peg_l1=50, peg_l2=50, peg_l3=50, peg_l4=54),

    # 18. ゆっくりのパッド: アナログの 3 つの組をずらし、遅い三角の LFO で変調の量だけを揺らして明るさを満ち引きさせる
    voice("Slow Tide", "Pad", ["柔らかい", "ゆっくり立ち上がる", "変化する"],
          "A slow analog pad whose brightness ebbs and flows like a tide.",
          5, [
              op((1, 0), 99, r=(30, 25, 30, 30), l=(99, 94, 92, 0), detune=-2, osc=A, shape=0.4),
              op((1, 0), 70, r=(25, 20, 30, 32), l=(90, 84, 80, 0), osc=A, ams=3),
              op((2, 0), 90, r=(32, 25, 30, 30), l=(99, 92, 90, 0), detune=2, osc=A, shape=0.3),
              op((1, 0), 62, r=(22, 20, 30, 32), l=(85, 80, 76, 0), osc=A, ams=3),
              op((0, 0), 93, r=(34, 25, 30, 30), l=(99, 94, 92, 0), osc=A, shape=0.5),
              op((3, 0), 50, r=(20, 18, 30, 32), l=(80, 76, 70, 0), osc=A, ams=2),
          ], feedback=0, drift=0.5, unison=2, uniDetune=9.0, uniSpread=90.0,
          lfoWave="Triangle", lfoSpeed=14, lfoAmd=45, lfoPmd=0, pms=0, keySync=False, lfoSync=False),

    # 19. チェンバロ寄り: 強い 1:1 の変調と 5 倍の変調で倍音の多い硬い音。6 はフィードバックで少しざらつかせる。
    #     高い音ほど短く、離すとすぐ止まる
    voice("Quill Keys", "Keys", ["明るい", "硬い", "細い"],
          "A bright, plucked digital harpsichord-like tone. Higher notes decay faster.",
          5, [
              op((1, 0), 96, vel=1, r=(99, 38, 28, 72), l=(99, 70, 0, 0), osc=D, rs=4),
              op((1, 0), 86, vel=2, r=(99, 40, 30, 72), l=(99, 80, 0, 0), osc=D, rs=4),
              op((2, 0), 82, vel=1, r=(99, 40, 30, 72), l=(99, 66, 0, 0), detune=2, osc=D, rs=4),
              op((5, 0), 72, vel=3, r=(99, 48, 32, 72), l=(99, 50, 0, 0), osc=D, rs=4),
              op((1, 0), 80, vel=1, r=(99, 42, 30, 72), l=(99, 62, 0, 0), detune=-2, osc=D, rs=4),
              op((3, 0), 70, vel=3, r=(99, 50, 32, 72), l=(99, 50, 0, 0), osc=D, rs=4),
          ], feedback=4, drift=0.0, keySync=True),

    # 20. 塔の鐘: 整数倍から外れた変調（1.4・2.8・4.6 倍）で鐘らしい倍音。低いうなり（0.5 倍）が長く残る
    voice("Tower Bell", "Bell", ["金属的", "余韻長め"],
          "A large digital bell: inharmonic partials over a long, low hum.",
          5, [
              op((1, 0), 96, vel=2, r=(99, 26, 20, 30), l=(99, 0, 0, 0), osc=D, rs=2),
              op((1, 40), 80, vel=4, r=(99, 34, 25, 35), l=(99, 0, 0, 0), osc=D, rs=2),
              op((2, 0), 84, vel=3, r=(99, 30, 22, 30), l=(99, 0, 0, 0), detune=2, osc=D, rs=2),
              op((2, 40), 72, vel=5, r=(99, 42, 28, 35), l=(99, 0, 0, 0), osc=D, rs=2),
              op((0, 0), 90, vel=1, r=(99, 22, 18, 28), l=(99, 0, 0, 0), detune=-2, osc=D, rs=2),
              op((4, 60), 60, vel=5, r=(99, 40, 28, 35), l=(99, 0, 0, 0), osc=D, rs=2),
          ], feedback=0, drift=0.0, keySync=True),

    # 21. ホルン: Brass Section と同じ形（6 → 3・4・5）で変調を弱く、Sin-Tri を三角寄りにして丸く。ゆっくり立ち上がる
    voice("Soft Horns", "Brass", ["柔らかい", "温かい", "ゆっくり立ち上がる"],
          "Mellow analog horns. A rounder, slower swell than Brass Section.",
          22, [
              op((0, 0), 90, r=(55, 40, 30, 50), l=(99, 92, 90, 0), osc=A, shape=0.4),
              op((1, 0), 52, vel=3, r=(48, 40, 30, 50), l=(85, 70, 66, 0), osc=A),
              op((1, 0), 97, r=(52, 40, 30, 52), l=(99, 94, 92, 0), detune=-2, osc=A, shape=0.3),
              op((1, 0), 95, r=(52, 40, 30, 52), l=(99, 94, 92, 0), detune=0, osc=A, shape=0.3),
              op((1, 0), 95, r=(52, 40, 30, 52), l=(99, 94, 92, 0), detune=2, osc=A, shape=0.3),
              op((1, 0), 74, vel=4, r=(44, 36, 30, 50), l=(88, 76, 70, 0), osc=A),
          ], feedback=3, drift=0.35, unison=2, uniDetune=7.0, uniSpread=50.0,
          lfoWave="Sine", lfoSpeed=32, lfoDelay=65, lfoPmd=3, pms=3, keySync=False, lfoSync=False),

    # 22. オーボエ寄り: 1:1 の変調で倍音を作り、3 倍の鳴る側で鼻にかかった帯域を持ち上げる。遅れてビブラート
    voice("Double Reed", "Woodwind", ["細い", "明るい"],
          "A thin, nasal digital reed with a lifted mid band and delayed vibrato.",
          5, [
              op((1, 0), 99, vel=1, r=(80, 40, 30, 62), l=(99, 92, 90, 0), osc=D),
              op((1, 0), 80, vel=3, r=(75, 40, 30, 62), l=(95, 86, 84, 0), osc=D),
              op((3, 0), 88, vel=2, r=(80, 40, 30, 62), l=(99, 90, 88, 0), osc=D),
              op((1, 0), 70, vel=3, r=(75, 40, 30, 62), l=(95, 84, 82, 0), osc=D),
              op((2, 0), 78, vel=1, r=(80, 40, 30, 62), l=(99, 90, 88, 0), osc=D),
              op((1, 0), 60, vel=3, r=(75, 40, 30, 62), l=(95, 84, 82, 0), osc=D),
          ], feedback=2, drift=0.0,
          lfoWave="Sine", lfoSpeed=38, lfoDelay=60, lfoPmd=5, pms=4, keySync=True, lfoSync=True),

    # 23. うなるベース: アナログの鳴る側に Drive、デジタルの変調を弾いた瞬間に持ち上げてから引く。6 はフィードバックでざらつき
    voice("Growl Bass", "Bass", ["太い", "変化する", "モノ"],
          "Driven analog carriers under digital modulators that swell and pull back. Mono.",
          5, [
              op((1, 0), 99, vel=1, r=(99, 50, 35, 72), l=(99, 92, 88, 0), osc=A, shape=0.2, drive=0.55),
              op((1, 0), 76, vel=3, r=(70, 45, 35, 72), l=(99, 70, 62, 0), osc=D),
              op((0, 0), 90, vel=1, r=(99, 50, 35, 72), l=(99, 94, 92, 0), osc=A, shape=0.4),
              op((1, 0), 58, vel=3, r=(65, 45, 35, 72), l=(95, 60, 55, 0), osc=D),
              op((1, 0), 74, vel=1, r=(99, 50, 35, 72), l=(99, 90, 86, 0), detune=4, osc=A, drive=0.3),
              op((2, 0), 66, vel=3, r=(68, 42, 35, 72), l=(99, 58, 50, 0), osc=D),
          ], feedback=5, drift=0.35, playMode="Mono", glideTime=0.0, keySync=True),

    # 24. 中の抜けたリード: 1 倍を 2 倍で変調すると奇数倍音だけが並び、矩形波寄りになる。
    #     アナログの鳴る側をずらして重ね、Legato でグライド、遅れてビブラート
    voice("Hollow Lead", "Lead", ["細い", "明るい", "モノ"],
          "A hollow, square-like lead from odd harmonics. Legato glide and delayed vibrato.",
          5, [
              op((1, 0), 96, vel=1, r=(99, 50, 30, 60), l=(99, 94, 92, 0), osc=A),
              op((2, 0), 78, vel=3, r=(99, 50, 30, 60), l=(99, 90, 88, 0), osc=D),
              op((1, 0), 90, vel=1, r=(99, 50, 30, 60), l=(99, 94, 92, 0), detune=-4, osc=A),
              op((2, 0), 76, vel=3, r=(99, 50, 30, 60), l=(99, 90, 88, 0), osc=D),
              op((1, 0), 84, vel=1, r=(99, 50, 30, 60), l=(99, 94, 92, 0), detune=4, osc=A),
              op((2, 0), 72, vel=3, r=(99, 50, 30, 60), l=(99, 90, 88, 0), osc=D),
          ], feedback=0, drift=0.4, playMode="Legato", glideTime=0.06, glideMode="Fingered",
          lfoWave="Sine", lfoSpeed=36, lfoDelay=60, lfoPmd=6, pms=4, keySync=True, lfoSync=True),
]

ROUND4 = [
    # 25. 声のようなパッド: 基音の組に、3 倍と 5 倍の鳴る側で「アー」の帯域を足す。
    #     5 は 6（フィードバックでノイズ寄り）に弱く変調されて息が混じる。ゆっくり立ち上がり、遅れてビブラート
    voice("Air Choir", "Pad", ["柔らかい", "ゆっくり立ち上がる", "ユニゾン"],
          "A breathy digital choir pad with an open 'ah' vowel colour.",
          5, [
              op((1, 0), 96, r=(40, 30, 30, 40), l=(99, 94, 92, 0), osc=D),
              op((1, 0), 62, vel=2, r=(36, 30, 30, 42), l=(90, 84, 80, 0), osc=D),
              op((3, 0), 84, r=(42, 30, 30, 40), l=(99, 92, 90, 0), detune=2, osc=D),
              op((1, 0), 52, vel=2, r=(36, 30, 30, 42), l=(85, 80, 76, 0), osc=D),
              op((5, 0), 70, r=(44, 30, 30, 40), l=(99, 90, 86, 0), detune=-2, osc=D),
              op((1, 0), 50, r=(36, 30, 30, 42), l=(90, 84, 80, 0), osc=D),
          ], feedback=7, drift=0.0, unison=2, uniDetune=9.0, uniSpread=80.0,
          lfoWave="Sine", lfoSpeed=30, lfoDelay=70, lfoPmd=4, pms=3, keySync=False, lfoSync=False),

    # 26. ピアノ寄りの鍵盤: アナログの胴（1 倍と 2 倍）をデジタルの変調で強く弾くほど硬くする。
    #     5・6 はデジタルで、ハンマーが当たる瞬間の短い「コン」
    voice("Ivory Keys", "Keys", ["明るい", "アタック強め"],
          "Piano-like keys: an analog body and a hard digital hammer. Harder playing is brighter.",
          5, [
              op((1, 0), 99, vel=3, r=(99, 34, 24, 52), l=(99, 76, 0, 0), osc=A, shape=0.1, rs=3),
              op((1, 0), 82, vel=5, r=(99, 48, 30, 55), l=(99, 56, 0, 0), osc=D, rs=3),
              op((2, 0), 82, vel=3, r=(99, 38, 26, 52), l=(99, 66, 0, 0), detune=2, osc=A, rs=3,
                 bp=60, rd=20, rc="-EXP"),
              op((1, 0), 72, vel=5, r=(99, 52, 32, 55), l=(99, 46, 0, 0), osc=D, rs=3),
              op((1, 0), 76, vel=5, r=(99, 80, 55, 70), l=(99, 0, 0, 0), osc=D, rs=3),
              op((7, 0), 70, vel=5, r=(99, 82, 55, 70), l=(99, 0, 0, 0), osc=D, rs=3),
          ], feedback=4, drift=0.2, keySync=True),

    # 27. 歪んだ電気ピアノ: すべてアナログ。鳴る側に強めの Drive、14 倍の打鍵音。強く弾くほど荒れる
    voice("Rust Tine", "E.Piano", ["太い", "硬い", "アタック強め"],
          "A driven analog electric piano that turns gritty when played hard.",
          5, [
              op((1, 0), 96, vel=3, r=(96, 36, 26, 55), l=(99, 76, 0, 0), osc=A, shape=0.1, drive=0.6, rs=3),
              op((1, 0), 74, vel=6, r=(95, 44, 30, 60), l=(99, 58, 0, 0), osc=A, rs=3),
              op((1, 0), 86, vel=3, r=(98, 40, 28, 55), l=(99, 66, 0, 0), detune=3, osc=A, drive=0.4, rs=3,
                 bp=60, rd=30, rc="-EXP"),
              op((14, 0), 70, vel=6, r=(99, 64, 45, 60), l=(99, 0, 0, 0), osc=A, rs=4),
              op((1, 0), 80, vel=3, r=(98, 38, 26, 55), l=(99, 64, 0, 0), detune=-3, osc=A, rs=3),
              op((1, 0), 60, vel=6, r=(95, 48, 30, 60), l=(99, 44, 0, 0), osc=A, rs=3),
          ], feedback=0, drift=0.4, keySync=False),

    # 28. ハンドベル: 1 倍を 3.5 倍で変調すると 1・2.5・4.5・6 倍…と鐘らしく並ぶ。もう 1 組（2 倍を 2.8 倍で）でうなり。
    #     変調は早めに消えて、丸いサインが長く残る。アナログの揺れで温かく
    voice("Hand Bells", "Bell", ["柔らかい", "温かい", "余韻長め"],
          "Soft analog hand bells. A gentle strike that settles into a warm, wavering ring.",
          5, [
              op((1, 0), 97, vel=2, r=(99, 30, 22, 36), l=(99, 0, 0, 0), osc=A, rs=2),
              op((3, 17), 72, vel=5, r=(99, 46, 30, 45), l=(99, 0, 0, 0), osc=A, rs=2),
              op((2, 0), 84, vel=2, r=(99, 32, 24, 38), l=(99, 0, 0, 0), detune=3, osc=A, rs=2),
              op((2, 40), 60, vel=5, r=(99, 50, 32, 45), l=(99, 0, 0, 0), osc=A, rs=2),
              op((1, 0), 80, vel=2, r=(99, 30, 22, 36), l=(99, 0, 0, 0), detune=-3, osc=A, rs=2),
              OFF,
          ], feedback=0, drift=0.4, keySync=True),

    # 29. 細い弦: デジタルの 3 つの組（1・1・2 倍）を少しずつずらし、変調はゆっくり持ち上げて明るく細く。遅れてビブラート
    voice("Silk Strings", "Strings", ["明るい", "細い", "ゆっくり立ち上がる"],
          "Thin, bright digital strings. A smooth bow and delayed vibrato.",
          5, [
              op((1, 0), 94, r=(48, 30, 30, 44), l=(99, 94, 92, 0), detune=-3, osc=D),
              op((1, 0), 88, vel=2, r=(40, 30, 30, 46), l=(92, 90, 86, 0), osc=D),
              op((1, 0), 90, r=(50, 30, 30, 44), l=(99, 94, 92, 0), detune=3, osc=D),
              op((1, 0), 86, vel=2, r=(40, 30, 30, 46), l=(92, 90, 86, 0), osc=D),
              op((2, 0), 84, r=(46, 30, 30, 44), l=(99, 94, 92, 0), detune=1, osc=D),
              op((1, 0), 82, vel=2, r=(40, 30, 30, 46), l=(92, 90, 86, 0), osc=D),
          ], feedback=0, drift=0.0, unison=2, uniDetune=10.0, uniSpread=90.0,
          lfoWave="Sine", lfoSpeed=34, lfoDelay=65, lfoPmd=5, pms=3, keySync=False, lfoSync=False),

    # 30. ロック寄りのオルガン: 0.5・1・2・3・4 倍のアナログを Drive で歪ませる。
    #     6（3 倍）が 4・5 を短く変調して押した瞬間のかみつき。ユニゾンと速めのビブラートで揺らす
    voice("Tube Organ", "Organ", ["太い", "明るい", "ユニゾン"],
          "A driven analog rock organ with a short percussive bite and a fast wobble.",
          25, [
              op((0, 0), 88, r=(99, 99, 99, 85), l=(99, 99, 99, 0), osc=A, drive=0.5),
              op((1, 0), 94, r=(99, 99, 99, 85), l=(99, 99, 99, 0), osc=A, drive=0.5),
              op((2, 0), 86, r=(99, 99, 99, 85), l=(99, 99, 99, 0), osc=A, drive=0.4),
              op((3, 0), 76, r=(99, 99, 99, 85), l=(99, 99, 99, 0), osc=A),
              op((4, 0), 72, r=(99, 99, 99, 85), l=(99, 99, 99, 0), osc=A),
              op((3, 0), 70, vel=2, r=(99, 70, 99, 99), l=(99, 40, 40, 0), osc=A),
          ], feedback=2, drift=0.35, unison=2, uniDetune=6.0, uniSpread=60.0,
          lfoWave="Sine", lfoSpeed=70, lfoPmd=3, pms=3, keySync=False, lfoSync=False),

    # 31. ビブラフォン寄り: アナログの 1 倍が長く鳴り、4 倍の鳴る側は早めに消える。打った瞬間はデジタルの変調で硬く。
    #     鳴る側の音量を LFO で揺らしてトレモロ
    voice("Vibe Bars", "Mallet", ["金属的", "柔らかい", "余韻長め"],
          "Vibraphone-like metal bars with a soft strike and a gentle tremolo.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 32, 24, 40), l=(99, 0, 0, 0), osc=A, rs=2, ams=2),
              op((4, 0), 66, vel=5, r=(99, 66, 40, 55), l=(99, 0, 0, 0), osc=D, rs=2),
              op((4, 0), 72, vel=3, r=(99, 48, 32, 45), l=(99, 0, 0, 0), osc=A, rs=2, ams=2),
              op((1, 0), 44, vel=4, r=(99, 60, 40, 55), l=(99, 0, 0, 0), osc=D, rs=2),
              op((1, 0), 82, vel=2, r=(99, 32, 24, 40), l=(99, 0, 0, 0), detune=2, osc=A, rs=2, ams=2),
              op((3, 0), 50, vel=5, r=(99, 72, 45, 55), l=(99, 0, 0, 0), osc=D, rs=2),
          ], feedback=0, drift=0.25, keySync=True,
          lfoWave="Sine", lfoSpeed=56, lfoAmd=30, lfoPmd=0, pms=0, lfoSync=False),

    # 32. カリンバ: デジタルの 1 倍が鳴り、はじいた瞬間だけ 5.4 倍の金属の響き。5・6 で爪の当たる短いノイズ
    voice("Thumb Piano", "Pluck", ["明るい", "金属的", "アタック強め"],
          "A digital thumb piano: a clear tone with a quick metallic tine and a soft click.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 40, 30, 50), l=(99, 0, 0, 0), osc=D, rs=3),
              op((1, 0), 62, vel=4, r=(99, 66, 45, 60), l=(99, 0, 0, 0), osc=D, rs=3),
              op((5, 40), 90, vel=4, r=(99, 62, 45, 60), l=(99, 0, 0, 0), osc=D, rs=3),
              op((1, 0), 40, vel=5, r=(99, 72, 50, 60), l=(99, 0, 0, 0), osc=D, rs=3),
              op((3, 0), 78, vel=5, r=(99, 82, 60, 70), l=(99, 0, 0, 0), osc=D),
              op((1, 0), 80, vel=4, r=(99, 85, 60, 70), l=(99, 0, 0, 0), osc=D),
          ], feedback=7, drift=0.0, keySync=True),
]

VOICES = ROUND1 + ROUND2 + ROUND3 + ROUND4


def variant(base, name, category=None, tags=None, comment=None, **changes):
    """元の音色を写して一部だけ変える。changes は params のキー（op2_level など）。None はキーを消す（初期値に戻す）"""
    src = next(v for v in VOICES if v["name"] == base)
    v = json.loads(json.dumps(src))
    v["name"] = name
    if category is not None:
        v["category"] = category
    if tags is not None:
        v["tags"] = tags
    if comment is not None:
        v["comment"] = comment
    for k, val in changes.items():
        if val is None:
            v["params"].pop(k, None)
        else:
            v["params"][k] = val
    return v


def op_params(n, o):
    return {"op%d_%s" % (n, k): val for k, val in o.items()}


# 改良（2026-11-23 の感想から）。名前に連番。元の音色は番号なし
ROUND5 = [
    # しゃくり上げを小さく、短く
    variant("Brass Section", "Brass Section 2", peg_l4=48, peg_r1=86),
    # 音はそのまま、Lead として
    variant("Breath Flute", "Breath Lead 2", category="Lead", tags=["柔らかい", "細い"],
            comment="A soft, breathy analog lead with a digital chiff at the start."),
    # 太く: ユニゾン 2、鳴る側をさらに少し歪ませる
    variant("Copper Lead", "Copper Lead 2", tags=["明るい", "太い", "ユニゾン"],
            unison=2, uniDetune=9.0, uniSpread=50.0, op1_drive=0.4, op3_drive=0.25, op5_drive=0.2),
    # 金属感: 2 組の変調を強め、3 つ目の組（4.2 倍を 1.41 倍で）で整数倍から外れた響きを足す
    variant("Cowbell", "Cowbell 2", op2_level=86, op4_level=82,
            **op_params(5, op((4, 20), 74, vel=3, r=(99, 62, 42, 55), l=(99, 70, 0, 0), osc=D)),
            **op_params(6, op((1, 41), 70, vel=4, r=(99, 66, 42, 55), l=(99, 70, 0, 0), osc=D))),
    # 音程感を減らす: 変調の比を整数から外して倍音を不規則に並べ、6 にフィードバックでざらつきを足す
    variant("Cowbell", "Cowbell 3", op2_level=88, op2_coarse=2, op2_fine=37, op4_level=84, op4_coarse=3, op4_fine=11,
            feedback=4,
            **op_params(5, op((4, 20), 76, vel=3, r=(99, 62, 42, 55), l=(99, 70, 0, 0), osc=D)),
            **op_params(6, op((1, 41), 74, vel=4, r=(99, 66, 42, 55), l=(99, 70, 0, 0), osc=D))),
    # ユニゾン 4
    variant("Growl Bass", "Growl Bass 2", tags=["太い", "変化する", "モノ", "ユニゾン"],
            unison=4, uniDetune=8.0, uniSpread=40.0),
    # 方向 1: 胴を太く深く（音程の落ち込みを大きく、胴鳴りを長く、Drive）
    variant("Hand Drum", "Hand Drum 2", peg_l4=57, peg_r1=70,
            op1_r2=44, op1_drive=0.35, op2_level=78, op2_r2=56, op3_level=86),
    # 方向 2: 手の当たりを明るく（叩いた瞬間のノイズと皮のにごりを強く、高めの倍音を足す）
    variant("Hand Drum", "Hand Drum 3",
            op4_level=82, op5_level=94, op5_r2=76, op6_level=97, op2_coarse=2, op2_fine=30, op2_level=74),
    # アタックを強く: 変調を弾いた瞬間だけ大きくしてから少し引く
    variant("Hollow Lead", "Hollow Lead 2",
            op2_level=86, op2_l2=78, op2_l3=76, op2_r2=45,
            op4_level=84, op4_l2=78, op4_l3=76, op4_r2=45,
            op6_level=80, op6_l2=78, op6_l3=76, op6_r2=45),
]

ROUNDS = {1: ROUND1, 2: ROUND2, 3: ROUND3, 4: ROUND4, 5: ROUND5}
VOICES = VOICES + ROUND5


def main():
    # 使い方: python tools/make_factory_voices.py <出力フォルダー> [回の番号（カンマ区切り）]
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join("Voices", "Factory")
    rounds = [int(x) for x in sys.argv[2].split(",")] if len(sys.argv) > 2 else sorted(ROUNDS)
    os.makedirs(out, exist_ok=True)
    chosen = [v for r in rounds for v in ROUNDS[r]]
    names = [v["name"] for v in VOICES]
    assert len(names) == len(set(names)), "同じ名前の音色がある"
    for v in chosen:
        path = os.path.join(out, v["name"] + ".hfm")
        with io.open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(json.dumps(v, ensure_ascii=False, indent=2) + "\n")
    print(len(chosen), "voices ->", out)


if __name__ == "__main__":
    main()
