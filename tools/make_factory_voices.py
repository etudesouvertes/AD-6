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
    voice("Tuning Fork", "Bell", ["Bright", "Long Tail", "Metallic"],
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
    voice("Glass Tine", "E.Piano", ["Bright", "Punchy", "Metallic"],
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
    voice("Bimetal Pad", "Pad", ["Warm", "Slow Attack", "Evolving"],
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
    voice("Brass Section", "Brass", ["Bright", "Fat", "Unison"],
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
    voice("Warm Bass", "Bass", ["Fat", "Warm", "Mono"],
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
    voice("Felt Keys", "Keys", ["Soft", "Warm", "Fat"],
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
    voice("Copper Lead", "Lead", ["Bright", "Fat", "Mono"],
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
    voice("Metal Hit", "Percussion", ["Metallic", "Hard", "Punchy"],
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
    voice("Bowed Ensemble", "Strings", ["Warm", "Slow Attack", "Unison"],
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
    voice("Breath Flute", "Woodwind", ["Soft", "Thin"],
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
    voice("Parlor Organ", "Organ", ["Bright", "Hard"],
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
    voice("Rosewood", "Mallet", ["Soft", "Punchy"],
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
    voice("Nylon Pluck", "Pluck", ["Soft", "Warm", "Punchy"],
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
    voice("Signal Drift", "FX", ["Evolving", "Metallic", "Long Tail"],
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
    voice("Punch Bass", "Bass", ["Hard", "Punchy", "Mono"],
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
    voice("Warm Tine", "E.Piano", ["Warm", "Soft"],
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
    voice("Synth Tom", "Percussion", ["Fat", "Punchy"],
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
    voice("Steel Pan", "Percussion", ["Bright", "Metallic", "Punchy"],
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
    voice("Cowbell", "Percussion", ["Hard", "Metallic", "Punchy"],
          "A hard digital cowbell: two square-like tones a little over a fifth apart.",
          5, [
              op((1, 0), 97, vel=2, r=(99, 68, 42, 55), l=(99, 80, 0, 0), osc=D),
              op((2, 0), 78, vel=3, r=(99, 66, 42, 55), l=(99, 84, 0, 0), osc=D),
              op((1, 48), 92, vel=2, r=(99, 68, 42, 55), l=(99, 80, 0, 0), osc=D),
              op((2, 96), 74, vel=3, r=(99, 66, 42, 55), l=(99, 84, 0, 0), osc=D),
              OFF, OFF,
          ], feedback=0, drift=0.0, keySync=True),

    # 17d. ウッドブロック: 短く乾いた「コッ」。基音に 3.4 倍の短い変調と、すぐ消える 2.7 倍の鳴る側
    voice("Wood Block", "Percussion", ["Hard", "Thin", "Punchy"],
          "A short, dry analog wood block click.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 64, 50, 60), l=(99, 0, 0, 0), osc=A, rs=2),
              op((3, 40), 70, vel=4, r=(99, 85, 60, 70), l=(99, 0, 0, 0), osc=A, rs=2),
              op((2, 70), 80, vel=3, r=(99, 80, 55, 65), l=(99, 0, 0, 0), osc=A, rs=2),
              op((1, 0), 50, vel=5, r=(99, 88, 60, 70), l=(99, 0, 0, 0), osc=A, rs=2),
              OFF, OFF,
          ], feedback=0, drift=0.2, keySync=True),

    # 17e. ハンドドラム: アナログの胴鳴りと、手で叩いた瞬間のノイズ（デジタルの 6 → 5）。音程はわずかに落ちる
    voice("Hand Drum", "Percussion", ["Warm", "Punchy"],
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
    voice("Slow Tide", "Pad", ["Soft", "Slow Attack", "Evolving"],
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
    voice("Quill Keys", "Keys", ["Bright", "Hard", "Thin"],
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
    voice("Tower Bell", "Bell", ["Metallic", "Long Tail"],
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
    voice("Soft Horns", "Brass", ["Soft", "Warm", "Slow Attack"],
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
    voice("Double Reed", "Woodwind", ["Thin", "Bright"],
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
    voice("Growl Bass", "Bass", ["Fat", "Evolving", "Mono"],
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
    voice("Hollow Lead", "Lead", ["Thin", "Bright", "Mono"],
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
    voice("Air Choir", "Pad", ["Soft", "Slow Attack", "Unison"],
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
    voice("Ivory Keys", "Keys", ["Bright", "Punchy"],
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
    voice("Rust Tine", "E.Piano", ["Fat", "Hard", "Punchy"],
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
    voice("Hand Bells", "Bell", ["Soft", "Warm", "Long Tail"],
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
    voice("Silk Strings", "Strings", ["Bright", "Thin", "Slow Attack"],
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
    voice("Tube Organ", "Organ", ["Fat", "Bright", "Unison"],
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
    voice("Vibe Bars", "Mallet", ["Metallic", "Soft", "Long Tail"],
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
    voice("Thumb Piano", "Pluck", ["Bright", "Metallic", "Punchy"],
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
    variant("Breath Flute", "Breath Lead 2", category="Lead", tags=["Soft", "Thin"],
            comment="A soft, breathy analog lead with a digital chiff at the start."),
    # 太く: ユニゾン 2、鳴る側をさらに少し歪ませる
    variant("Copper Lead", "Copper Lead 2", tags=["Bright", "Fat", "Unison"],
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
    variant("Growl Bass", "Growl Bass 2", tags=["Fat", "Evolving", "Mono", "Unison"],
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

# 6 回目: Japan・B-2 Unit の頃の音の「ああ、あの音っぽい」と、アナログとデジタルを混ぜたパッド。
# アナログ寄りの音は FM 方式を Exponential に（Prophet-5 の Poly-Mod と同じ種類の FM）
ROUND6 = [
    # 33. 漆のベル: アナログの鳴る側を整数倍から外れたアナログの変調（2.82 倍）で冷たい金属に。
    #     デジタルの組（2 倍を 3 倍で）は澄んだ芯、6（7 倍）は LFO でかすかにきらめく。ゆっくり立ち上がる
    voice("Lacquer Bells", "Pad", ["Metallic", "Slow Attack", "Evolving"],
          "Cold analog metal over a clear digital core. A slow, glassy bell pad.",
          5, [
              op((1, 0), 94, r=(50, 30, 28, 34), l=(99, 90, 86, 0), detune=-2, osc=A, shape=0.2),
              op((2, 41), 70, vel=2, r=(55, 26, 25, 36), l=(90, 72, 66, 0), osc=A),
              op((2, 0), 84, r=(52, 30, 28, 34), l=(99, 90, 86, 0), detune=2, osc=D),
              op((3, 0), 56, vel=2, r=(48, 28, 28, 36), l=(85, 76, 72, 0), osc=D),
              op((0, 0), 82, r=(48, 30, 28, 34), l=(99, 92, 88, 0), osc=A, shape=0.4),
              op((7, 0), 46, r=(40, 20, 28, 36), l=(70, 80, 70, 0), osc=D, ams=2),
          ], feedback=0, fmMode="Exponential", drift=0.5, unison=2, uniDetune=8.0, uniSpread=90.0,
          lfoWave="Triangle", lfoSpeed=18, lfoAmd=25, lfoPmd=2, pms=2, keySync=False, lfoSync=False),

    # 34. 5 度のパッド: 1・1.5・0.5 倍の鳴る側をそれぞれ 1:1 の変調でノコギリ寄りにして、5 度を重ねる。
    #     アナログの揺れとユニゾンで、少し陰のある厚い音
    voice("Velvet Fifths", "Pad", ["Warm", "Dark", "Slow Attack"],
          "A dusky analog pad built from stacked fifths.",
          5, [
              op((1, 0), 94, r=(42, 30, 30, 36), l=(99, 94, 92, 0), detune=-3, osc=A, shape=0.3),
              op((1, 0), 66, vel=2, r=(36, 28, 30, 38), l=(88, 80, 76, 0), osc=A),
              op((1, 50), 86, r=(44, 30, 30, 36), l=(99, 94, 92, 0), detune=3, osc=A, shape=0.3),
              op((1, 0), 60, vel=2, r=(36, 28, 30, 38), l=(85, 78, 74, 0), osc=A),
              op((0, 0), 86, r=(40, 30, 30, 36), l=(99, 94, 92, 0), osc=A, shape=0.5),
              op((1, 0), 54, vel=2, r=(36, 28, 30, 38), l=(85, 76, 72, 0), osc=A),
          ], feedback=0, fmMode="Exponential", drift=0.55, unison=2, uniDetune=10.0, uniSpread=80.0,
          lfoWave="Sine", lfoSpeed=20, lfoPmd=2, pms=2, keySync=False, lfoSync=False),

    # 35. 滑るベース: 変調が弾いたあとに少しふくらんでから落ち着く（「ムワッ」と歌う）。
    #     いつもグライドし、遅れてかすかなビブラート
    voice("Fretless Glide", "Bass", ["Soft", "Warm", "Mono"],
          "A round, singing analog bass that always slides between notes.",
          5, [
              op((1, 0), 99, vel=1, r=(90, 40, 30, 60), l=(99, 92, 90, 0), osc=A, shape=0.45, drive=0.2),
              op((1, 0), 70, vel=3, r=(70, 45, 30, 60), l=(70, 86, 76, 0), osc=A),
              op((1, 0), 80, vel=1, r=(90, 40, 30, 60), l=(99, 90, 88, 0), detune=3, osc=A, shape=0.3),
              op((2, 0), 52, vel=3, r=(66, 45, 30, 60), l=(60, 80, 70, 0), osc=A),
              op((0, 0), 74, r=(90, 40, 30, 60), l=(99, 94, 92, 0), osc=A, shape=0.6),
              OFF,
          ], feedback=0, drift=0.4, playMode="Legato", glideTime=0.12, glideMode="Always",
          lfoWave="Sine", lfoSpeed=32, lfoDelay=75, lfoPmd=3, pms=3, keySync=True, lfoSync=True),

    # 36. ブリキのマリンバ: アナログの短い胴に、デジタルの整数倍から外れた変調（3.41 倍）で少し不協和な金属。
    #     4 倍の鳴る側（1.41 倍で変調）がすぐ消える。リフ向きの短い音
    voice("Tin Marimba", "Mallet", ["Metallic", "Hard", "Punchy"],
          "A short, slightly dissonant metallic marimba for riffs.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 52, 40, 60), l=(99, 0, 0, 0), osc=A, rs=3),
              op((3, 41), 70, vel=4, r=(99, 64, 45, 60), l=(99, 0, 0, 0), osc=D, rs=3),
              op((4, 0), 80, vel=3, r=(99, 62, 45, 60), l=(99, 0, 0, 0), osc=D, rs=3),
              op((1, 41), 62, vel=5, r=(99, 70, 50, 60), l=(99, 0, 0, 0), osc=D, rs=3),
              op((2, 0), 70, vel=3, r=(99, 58, 42, 60), l=(99, 0, 0, 0), detune=3, osc=A, rs=3),
              op((5, 17), 50, vel=5, r=(99, 72, 50, 60), l=(99, 0, 0, 0), osc=D, rs=3),
          ], feedback=0, drift=0.25, keySync=True),

    # 37. ダブの打撃音: 整数倍から外れた 4 つの鳴る側（1・2.73・3.5・5.85 倍）で金属のかたまり、
    #     5 は 6（強いフィードバックでノイズ）で雑音。短いので、ディレイと合わせて使う
    voice("Dub Clank", "Percussion", ["Metallic", "Hard", "Punchy"],
          "A clanky hit of metal and noise. Made to be fed into a delay.",
          31, [
              op((1, 0), 99, vel=2, r=(99, 62, 50, 60), l=(99, 0, 0, 0), osc=A, drive=0.4),
              op((2, 73), 78, vel=3, r=(99, 58, 45, 58), l=(99, 0, 0, 0), osc=D),
              op((3, 50), 74, vel=4, r=(99, 60, 45, 58), l=(99, 0, 0, 0), osc=D),
              op((5, 17), 66, vel=5, r=(99, 66, 48, 58), l=(99, 0, 0, 0), osc=D),
              op((1, 0), 86, vel=4, r=(99, 74, 55, 65), l=(99, 0, 0, 0), osc=A),
              op((1, 0), 90, vel=4, r=(99, 72, 55, 65), l=(99, 0, 0, 0), osc=D),
          ], feedback=7, drift=0.25, keySync=True,
          peg_r1=80, peg_r2=99, peg_r3=99, peg_r4=99, peg_l1=50, peg_l2=50, peg_l3=50, peg_l4=54),

    # 38. 刻むベース: アナログの組を Exponential の FM と Drive でざらつかせ、変調はすぐ閉じる。
    #     0.5 倍の組で下を支え、6 はフィードバックで少し荒く。短く刻む
    voice("Wire Sequence", "Bass", ["Hard", "Fat", "Mono"],
          "A gritty, short analog sequencer bass. Tight and wiry.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 52, 35, 72), l=(99, 76, 70, 0), osc=A, drive=0.5),
              op((1, 0), 80, vel=4, r=(99, 62, 40, 72), l=(99, 46, 40, 0), osc=A),
              op((0, 0), 84, vel=1, r=(99, 50, 35, 72), l=(99, 86, 80, 0), osc=A, shape=0.3),
              op((1, 0), 60, vel=4, r=(99, 64, 40, 72), l=(99, 40, 34, 0), osc=A),
              op((1, 0), 74, vel=2, r=(99, 52, 35, 72), l=(99, 76, 70, 0), detune=5, osc=A),
              op((3, 0), 66, vel=4, r=(99, 70, 45, 72), l=(99, 30, 24, 0), osc=A),
          ], feedback=4, fmMode="Exponential", drift=0.35, playMode="Mono", glideTime=0.0, keySync=True),

    # 39. 冷たいブラスの短い和音: 6 の変調が一瞬で開いて閉じ、3 つのアナログの鳴る側をずらして厚く
    voice("Cold Stab", "Brass", ["Bright", "Hard", "Punchy"],
          "A cold analog brass stab. The tone snaps open and shut.",
          22, [
              op((0, 0), 80, r=(99, 50, 35, 60), l=(99, 86, 82, 0), osc=A),
              op((1, 0), 74, vel=3, r=(99, 58, 40, 60), l=(99, 56, 50, 0), osc=A),
              op((1, 0), 97, r=(99, 50, 35, 62), l=(99, 88, 84, 0), detune=-4, osc=A, shape=0.1),
              op((1, 0), 95, r=(99, 50, 35, 62), l=(99, 88, 84, 0), detune=0, osc=A, shape=0.1),
              op((1, 0), 95, r=(99, 50, 35, 62), l=(99, 88, 84, 0), detune=4, osc=A, shape=0.1),
              op((1, 0), 99, vel=3, r=(99, 58, 40, 60), l=(99, 66, 60, 0), osc=A),
          ], feedback=5, fmMode="Exponential", drift=0.4, unison=2, uniDetune=9.0, uniSpread=70.0, keySync=True,
          volume=-3.0),

    # 40. ガラスの地平: ゆっくり揺れるアナログの鳴る側に、デジタルの高い変調（5・9・14 倍）を薄く乗せてきらめかせる。
    #     ユニゾン 3 で広く、長く残る
    voice("Glass Horizon", "Pad", ["Bright", "Slow Attack", "Long Tail"],
          "Slowly drifting analog carriers with a thin layer of digital sparkle. Very wide.",
          5, [
              op((1, 0), 94, r=(36, 25, 28, 28), l=(99, 94, 92, 0), detune=-2, osc=A, shape=0.3),
              op((5, 0), 48, r=(30, 20, 28, 30), l=(80, 86, 80, 0), osc=D, ams=2),
              op((1, 0), 88, r=(38, 25, 28, 28), l=(99, 94, 92, 0), detune=2, osc=A, shape=0.3),
              op((9, 0), 40, r=(28, 20, 28, 30), l=(75, 84, 78, 0), osc=D, ams=2),
              op((2, 0), 80, r=(40, 25, 28, 28), l=(99, 92, 90, 0), osc=A, shape=0.2),
              op((14, 0), 36, r=(26, 20, 28, 30), l=(70, 82, 76, 0), osc=D, ams=3),
          ], feedback=0, drift=0.55, unison=3, uniDetune=10.0, uniSpread=100.0,
          lfoWave="Triangle", lfoSpeed=16, lfoAmd=30, lfoPmd=0, pms=0, keySync=False, lfoSync=False),
]

VOICES = VOICES + ROUND5 + ROUND6

# 6 回目の改良
ROUND7 = [
    # ユニゾン 4
    variant("Fretless Glide", "Fretless Glide 2", tags=["Soft", "Warm", "Mono", "Unison"],
            unison=4, uniDetune=8.0, uniSpread=40.0),
]

# 8 回目: 64 音色に向けた 34 個の候補（少ないカテゴリーとデジタルを多めに、ざらついた音・lo-fi も）
X = "Exponential"
ROUND8 = [
    # --- Pad ---
    voice("Monsoon Pad", "Pad", ["Dark", "Slow Attack", "Evolving"],
          "A heavy, humid pad that slowly heaves. Analog body, digital undertow.",
          5, [
              op((1, 0), 94, r=(32, 25, 28, 30), l=(99, 94, 92, 0), detune=-3, osc=A, shape=0.3),
              op((1, 0), 64, r=(26, 22, 28, 32), l=(70, 84, 78, 0), osc=D, ams=2),
              op((1, 0), 88, r=(34, 25, 28, 30), l=(99, 94, 92, 0), detune=3, osc=A, shape=0.3),
              op((2, 0), 56, r=(24, 22, 28, 32), l=(65, 80, 74, 0), osc=D, ams=3),
              op((0, 0), 86, r=(30, 25, 28, 30), l=(99, 94, 92, 0), osc=A, shape=0.5),
              op((1, 0), 50, r=(24, 22, 28, 32), l=(70, 80, 74, 0), osc=A, ams=2),
          ], feedback=0, fmMode=X, drift=0.6, unison=2, uniDetune=10.0, uniSpread=90.0,
          lfoWave="Triangle", lfoSpeed=12, lfoAmd=40, lfoPmd=0, pms=0, keySync=False, lfoSync=False),
    voice("Ice Sheet", "Pad", ["Bright", "Thin", "Slow Attack"],
          "A cold, clear digital pad that sits high and wide.",
          5, [
              op((2, 0), 92, r=(44, 28, 28, 32), l=(99, 94, 92, 0), detune=-2, osc=D),
              op((7, 0), 46, r=(40, 25, 28, 34), l=(80, 86, 80, 0), osc=D),
              op((1, 0), 90, r=(42, 28, 28, 32), l=(99, 94, 92, 0), detune=2, osc=D),
              op((5, 0), 44, r=(38, 25, 28, 34), l=(80, 84, 80, 0), osc=D),
              op((4, 0), 70, r=(46, 28, 28, 32), l=(99, 92, 90, 0), osc=D),
              op((3, 0), 40, r=(38, 25, 28, 34), l=(75, 80, 76, 0), osc=D),
          ], feedback=0, drift=0.0, unison=2, uniDetune=7.0, uniSpread=100.0,
          lfoWave="Sine", lfoSpeed=24, lfoPmd=2, pms=2, keySync=False, lfoSync=False),
    voice("Ember Pad", "Pad", ["Warm", "Dark", "Fat"],
          "A low, glowing analog pad with a little drive.",
          5, [
              op((1, 0), 96, r=(40, 28, 30, 34), l=(99, 94, 92, 0), detune=-2, osc=A, shape=0.4, drive=0.4),
              op((1, 0), 62, vel=2, r=(34, 26, 30, 36), l=(85, 78, 74, 0), osc=A),
              op((0, 0), 90, r=(40, 28, 30, 34), l=(99, 94, 92, 0), osc=A, shape=0.5),
              op((1, 0), 50, vel=2, r=(34, 26, 30, 36), l=(80, 74, 70, 0), osc=A),
              op((1, 0), 84, r=(42, 28, 30, 34), l=(99, 94, 92, 0), detune=3, osc=A, shape=0.3),
              op((2, 0), 44, vel=2, r=(34, 26, 30, 36), l=(80, 72, 68, 0), osc=A),
          ], feedback=0, drift=0.5, unison=2, uniDetune=8.0, uniSpread=70.0, keySync=False),
    voice("Distant Voices", "Pad", ["Soft", "Slow Attack", "Long Tail"],
          "Voices far away: analog vowel bands under soft digital breath.",
          5, [
              op((1, 0), 94, r=(34, 28, 28, 26), l=(99, 92, 90, 0), osc=A, shape=0.2),
              op((1, 0), 56, r=(30, 26, 28, 28), l=(85, 80, 76, 0), osc=D),
              op((3, 0), 78, r=(36, 28, 28, 26), l=(99, 90, 86, 0), detune=3, osc=A),
              op((1, 0), 50, r=(30, 26, 28, 28), l=(85, 78, 74, 0), osc=D),
              op((5, 0), 62, r=(38, 28, 28, 26), l=(99, 88, 84, 0), detune=-3, osc=A),
              op((1, 0), 46, r=(30, 26, 28, 28), l=(85, 78, 74, 0), osc=D),
          ], feedback=6, fmMode=X, drift=0.5, unison=2, uniDetune=9.0, uniSpread=90.0,
          lfoWave="Sine", lfoSpeed=26, lfoDelay=60, lfoPmd=4, pms=3, keySync=False, lfoSync=False),
    voice("Night Swell", "Pad", ["Warm", "Slow Attack", "Evolving"],
          "A slow analog swell that opens and closes like an 80s film score.",
          5, [
              op((1, 0), 95, r=(30, 25, 28, 34), l=(99, 94, 92, 0), detune=-3, osc=A),
              op((1, 0), 82, r=(22, 22, 28, 34), l=(99, 70, 60, 0), osc=A),
              op((1, 0), 90, r=(31, 25, 28, 34), l=(99, 94, 92, 0), detune=3, osc=A),
              op((1, 0), 80, r=(22, 22, 28, 34), l=(99, 70, 60, 0), osc=A),
              op((2, 0), 80, r=(32, 25, 28, 34), l=(99, 92, 90, 0), osc=A),
              op((1, 0), 72, r=(22, 22, 28, 34), l=(99, 66, 56, 0), osc=A),
          ], feedback=0, drift=0.45, unison=2, uniDetune=10.0, uniSpread=90.0,
          lfoWave="Sine", lfoSpeed=30, lfoDelay=70, lfoPmd=3, pms=3, keySync=False, lfoSync=False),

    # --- Keys / E.Piano ---
    voice("Toy Box", "Keys", ["Bright", "Metallic", "Thin"],
          "A small digital toy piano with a tinny, out-of-tune ring.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 46, 34, 55), l=(99, 0, 0, 0), osc=D, rs=4),
              op((3, 50), 62, vel=4, r=(99, 66, 45, 60), l=(99, 0, 0, 0), osc=D, rs=4),
              op((4, 20), 74, vel=3, r=(99, 58, 40, 58), l=(99, 0, 0, 0), osc=D, rs=4),
              op((1, 0), 40, vel=4, r=(99, 70, 45, 60), l=(99, 0, 0, 0), osc=D, rs=4),
              op((2, 2), 66, vel=2, r=(99, 50, 36, 55), l=(99, 0, 0, 0), osc=D, rs=4),
              OFF,
          ], feedback=0, drift=0.0, transpose=12, keySync=True),
    voice("Snap Clav", "Keys", ["Hard", "Bright", "Punchy"],
          "A snappy analog clavinet-like key for funky parts.",
          5, [
              op((1, 0), 97, vel=2, r=(99, 50, 35, 85), l=(99, 70, 0, 0), osc=A, drive=0.3, rs=3),
              op((1, 0), 88, vel=4, r=(99, 60, 40, 85), l=(99, 50, 0, 0), osc=A, rs=3),
              op((2, 0), 84, vel=2, r=(99, 52, 36, 85), l=(99, 66, 0, 0), detune=2, osc=A, rs=3),
              op((3, 0), 78, vel=4, r=(99, 64, 40, 85), l=(99, 40, 0, 0), osc=A, rs=3),
              OFF, OFF,
          ], feedback=0, drift=0.25, keySync=True),
    voice("Satin Tine", "E.Piano", ["Soft", "Bright", "Unison"],
          "A smooth 80s ballad electric piano, widened with unison.",
          5, [
              op((1, 0), 94, vel=2, r=(96, 32, 24, 55), l=(99, 80, 0, 0), osc=D, rs=3),
              op((1, 0), 66, vel=4, r=(95, 42, 30, 60), l=(99, 56, 0, 0), osc=D, rs=3),
              op((1, 0), 84, vel=3, r=(98, 44, 30, 55), l=(99, 60, 0, 0), detune=2, osc=D, rs=3,
                 bp=60, rd=30, rc="-EXP"),
              op((14, 0), 70, vel=6, r=(99, 60, 42, 60), l=(99, 0, 0, 0), osc=D, rs=4),
              op((1, 0), 76, vel=3, r=(98, 38, 26, 55), l=(99, 66, 0, 0), detune=-2, osc=D, rs=3),
              op((1, 0), 52, vel=5, r=(95, 46, 30, 60), l=(99, 44, 0, 0), osc=D, rs=3),
          ], feedback=0, drift=0.0, unison=2, uniDetune=7.0, uniSpread=70.0, keySync=False),

    # --- Bass ---
    voice("Sub Pulse", "Bass", ["Fat", "Soft", "Mono"],
          "A deep digital sine sub with a soft click on the attack.",
          5, [
              op((1, 0), 99, vel=1, r=(99, 40, 30, 70), l=(99, 94, 92, 0), osc=D),
              op((1, 0), 40, vel=4, r=(99, 72, 40, 70), l=(99, 20, 10, 0), osc=D),
              op((2, 0), 52, vel=2, r=(99, 50, 35, 70), l=(99, 70, 60, 0), osc=D),
              OFF, OFF, OFF,
          ], feedback=0, drift=0.0, playMode="Mono", glideTime=0.0, keySync=True),
    voice("Rubber Bass", "Bass", ["Fat", "Punchy", "Mono"],
          "A bouncy synth bass: analog body, digital snap, a tiny pitch dip.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 50, 35, 72), l=(99, 86, 82, 0), osc=A, shape=0.3, drive=0.3),
              op((1, 0), 86, vel=4, r=(99, 58, 40, 72), l=(99, 44, 38, 0), osc=D),
              op((0, 0), 86, vel=1, r=(99, 50, 35, 72), l=(99, 90, 88, 0), osc=A, shape=0.4),
              op((1, 0), 62, vel=4, r=(99, 62, 40, 72), l=(99, 36, 30, 0), osc=D),
              OFF, OFF,
          ], feedback=0, drift=0.3, playMode="Mono", glideTime=0.0, keySync=True,
          peg_r1=82, peg_r2=99, peg_r3=99, peg_r4=99, peg_l1=50, peg_l2=50, peg_l3=50, peg_l4=52),
    voice("Stepper Bass", "Bass", ["Warm", "Evolving", "Mono"],
          "A round, squelchy analog bass for step sequences.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 48, 35, 74), l=(99, 80, 74, 0), osc=A, shape=0.2, drive=0.25),
              op((1, 0), 84, vel=4, r=(99, 56, 40, 74), l=(99, 52, 46, 0), osc=A),
              op((1, 0), 82, vel=2, r=(99, 48, 35, 74), l=(99, 80, 74, 0), detune=4, osc=A),
              op((2, 0), 70, vel=4, r=(99, 60, 40, 74), l=(99, 40, 34, 0), osc=A),
              op((0, 0), 78, r=(99, 48, 35, 74), l=(99, 88, 86, 0), osc=A, shape=0.5),
              op((1, 0), 50, vel=4, r=(99, 60, 40, 74), l=(99, 40, 34, 0), osc=A),
          ], feedback=3, fmMode=X, drift=0.35, playMode="Mono", glideTime=0.0, keySync=True),

    # --- Lead ---
    voice("Razor Lead", "Lead", ["Bright", "Hard", "Mono"],
          "A sharp lead whose upper harmonics sweep down after each note.",
          5, [
              op((1, 0), 97, vel=1, r=(99, 50, 30, 62), l=(99, 94, 92, 0), osc=A, drive=0.3),
              op((3, 0), 88, vel=3, r=(99, 52, 32, 62), l=(99, 74, 70, 0), osc=D),
              op((1, 0), 88, vel=1, r=(99, 50, 30, 62), l=(99, 94, 92, 0), detune=-4, osc=A),
              op((1, 0), 84, vel=3, r=(99, 50, 30, 62), l=(99, 86, 84, 0), osc=D),
              op((2, 0), 76, vel=1, r=(99, 50, 30, 62), l=(99, 92, 90, 0), detune=4, osc=A),
              op((5, 0), 74, vel=3, r=(99, 56, 34, 62), l=(99, 60, 56, 0), osc=D),
          ], feedback=4, fmMode=X, drift=0.35, playMode="Legato", glideTime=0.05, glideMode="Fingered",
          lfoWave="Sine", lfoSpeed=38, lfoDelay=60, lfoPmd=5, pms=4, keySync=True, lfoSync=True),
    voice("Whistle Lead", "Lead", ["Thin", "Soft", "Mono"],
          "A pure digital whistle with a breath of air and quick vibrato.",
          5, [
              op((1, 0), 99, vel=1, r=(80, 40, 30, 62), l=(99, 94, 92, 0), osc=D),
              op((1, 0), 24, vel=2, r=(80, 40, 30, 62), l=(99, 90, 86, 0), osc=D),
              OFF, OFF,
              op((2, 0), 50, vel=2, r=(85, 50, 30, 62), l=(99, 60, 50, 0), osc=D),
              op((1, 0), 66, vel=2, r=(85, 50, 30, 62), l=(99, 80, 76, 0), osc=D),
          ], feedback=7, drift=0.0, transpose=12, playMode="Legato", glideTime=0.05, glideMode="Fingered",
          lfoWave="Sine", lfoSpeed=44, lfoDelay=45, lfoPmd=6, pms=4, keySync=True, lfoSync=True),
    voice("Mono Saw", "Lead", ["Fat", "Bright", "Mono"],
          "A fat analog saw lead with portamento, in the classic polysynth style.",
          5, [
              op((1, 0), 96, vel=1, r=(99, 50, 30, 60), l=(99, 94, 92, 0), osc=A, drive=0.3),
              op((1, 0), 88, vel=2, r=(99, 50, 30, 60), l=(99, 90, 88, 0), osc=A),
              op((1, 0), 92, vel=1, r=(99, 50, 30, 60), l=(99, 94, 92, 0), detune=-5, osc=A),
              op((1, 0), 86, vel=2, r=(99, 50, 30, 60), l=(99, 90, 88, 0), osc=A),
              op((1, 0), 90, vel=1, r=(99, 50, 30, 60), l=(99, 94, 92, 0), detune=5, osc=A),
              op((1, 0), 84, vel=2, r=(99, 50, 30, 60), l=(99, 90, 88, 0), osc=A),
          ], feedback=0, drift=0.45, unison=2, uniDetune=9.0, uniSpread=40.0,
          playMode="Legato", glideTime=0.12, glideMode="Always",
          lfoWave="Sine", lfoSpeed=36, lfoDelay=70, lfoPmd=4, pms=3, keySync=True, lfoSync=True),

    # --- Brass ---
    voice("Fanfare", "Brass", ["Bright", "Hard", "Punchy"],
          "A bright 80s digital brass that blares open on every note.",
          22, [
              op((2, 0), 76, r=(90, 45, 30, 58), l=(99, 92, 90, 0), osc=D),
              op((1, 0), 66, vel=3, r=(88, 45, 30, 58), l=(99, 80, 76, 0), osc=D),
              op((1, 0), 99, r=(88, 45, 30, 60), l=(99, 94, 92, 0), detune=-2, osc=D),
              op((1, 0), 96, r=(88, 45, 30, 60), l=(99, 94, 92, 0), detune=0, osc=D),
              op((1, 0), 96, r=(88, 45, 30, 60), l=(99, 94, 92, 0), detune=2, osc=D),
              op((1, 0), 94, vel=4, r=(84, 48, 30, 58), l=(99, 84, 80, 0), osc=D),
          ], feedback=5, drift=0.0,
          peg_r1=86, peg_r2=99, peg_r3=99, peg_r4=70, peg_l1=50, peg_l2=50, peg_l3=50, peg_l4=48,
          lfoWave="Sine", lfoSpeed=34, lfoDelay=60, lfoPmd=3, pms=3, keySync=True, lfoSync=False),
    voice("Rough Brass", "Brass", ["Fat", "Hard", "Unison"],
          "Gritty driven analog carriers with a hard digital modulator.",
          22, [
              op((0, 0), 84, r=(72, 40, 30, 55), l=(99, 92, 90, 0), osc=A, drive=0.5),
              op((1, 0), 70, vel=3, r=(62, 40, 30, 55), l=(90, 78, 74, 0), osc=D),
              op((1, 0), 97, r=(72, 40, 30, 58), l=(99, 94, 92, 0), detune=-4, osc=A, drive=0.5),
              op((1, 0), 95, r=(72, 40, 30, 58), l=(99, 94, 92, 0), detune=0, osc=A, drive=0.5),
              op((1, 0), 95, r=(72, 40, 30, 58), l=(99, 94, 92, 0), detune=4, osc=A, drive=0.5),
              op((1, 0), 92, vel=4, r=(60, 38, 30, 55), l=(97, 86, 82, 0), osc=D),
          ], feedback=7, fmMode=X, drift=0.4, unison=2, uniDetune=10.0, uniSpread=60.0, keySync=False),
    voice("Worn Brass", "Brass", ["Warm", "Soft", "Evolving"],
          "A lo-fi, tired analog brass: muffled, wobbling like an old tape.",
          22, [
              op((0, 0), 82, r=(62, 40, 30, 52), l=(99, 92, 90, 0), osc=A, shape=0.3),
              op((1, 0), 48, vel=2, r=(55, 40, 30, 52), l=(85, 72, 68, 0), osc=A),
              op((1, 0), 97, r=(62, 40, 30, 54), l=(99, 94, 92, 0), detune=-3, osc=A, shape=0.3, drive=0.3),
              op((1, 0), 95, r=(62, 40, 30, 54), l=(99, 94, 92, 0), detune=0, osc=A, shape=0.3),
              op((1, 0), 95, r=(62, 40, 30, 54), l=(99, 94, 92, 0), detune=3, osc=A, shape=0.3),
              op((1, 0), 72, vel=3, r=(52, 38, 30, 52), l=(88, 74, 70, 0), osc=A),
          ], feedback=3, drift=0.85, unison=2, uniDetune=12.0, uniSpread=50.0,
          lfoWave="Triangle", lfoSpeed=10, lfoPmd=7, pms=3, keySync=False, lfoSync=False),

    # --- Strings ---
    voice("Pizzicato", "Strings", ["Thin", "Punchy"],
          "Short digital plucked strings.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 52, 38, 62), l=(99, 0, 0, 0), osc=D, rs=3),
              op((1, 0), 76, vel=4, r=(99, 62, 42, 62), l=(99, 0, 0, 0), osc=D, rs=3),
              op((2, 0), 80, vel=2, r=(99, 56, 40, 62), l=(99, 0, 0, 0), detune=2, osc=D, rs=3),
              op((1, 0), 64, vel=4, r=(99, 66, 44, 62), l=(99, 0, 0, 0), osc=D, rs=3),
              op((1, 0), 84, vel=2, r=(99, 54, 38, 62), l=(99, 0, 0, 0), detune=-2, osc=D, rs=3),
              op((3, 0), 52, vel=5, r=(99, 72, 48, 62), l=(99, 0, 0, 0), osc=D, rs=3),
          ], feedback=0, drift=0.0, keySync=True),
    voice("Velour Strings", "Strings", ["Warm", "Soft", "Unison"],
          "A string-machine style analog ensemble with a lush chorus wobble.",
          5, [
              op((1, 0), 94, r=(62, 30, 30, 44), l=(99, 94, 92, 0), detune=-3, osc=A),
              op((1, 0), 74, r=(62, 30, 30, 44), l=(92, 90, 88, 0), osc=A),
              op((1, 0), 92, r=(62, 30, 30, 44), l=(99, 94, 92, 0), detune=3, osc=A),
              op((1, 0), 72, r=(62, 30, 30, 44), l=(92, 90, 88, 0), osc=A),
              op((2, 0), 84, r=(62, 30, 30, 44), l=(99, 94, 92, 0), osc=A),
              op((1, 0), 66, r=(62, 30, 30, 44), l=(92, 90, 88, 0), osc=A),
          ], feedback=0, drift=0.5, unison=3, uniDetune=14.0, uniSpread=100.0,
          lfoWave="Triangle", lfoSpeed=55, lfoPmd=4, pms=3, keySync=False, lfoSync=False),
    voice("Grit Strings", "Strings", ["Fat", "Hard", "Unison"],
          "Driven, gritty analog strings with a rough edge.",
          5, [
              op((1, 0), 94, r=(50, 30, 30, 42), l=(99, 94, 92, 0), detune=-3, osc=A, drive=0.55),
              op((1, 0), 86, vel=2, r=(55, 30, 30, 45), l=(99, 94, 90, 0), osc=A),
              op((1, 0), 92, r=(50, 30, 30, 42), l=(99, 94, 92, 0), detune=3, osc=A, drive=0.55),
              op((1, 0), 84, vel=2, r=(55, 30, 30, 45), l=(99, 94, 90, 0), osc=A),
              op((2, 0), 82, r=(50, 30, 30, 42), l=(99, 94, 92, 0), osc=A, drive=0.4),
              op((1, 0), 80, vel=2, r=(55, 30, 30, 45), l=(99, 94, 90, 0), osc=A),
          ], feedback=6, fmMode=X, drift=0.45, unison=2, uniDetune=12.0, uniSpread=90.0,
          lfoWave="Sine", lfoSpeed=32, lfoDelay=70, lfoPmd=4, pms=3, keySync=False, lfoSync=False),
    voice("Tape Strings", "Strings", ["Warm", "Soft", "Evolving"],
          "Lo-fi strings off an old tape: muffled, wobbling, with a little hiss.",
          5, [
              op((1, 0), 96, r=(46, 30, 30, 42), l=(99, 94, 92, 0), detune=-3, osc=A, shape=0.3),
              op((1, 0), 66, vel=2, r=(50, 30, 30, 45), l=(92, 88, 84, 0), osc=A),
              op((1, 0), 92, r=(46, 30, 30, 42), l=(99, 94, 92, 0), detune=3, osc=A, shape=0.3),
              op((1, 0), 64, vel=2, r=(50, 30, 30, 45), l=(92, 88, 84, 0), osc=A),
              op((1, 0), 54, r=(46, 30, 30, 42), l=(99, 94, 92, 0), osc=A),
              op((1, 0), 84, r=(46, 30, 30, 42), l=(99, 94, 92, 0), osc=A),
          ], feedback=7, drift=0.9, unison=2, uniDetune=10.0, uniSpread=70.0,
          lfoWave="Triangle", lfoSpeed=9, lfoPmd=7, pms=3, keySync=False, lfoSync=False),

    # --- Woodwind ---
    voice("Ebony Reed", "Woodwind", ["Warm", "Soft"],
          "A woody digital clarinet-like reed: hollow low notes, delayed vibrato.",
          5, [
              op((1, 0), 99, vel=1, r=(78, 40, 30, 62), l=(99, 92, 90, 0), osc=D),
              op((2, 0), 80, vel=3, r=(74, 40, 30, 62), l=(95, 86, 84, 0), osc=D),
              op((3, 0), 66, vel=2, r=(78, 40, 30, 62), l=(99, 88, 86, 0), osc=D),
              op((2, 0), 60, vel=3, r=(74, 40, 30, 62), l=(95, 84, 82, 0), osc=D),
              OFF, OFF,
          ], feedback=0, drift=0.0,
          lfoWave="Sine", lfoSpeed=36, lfoDelay=65, lfoPmd=4, pms=3, keySync=True, lfoSync=True),
    voice("Bamboo Flute", "Woodwind", ["Soft", "Thin", "Evolving"],
          "A breathy bamboo flute: analog tone, digital air, a small scoop up.",
          5, [
              op((1, 0), 99, vel=1, r=(72, 40, 30, 60), l=(99, 94, 92, 0), osc=A),
              op((1, 0), 38, vel=3, r=(68, 40, 30, 60), l=(85, 70, 66, 0), osc=A),
              op((2, 0), 52, vel=1, r=(72, 40, 30, 60), l=(99, 88, 84, 0), osc=A),
              OFF,
              op((2, 0), 62, vel=3, r=(99, 50, 35, 60), l=(99, 64, 58, 0), osc=D),
              op((1, 0), 84, vel=2, r=(99, 50, 35, 60), l=(99, 86, 82, 0), osc=D),
          ], feedback=7, drift=0.35,
          peg_r1=70, peg_r2=99, peg_r3=99, peg_r4=99, peg_l1=50, peg_l2=50, peg_l3=50, peg_l4=48,
          lfoWave="Sine", lfoSpeed=34, lfoDelay=55, lfoPmd=5, pms=3, keySync=False, lfoSync=True),

    # --- Organ / Bell / Mallet ---
    voice("Chapel Organ", "Organ", ["Bright", "Long Tail"],
          "A digital pipe-organ style stack with slow pipe speech and a long room tail.",
          32, [
              op((0, 0), 86, r=(78, 99, 99, 50), l=(99, 99, 99, 0), osc=D),
              op((1, 0), 96, r=(80, 99, 99, 50), l=(99, 99, 99, 0), osc=D),
              op((2, 0), 86, r=(82, 99, 99, 50), l=(99, 99, 99, 0), osc=D),
              op((3, 0), 70, r=(84, 99, 99, 50), l=(99, 99, 99, 0), osc=D),
              op((4, 0), 76, r=(84, 99, 99, 50), l=(99, 99, 99, 0), osc=D),
              op((8, 0), 64, r=(86, 99, 99, 50), l=(99, 99, 99, 0), osc=D),
          ], feedback=0, drift=0.0, keySync=False),
    voice("Music Box", "Bell", ["Bright", "Thin", "Metallic"],
          "A tiny digital music box comb: clear tines with a quick metallic edge.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 42, 30, 45), l=(99, 0, 0, 0), osc=D, rs=3),
              op((5, 0), 56, vel=4, r=(99, 66, 45, 55), l=(99, 0, 0, 0), osc=D, rs=3),
              op((2, 76), 70, vel=3, r=(99, 56, 40, 50), l=(99, 0, 0, 0), osc=D, rs=3),
              op((1, 0), 40, vel=4, r=(99, 70, 45, 55), l=(99, 0, 0, 0), osc=D, rs=3),
              OFF, OFF,
          ], feedback=0, drift=0.0, transpose=12, keySync=True),
    voice("Gamelan", "Mallet", ["Metallic", "Long Tail", "Evolving"],
          "Gamelan-like metal keys: inharmonic partials that beat against each other.",
          5, [
              op((1, 0), 97, vel=2, r=(99, 40, 30, 45), l=(99, 0, 0, 0), osc=A, rs=2),
              op((2, 41), 56, vel=4, r=(99, 58, 40, 50), l=(99, 0, 0, 0), osc=D, rs=2),
              op((2, 40), 80, vel=3, r=(99, 44, 32, 45), l=(99, 0, 0, 0), detune=3, osc=D, rs=2),
              op((1, 0), 40, vel=4, r=(99, 62, 42, 50), l=(99, 0, 0, 0), osc=D, rs=2),
              op((3, 92), 66, vel=3, r=(99, 50, 36, 45), l=(99, 0, 0, 0), detune=-3, osc=D, rs=2),
              OFF,
          ], feedback=0, drift=0.3, keySync=True),

    # --- Pluck ---
    voice("Koto Pluck", "Pluck", ["Bright", "Hard", "Punchy"],
          "A koto-like digital pluck: a bright snap that turns nasal.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 44, 32, 58), l=(99, 50, 0, 0), osc=D, rs=3),
              op((1, 0), 86, vel=4, r=(99, 56, 38, 60), l=(99, 56, 0, 0), osc=D, rs=3),
              op((3, 0), 76, vel=2, r=(99, 50, 36, 58), l=(99, 40, 0, 0), osc=D, rs=3),
              op((1, 0), 72, vel=4, r=(99, 62, 40, 60), l=(99, 30, 0, 0), osc=D, rs=3),
              op((2, 0), 66, vel=3, r=(99, 70, 45, 60), l=(99, 0, 0, 0), osc=D, rs=3),
              op((5, 0), 60, vel=5, r=(99, 76, 50, 60), l=(99, 0, 0, 0), osc=D, rs=3),
          ], feedback=0, drift=0.0, keySync=True,
          peg_r1=90, peg_r2=99, peg_r3=99, peg_r4=99, peg_l1=50, peg_l2=50, peg_l3=50, peg_l4=52),
    voice("Glass Harp", "Pluck", ["Bright", "Soft", "Long Tail"],
          "A clear digital harp that rings softly.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 36, 28, 45), l=(99, 0, 0, 0), osc=D, rs=3),
              op((2, 0), 52, vel=4, r=(99, 56, 38, 50), l=(99, 0, 0, 0), osc=D, rs=3),
              op((1, 0), 80, vel=2, r=(99, 38, 28, 45), l=(99, 0, 0, 0), detune=2, osc=D, rs=3),
              op((1, 0), 56, vel=4, r=(99, 58, 40, 50), l=(99, 0, 0, 0), osc=D, rs=3),
              op((2, 0), 72, vel=2, r=(99, 42, 30, 45), l=(99, 0, 0, 0), osc=D, rs=3),
              op((3, 0), 44, vel=5, r=(99, 64, 42, 50), l=(99, 0, 0, 0), osc=D, rs=3),
          ], feedback=0, drift=0.0, keySync=True),
    voice("Pluck Sequence", "Pluck", ["Hard", "Bright", "Punchy"],
          "A short analog pluck made for sequenced patterns.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 60, 40, 72), l=(99, 0, 0, 0), osc=A, drive=0.3, rs=2),
              op((1, 0), 88, vel=4, r=(99, 66, 44, 72), l=(99, 0, 0, 0), osc=A, rs=2),
              op((1, 0), 88, vel=2, r=(99, 60, 40, 72), l=(99, 0, 0, 0), detune=4, osc=A, rs=2),
              op((2, 0), 80, vel=4, r=(99, 68, 44, 72), l=(99, 0, 0, 0), osc=A, rs=2),
              OFF, OFF,
          ], feedback=0, fmMode=X, drift=0.3, keySync=True),
    voice("Steel String", "Pluck", ["Bright", "Metallic", "Long Tail"],
          "Acoustic-guitar-like steel strings: analog body, digital pick and shimmer.",
          5, [
              op((1, 0), 99, vel=2, r=(99, 36, 28, 55), l=(99, 0, 0, 0), osc=A, rs=3),
              op((1, 0), 78, vel=4, r=(99, 52, 36, 58), l=(99, 30, 0, 0), osc=D, rs=3),
              op((2, 0), 84, vel=2, r=(99, 40, 30, 55), l=(99, 0, 0, 0), detune=3, osc=A, rs=3),
              op((3, 0), 66, vel=4, r=(99, 56, 38, 58), l=(99, 20, 0, 0), osc=D, rs=3),
              op((1, 0), 66, vel=4, r=(99, 82, 55, 65), l=(99, 0, 0, 0), osc=D),
              op((1, 0), 80, vel=4, r=(99, 82, 55, 65), l=(99, 0, 0, 0), osc=D),
          ], feedback=7, drift=0.25, keySync=True),

    # --- FX / Other ---
    voice("Night Wind", "FX", ["Soft", "Evolving", "Slow Attack"],
          "Analog noise that rises and falls in gusts.",
          5, [
              OFF, OFF, OFF, OFF,
              op((2, 0), 97, r=(30, 30, 30, 30), l=(99, 94, 92, 0), osc=A, ams=3),
              op((1, 0), 99, r=(30, 30, 30, 30), l=(99, 94, 92, 0), osc=A),
          ], feedback=7, drift=0.7,
          lfoWave="Triangle", lfoSpeed=10, lfoAmd=60, lfoPmd=0, pms=0, keySync=False, lfoSync=False),
    voice("Radio Tuning", "FX", ["Evolving", "Metallic"],
          "A shortwave radio being tuned: random pitch jumps and bursts of static.",
          5, [
              op((1, 0), 92, r=(99, 40, 30, 50), l=(99, 94, 92, 0), osc=D),
              op((1, 41), 72, r=(99, 40, 30, 50), l=(99, 90, 88, 0), osc=D),
              OFF, OFF,
              op((1, 0), 84, r=(99, 40, 30, 50), l=(99, 94, 92, 0), osc=A, ams=3),
              op((1, 0), 96, r=(99, 40, 30, 50), l=(99, 94, 92, 0), osc=D),
          ], feedback=7, drift=0.5,
          lfoWave="S&H", lfoSpeed=55, lfoAmd=50, lfoPmd=40, pms=6, keySync=False, lfoSync=False),
    voice("Falling Star", "FX", ["Bright", "Metallic", "Long Tail"],
          "A bright digital bell tone that falls in pitch as it fades.",
          5, [
              op((1, 0), 97, vel=2, r=(99, 30, 24, 36), l=(99, 0, 0, 0), osc=D),
              op((3, 50), 64, vel=4, r=(99, 44, 30, 40), l=(99, 0, 0, 0), osc=D),
              op((2, 0), 80, vel=2, r=(99, 32, 26, 36), l=(99, 0, 0, 0), detune=3, osc=D),
              op((5, 0), 50, vel=4, r=(99, 46, 30, 40), l=(99, 0, 0, 0), osc=D),
              OFF, OFF,
          ], feedback=0, drift=0.0, keySync=True,
          peg_r1=36, peg_r2=99, peg_r3=99, peg_r4=99, peg_l1=34, peg_l2=34, peg_l3=34, peg_l4=62),
    voice("Robot Voice", "Other", ["Metallic", "Hard", "Thin"],
          "A vocoder-style robot voice: a buzzy analog source through digital vowel bands.",
          5, [
              op((1, 0), 92, vel=1, r=(90, 40, 30, 60), l=(99, 94, 92, 0), osc=A, drive=0.3),
              op((1, 0), 90, vel=2, r=(90, 40, 30, 60), l=(99, 94, 92, 0), osc=A),
              op((3, 0), 82, vel=1, r=(90, 40, 30, 60), l=(99, 92, 90, 0), osc=D),
              op((1, 0), 70, vel=2, r=(90, 40, 30, 60), l=(99, 90, 88, 0), osc=D),
              op((6, 0), 70, vel=1, r=(90, 40, 30, 60), l=(99, 90, 88, 0), osc=D),
              op((1, 0), 64, vel=2, r=(90, 40, 30, 60), l=(99, 88, 86, 0), osc=D),
          ], feedback=0, drift=0.2,
          lfoWave="Square", lfoSpeed=60, lfoAmd=0, lfoPmd=1, pms=2, keySync=True, lfoSync=True),
]

# 試し弾きのあとの調整（params のキー → 値）。volume は音色ごとの音量（dB）
ROUND8_TWEAKS = {
    "Fanfare": dict(op6_level=84, op2_level=56, feedback=4, volume=-2.0),  # 出だしが荒すぎた
    "Night Wind": dict(op5_level=99, volume=6.0),                          # ノイズが小さすぎた
    "Night Swell": dict(volume=4.0),
    "Radio Tuning": dict(volume=4.0),
    "Robot Voice": dict(volume=3.0),
    "Chapel Organ": dict(volume=3.0),
    "Glass Harp": dict(op2_level=64, op4_level=64),                        # 暗すぎた
    "Pluck Sequence": dict(op1_r2=54, op3_r2=54),                          # 短すぎた
}
for v in ROUND8:
    v["params"].update(ROUND8_TWEAKS.get(v["name"], {}))

VOICES = VOICES + ROUND7 + ROUND8


def six(base, **changes):
    """オフにしていたオペレーターを全部使う版。名前は空いている一番小さい番号"""
    stem = base.rsplit(" ", 1)[0] if base[-1].isdigit() else base
    n = 2
    while any(v["name"] == "%s %d" % (stem, n) for v in VOICES):
        n += 1
    return variant(base, "%s %d" % (stem, n), **changes)


# 6 つのオペレーターを全部使う版（2026-11-24）。アルゴリズム 5 = 2>1・4>3・6>5、6 は自己フィードバック
ROUND9 = [
    # 3 は 2 倍の鳴る側だけだった → 4（1 倍）で軽く変調し、息の揺れと奇数倍音を足す
    six("Bamboo Flute", op3_level=72, **op_params(4, op((1, 0), 68, vel=3, r=(68, 40, 30, 60), l=(88, 72, 66, 0), osc=A))),
    # 4（1 倍）で 3 を変調し、吹き始めを少し明るく
    six("Breath Lead 2", op3_level=80, **op_params(4, op((1, 0), 70, vel=3, r=(70, 45, 30, 60), l=(90, 70, 64, 0), osc=A))),
    # 5・6 でアナログの息のノイズ（6 の自己フィードバック）。吹き始めに少し強く
    six("Ebony Reed", feedback=6,
        **op_params(5, op((1, 0), 82, vel=3, r=(80, 50, 30, 62), l=(99, 70, 66, 0), osc=A)),
        **op_params(6, op((1, 0), 92, r=(80, 50, 30, 62), l=(99, 90, 88, 0), osc=A))),
    # 5・6 で整数倍から外れたきらめき（4 倍を 1.41 倍で）。音程の下降は同じ
    six("Falling Star",
        **op_params(5, op((4, 0), 84, vel=3, r=(99, 34, 26, 38), l=(99, 0, 0, 0), detune=-3, osc=D)),
        **op_params(6, op((1, 41), 74, vel=4, r=(99, 48, 32, 40), l=(99, 0, 0, 0), osc=D))),
    # 6（0.5 倍）で下の 0.5 倍を変調し、低音にうなりと芯
    six("Fretless Glide 2", **op_params(6, op((0, 0), 72, vel=3, r=(80, 45, 30, 60), l=(80, 62, 56, 0), osc=A))),
    # 6（1 倍）で 3.92 倍の鳴る側を変調。打った瞬間の金属音を増やす
    six("Gamelan", op5_level=78, **op_params(6, op((1, 0), 74, vel=4, r=(99, 60, 40, 50), l=(99, 0, 0, 0), osc=D, rs=2))),
    # 6（3.5 倍）で 5 を変調し、3 つ目の組にも鐘の響き
    six("Hand Bells", **op_params(6, op((3, 50), 74, vel=5, r=(99, 48, 30, 45), l=(99, 0, 0, 0), osc=A, rs=2))),
    # 5・6: アナログの 1 倍を少しずらして重ね（揺れ）、4 倍の短い変調で歯の当たり
    six("Music Box",
        **op_params(5, op((1, 0), 86, vel=2, r=(99, 40, 30, 45), l=(99, 0, 0, 0), detune=4, osc=A, rs=3)),
        **op_params(6, op((4, 0), 70, vel=4, r=(99, 68, 45, 55), l=(99, 0, 0, 0), osc=D, rs=3))),
    # 1・2: 風の鳴る高めの音（アナログ、LFO で強弱）。3・4: 低いうなり
    six("Night Wind",
        **op_params(1, op((3, 0), 78, r=(25, 30, 30, 30), l=(99, 94, 92, 0), osc=A, ams=3)),
        **op_params(2, op((2, 13), 70, r=(25, 30, 30, 30), l=(99, 90, 88, 0), osc=A)),
        **op_params(3, op((0, 0), 80, r=(25, 30, 30, 30), l=(99, 94, 92, 0), osc=A, ams=2)),
        **op_params(4, op((0, 71), 72, r=(25, 30, 30, 30), l=(99, 90, 88, 0), osc=A))),
    # 5・6: 1 オクターブ上の短い組。6 に軽いフィードバックでざらつき
    six("Pluck Sequence", feedback=3,
        **op_params(5, op((2, 0), 86, vel=2, r=(99, 54, 40, 72), l=(99, 0, 0, 0), detune=-4, osc=A, rs=2)),
        **op_params(6, op((1, 0), 80, vel=4, r=(99, 66, 44, 72), l=(99, 0, 0, 0), osc=A, rs=2))),
    # 6（1 倍）で 0.5 倍の下を一瞬だけ変調し、低音にもアタック
    six("Punch Bass", **op_params(6, op((1, 0), 86, vel=4, r=(99, 70, 45, 72), l=(99, 0, 0, 0), osc=D))),
    # 3・4: 4 倍のうなる笛（受信のピー音）。S&H で音程が飛ぶ
    six("Radio Tuning",
        **op_params(3, op((4, 0), 82, r=(99, 40, 30, 50), l=(99, 94, 92, 0), osc=D, ams=3)),
        **op_params(4, op((1, 41), 76, r=(99, 40, 30, 50), l=(99, 90, 88, 0), osc=D))),
    # 4 で 4 倍を、6 で 10 倍をすぐ消える変調。木を叩いた硬さ
    six("Rosewood",
        **op_params(4, op((1, 0), 80, vel=4, r=(99, 72, 40, 60), l=(99, 0, 0, 0), osc=D, rs=4)),
        **op_params(6, op((3, 0), 78, vel=5, r=(99, 80, 45, 60), l=(99, 0, 0, 0), osc=D, rs=4))),
    # 5・6: ずらしたアナログの 1 倍と、2 倍のはじく変調で太さと弾み
    six("Rubber Bass",
        **op_params(5, op((1, 0), 86, vel=2, r=(99, 50, 35, 72), l=(99, 84, 80, 0), detune=5, osc=A, shape=0.3)),
        **op_params(6, op((2, 0), 78, vel=4, r=(99, 64, 40, 72), l=(99, 30, 24, 0), osc=D))),
    # 5・6: ずらしたアナログの 1 倍と、5 倍の短い変調で噛みつき
    six("Snap Clav",
        **op_params(5, op((1, 0), 86, vel=2, r=(99, 50, 35, 85), l=(99, 66, 0, 0), detune=-3, osc=A, drive=0.2, rs=3)),
        **op_params(6, op((5, 0), 76, vel=4, r=(99, 66, 40, 85), l=(99, 30, 0, 0), osc=A, rs=3))),
    # 6（6.3 倍）で 5 を変調し、ブリキっぽさを足す
    six("Toy Box", op5_level=80, **op_params(6, op((6, 30), 70, vel=4, r=(99, 70, 45, 60), l=(99, 0, 0, 0), osc=D, rs=4))),
    # 6（17.3 倍）で 5 を一瞬だけ変調し、打った瞬間のカチッ
    six("Tuning Fork", **op_params(6, op((17, 30), 80, vel=6, r=(99, 80, 60, 60), l=(99, 0, 0, 0), osc=D))),
    # 3・4: アナログの 1 倍を少しずらして重ね、3 倍の変調で吹き始めの息
    six("Whistle Lead",
        **op_params(3, op((1, 0), 84, vel=1, r=(80, 40, 30, 62), l=(99, 94, 92, 0), detune=5, osc=A)),
        **op_params(4, op((3, 0), 62, vel=3, r=(85, 60, 30, 62), l=(99, 40, 30, 0), osc=A))),
    # 5・6: 5.1 倍の短い鳴る側と、6 の自己フィードバックのノイズで叩いた瞬間
    six("Wood Block", feedback=7,
        **op_params(5, op((5, 10), 90, vel=3, r=(99, 88, 60, 70), l=(99, 0, 0, 0), osc=D, rs=2)),
        **op_params(6, op((1, 0), 80, vel=3, r=(99, 92, 70, 70), l=(99, 0, 0, 0), osc=A, rs=2))),
]

VOICES = VOICES + ROUND9

# 2026-11-24 の感想: Ebony Reed 2 が歪む（フィードバック 6 のざらついたノイズ）
ROUND10 = [
    # きれいなノイズ（フィードバック 7）を小さく、ずっと
    variant("Ebony Reed 2", "Ebony Reed 3", feedback=7, op5_level=70, op6_level=99,
            op5_l1=90, op5_l2=72, op5_l3=70),
    # きれいなノイズを吹き始めだけ
    variant("Ebony Reed 2", "Ebony Reed 4", feedback=7, op5_level=76, op6_level=99,
            op5_r1=99, op5_r2=55, op5_l1=99, op5_l2=0, op5_l3=0),
]

VOICES = VOICES + ROUND10


def arp(mode, rng, rate, bpm, steps, vel=(100,), gate=(50,), octave=(0,), swing=0, latch=False):
    """アルペジエーターの値。steps は "x" = 鳴らす・"." = 休み（この長さが Length）。
    vel・gate（5〜100、100 は Tie）・octave は、steps の長さまで繰り返す。Length より先のステップは初期値のまま"""
    n = len(steps)
    assert 1 <= n <= 32 and set(steps) <= set("x.")
    p = dict(arpOn="On", arpMode=mode, arpOct="%d Oct" % rng, arpRate=rate, arpBpm=bpm, arpLen=n,
             arpSwing=swing, arpLatch="On" if latch else "Off")
    for i in range(n):
        p["arpV%d" % (i + 1)] = vel[i % len(vel)]
        p["arpG%d" % (i + 1)] = gate[i % len(gate)]
        p["arpO%d" % (i + 1)] = octave[i % len(octave)]
        p["arpS%d" % (i + 1)] = "Play" if steps[i] == "x" else "Rest"
    return p


def delay(sync, mix, fb=35, tone=5000, pingpong=True):
    return dict(delayOn="On", delaySync=sync, delayMix=mix, delayFeedback=fb, delayTone=tone,
                delayPingPong="On" if pingpong else "Off")


def reverb(mix, decay=2.0, size=50, damp=6000, lowcut=200):
    return dict(reverbOn="On", reverbMix=mix, reverbDecay=decay, reverbSize=size, reverbDamping=damp, reverbLowCut=lowcut)


def chorus(mix, rate=0.6, depth=45):
    return dict(chorusOn="On", chorusMix=mix, chorusRate=rate, chorusDepth=depth)


# アルペジエーターを使う音色（2026-12-24）。カテゴリーごとに 1 つ（Pluck だけ 2 つ）。鍵を押さえるだけでフレーズになる
ROUND11 = [
    # 和音を 3-3-4-3-3 のリズムで刻む。22 = 2>1、6>3・4・5
    voice("Arp Stab Brass", "Brass", ["Fat", "Punchy", "Arp"],
          "Arp, Chord mode: hold a chord and it plays a 3-3-4-3-3 stab rhythm.",
          22, [
              op((0, 0), 82, vel=1, r=(88, 48, 30, 68), l=(99, 88, 80, 0), osc=A, shape=0.3),
              op((1, 0), 68, vel=4, r=(82, 52, 30, 68), l=(95, 70, 60, 0), osc=D),
              op((1, 0), 97, vel=2, r=(88, 48, 30, 66), l=(99, 90, 82, 0), detune=-3, osc=A, shape=1.2, drive=0.2),
              op((1, 0), 95, vel=2, r=(88, 48, 30, 66), l=(99, 90, 82, 0), osc=A, shape=1.0),
              op((1, 0), 95, vel=2, r=(88, 48, 30, 66), l=(99, 90, 82, 0), detune=3, osc=A, shape=1.2, drive=0.2),
              op((1, 0), 82, vel=5, r=(80, 50, 30, 66), l=(99, 72, 60, 0), osc=D),
          ], volume=-2.0, feedback=5, drift=0.3, unison=2, uniDetune=9.0, uniSpread=60.0, keySync=False,
          **arp("Chord", 1, "1/16", 116, "x..x..x...x..x..", vel=[100, 0, 0, 80, 0, 0, 92, 0, 0, 0, 85, 0, 0, 95, 0, 0],
                gate=[70, 50, 50, 55, 50, 50, 100, 50, 50, 50, 55, 50, 50, 80]),
          **reverb(18, 1.6)),

    # 短い弓。3+3+2 のアクセントで上り下り
    voice("Arp Spiccato", "Strings", ["Soft", "Punchy", "Arp"],
          "Arp, Up/Down over two octaves: short bowed strings with a 3+3+2 accent.",
          5, [
              op((1, 0), 96, vel=4, r=(92, 46, 36, 60), l=(99, 82, 60, 0), detune=-3, osc=A, shape=1.5, rs=2),
              op((1, 0), 58, vel=5, r=(94, 54, 36, 60), l=(99, 60, 40, 0), osc=A),
              op((1, 0), 94, vel=4, r=(91, 46, 36, 58), l=(99, 82, 60, 0), detune=4, osc=A, shape=1.4, rs=2),
              op((2, 0), 54, vel=5, r=(94, 58, 36, 60), l=(99, 50, 30, 0), osc=A),
              op((2, 0), 76, vel=4, r=(92, 52, 36, 60), l=(99, 70, 40, 0), osc=A, shape=1.0, rs=2),
              op((3, 0), 60, vel=6, r=(92, 70, 40, 60), l=(99, 20, 0, 0), osc=D),
          ], volume=1.5, feedback=0, drift=0.45, unison=3, uniDetune=11.0, uniSpread=90.0, keySync=False,
          **arp("Up/Down", 2, "1/16", 108, "xxxxxxxx", vel=[100, 58, 62, 90, 58, 62, 84, 60], gate=[50, 36, 36, 46, 36, 36, 46, 36]),
          **reverb(28, 2.6, 65)),

    # 三連の速い上行。1 段目だけ少し長く
    voice("Arp Reed Run", "Woodwind", ["Bright", "Thin", "Arp"],
          "Arp: quick sixteenth-triplet runs up two octaves on a small reed.",
          5, [
              op((1, 0), 95, vel=2, r=(84, 50, 35, 64), l=(99, 90, 86, 0), osc=A, shape=0.2),
              op((2, 0), 72, vel=3, r=(80, 52, 35, 64), l=(95, 80, 76, 0), osc=D),
              op((3, 0), 74, vel=3, r=(82, 50, 35, 64), l=(99, 84, 80, 0), detune=2, osc=D),
              op((1, 0), 58, vel=3, r=(82, 52, 35, 64), l=(95, 76, 70, 0), osc=A),
              op((1, 0), 74, vel=4, r=(92, 66, 40, 64), l=(99, 40, 34, 0), osc=A),
              op((1, 0), 95, r=(92, 60, 40, 64), l=(99, 90, 88, 0), osc=A),
          ], volume=4.0, feedback=7, drift=0.25, keySync=False,
          **arp("Up", 2, "1/16T", 96, "xxxxxx", vel=[100, 66, 72, 86, 66, 74], gate=[85, 65, 65, 75, 65, 65]),
          **delay("1/8", 16, 25, 4500), **reverb(22, 1.8)),

    # 押さえた和音を 32 ステップで刻む。Tie で長い所を作る。変調の LFO で少しずつ明るさが変わる
    voice("Arp Gate Pad", "Pad", ["Warm", "Evolving", "Arp"],
          "Arp, Chord mode: a pad cut into a two-bar gate rhythm, with ties for the long notes.",
          5, [
              op((1, 0), 94, vel=2, r=(78, 40, 30, 58), l=(99, 95, 93, 0), detune=-3, osc=A, shape=1.3),
              op((1, 0), 62, vel=3, r=(70, 40, 30, 58), l=(92, 86, 82, 0), osc=D, ams=2),
              op((1, 0), 92, vel=2, r=(78, 40, 30, 58), l=(99, 95, 93, 0), detune=3, osc=A, shape=1.1),
              op((3, 0), 52, vel=3, r=(72, 40, 30, 58), l=(92, 84, 80, 0), osc=D, ams=3),
              op((2, 0), 78, vel=2, r=(80, 40, 30, 60), l=(99, 92, 90, 0), osc=A, shape=0.5),
              op((5, 0), 46, vel=4, r=(82, 45, 30, 60), l=(95, 80, 74, 0), osc=D, ams=2),
          ], volume=1.0, feedback=0, drift=0.5, unison=2, uniDetune=9.0, uniSpread=100.0, keySync=False,
          lfoWave="Triangle", lfoSpeed=8, lfoAmd=45, lfoPmd=0, pms=0, lfoSync=False,
          **arp("Chord", 1, "1/16", 120, "xx.xx.x.xx.xx.xxxx.xx.x.x.xx.xxx",
                vel=[100, 70, 0, 88, 70, 0, 94, 0], gate=[100, 60, 50, 100, 60, 50, 60, 50]),
          **chorus(35), **reverb(32, 3.8, 70)),

    # 押した順に、はねた 16 分で。クラビ風
    voice("Arp Swing Clav", "Keys", ["Hard", "Punchy", "Arp"],
          "Arp, Played order: swung sixteenths on a biting clav. Try changing the order of the keys.",
          5, [
              op((1, 0), 96, vel=3, r=(99, 50, 36, 80), l=(99, 74, 0, 0), osc=A, shape=0.8, drive=0.3, rs=3),
              op((3, 0), 76, vel=5, r=(99, 58, 38, 80), l=(99, 50, 0, 0), osc=A, rs=3),
              op((1, 0), 88, vel=3, r=(99, 50, 36, 80), l=(99, 70, 0, 0), detune=-2, osc=A, shape=1.4, rs=3),
              op((5, 0), 70, vel=5, r=(99, 64, 40, 80), l=(99, 36, 0, 0), osc=D, rs=3),
              op((2, 0), 76, vel=4, r=(99, 56, 38, 80), l=(99, 50, 0, 0), osc=A, rs=3),
              op((1, 0), 74, vel=5, r=(99, 60, 40, 80), l=(99, 40, 0, 0), osc=A, rs=3),
          ], volume=3.0, feedback=3, drift=0.2, keySync=True,
          **arp("Played", 1, "1/16", 100, "x.xxx.x.xx.xx.xx", vel=[100, 0, 66, 84, 95, 0, 72, 0, 90, 60, 0, 88, 98, 0, 64, 78],
                gate=[60, 50, 35, 40, 60, 50, 40, 50, 45, 35, 50, 40, 65, 50, 35, 45], swing=45),
          **chorus(25, 0.9, 35), **reverb(12, 1.2, 35)),

    # 付点 8 分のディレイが間を埋める
    voice("Arp Echo Tine", "E.Piano", ["Soft", "Long Tail", "Arp"],
          "Arp: unhurried eighths on a mellow electric piano. A dotted-eighth echo fills the gaps.",
          5, [
              op((1, 0), 95, vel=2, r=(96, 38, 26, 50), l=(99, 82, 0, 0), osc=A, shape=0.2, rs=3),
              op((1, 0), 62, vel=5, r=(95, 46, 30, 55), l=(99, 56, 0, 0), osc=D, rs=3),
              op((1, 0), 86, vel=2, r=(96, 38, 26, 50), l=(99, 78, 0, 0), detune=3, osc=A, rs=3),
              op((14, 0), 62, vel=6, r=(99, 60, 42, 60), l=(99, 0, 0, 0), osc=D, rs=3),
              op((2, 0), 70, vel=3, r=(96, 44, 30, 52), l=(99, 60, 0, 0), detune=-2, osc=A, rs=3),
              op((1, 0), 44, vel=5, r=(96, 50, 30, 55), l=(99, 40, 0, 0), osc=D, rs=3),
          ], volume=5.0, feedback=0, drift=0.25, keySync=False,
          **arp("Up", 2, "1/8", 88, "xxx.xx.x", vel=[100, 70, 80, 0, 90, 68, 0, 76], gate=[90, 70, 70, 50, 90, 70, 50, 80]),
          **delay("1/8 D", 30, 42, 3500), **chorus(28), **reverb(24, 2.4)),

    # 下りの 8 分三連。足鍵盤ではなく引き手のドローバー風
    voice("Arp Drawbar Fall", "Organ", ["Bright", "Hard", "Arp"],
          "Arp, Down: falling triplets on a clicky drawbar organ.",
          5, [
              op((0, 0), 86, r=(97, 60, 40, 88), l=(99, 95, 94, 0), osc=D),
              op((6, 0), 58, vel=3, r=(99, 84, 50, 90), l=(99, 0, 0, 0), osc=D),
              op((1, 0), 92, r=(97, 60, 40, 88), l=(99, 95, 94, 0), osc=A, drive=0.35),
              op((1, 0), 56, vel=2, r=(97, 60, 40, 88), l=(95, 88, 86, 0), osc=A),
              op((3, 0), 80, r=(98, 60, 40, 88), l=(99, 93, 92, 0), osc=D),
              op((4, 0), 60, vel=2, r=(99, 66, 40, 88), l=(99, 72, 70, 0), osc=D),
          ], volume=4.0, feedback=0, drift=0.2, keySync=False,
          lfoWave="Sine", lfoSpeed=60, lfoPmd=5, pms=2, lfoSync=False,
          **arp("Down", 2, "1/8T", 112, "xxxxxx", vel=[100, 72, 72, 90, 72, 72], gate=[80, 60, 60, 80, 60, 60]),
          **chorus(45, 1.6, 40), **reverb(20, 1.8)),

    # オクターブの跳びと Tie のグライドで動く 16 分。低い所で和音を押さえる
    voice("Arp Runner Bass", "Bass", ["Punchy", "Mono", "Arp"],
          "Arp: a driving sixteenth bass with octave jumps and a few slides. Hold a chord low on the keyboard.",
          5, [
              op((1, 0), 97, vel=2, r=(99, 52, 36, 74), l=(99, 84, 78, 0), osc=A, shape=1.3, drive=0.45),
              op((1, 0), 84, vel=6, r=(99, 62, 40, 74), l=(99, 46, 34, 0), osc=A),
              op((0, 0), 88, vel=1, r=(99, 52, 36, 74), l=(99, 90, 86, 0), osc=A, shape=0.3),
              op((1, 0), 50, vel=4, r=(99, 66, 40, 74), l=(99, 30, 20, 0), osc=A),
              op((1, 0), 80, vel=3, r=(99, 56, 38, 74), l=(99, 76, 70, 0), detune=4, osc=A, shape=1.0),
              op((3, 0), 70, vel=6, r=(99, 72, 44, 74), l=(99, 20, 0, 0), osc=D),
          ], feedback=0, drift=0.25, keySync=True, playMode="Legato", glideTime=0.05, glideMode="Fingered",
          **arp("Up", 1, "1/16", 124, "xxxxxxx.xxxxxxxx",
                vel=[100, 55, 72, 55, 95, 55, 82, 0, 100, 55, 72, 90, 60, 95, 70, 80],
                gate=[60, 35, 45, 35, 60, 35, 100, 50, 60, 35, 45, 60, 35, 100, 50, 45],
                octave=[0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, -1])),

    # 8 分のリード。2 小節で山を作り、Tie の所だけグライドでつながる
    voice("Arp Octave Lead", "Lead", ["Bright", "Mono", "Arp"],
          "Arp: a two-bar lead line that leaps between octaves. Tied steps glide.",
          5, [
              op((1, 0), 95, vel=1, r=(99, 50, 32, 64), l=(99, 92, 90, 0), osc=A, shape=1.5, drive=0.25),
              op((1, 0), 70, vel=4, r=(99, 52, 32, 64), l=(99, 80, 74, 0), osc=A),
              op((1, 0), 92, vel=1, r=(99, 50, 32, 64), l=(99, 92, 90, 0), detune=5, osc=A, shape=1.3),
              op((2, 0), 64, vel=5, r=(99, 56, 32, 64), l=(99, 74, 66, 0), osc=D),
              op((2, 0), 76, vel=2, r=(99, 50, 32, 64), l=(99, 88, 84, 0), detune=-3, osc=A, shape=1.0),
              op((1, 0), 66, vel=4, r=(99, 54, 32, 64), l=(99, 76, 70, 0), osc=A),
          ], volume=1.5, feedback=4, drift=0.35, unison=2, uniDetune=8.0, uniSpread=45.0, keySync=False,
          playMode="Legato", glideTime=0.07, glideMode="Fingered",
          **arp("Up", 1, "1/8", 126, "xxxxxxx.xxxxxxxx",
                vel=[100, 78, 88, 78, 100, 78, 92, 0, 100, 78, 88, 78, 100, 85, 92, 80],
                gate=[75, 50, 100, 60, 75, 50, 90, 50, 75, 50, 100, 60, 100, 100, 70, 50],
                octave=[0, 0, 1, 0, 0, -1, 1, 0, 0, 0, 1, 0, 2, 1, 1, 0]),
          **delay("1/8 D", 22, 35, 4000), **reverb(16, 1.8)),

    # まばらな鐘。Random で 3 オクターブに散る
    voice("Arp Glass Rain", "Bell", ["Bright", "Long Tail", "Arp"],
          "Arp, Random over three octaves: scattered glass drops in a long hall.",
          5, [
              op((1, 0), 92, vel=2, r=(99, 40, 28, 42), l=(99, 70, 0, 0), osc=D, rs=2),
              op((3, 50), 62, vel=5, r=(99, 52, 34, 46), l=(99, 30, 0, 0), osc=D, rs=2),
              op((2, 0), 80, vel=3, r=(99, 42, 30, 42), l=(99, 60, 0, 0), detune=2, osc=D, rs=2),
              op((7, 0), 54, vel=6, r=(99, 62, 40, 50), l=(99, 0, 0, 0), osc=D, rs=2),
              op((5, 40), 66, vel=5, r=(99, 58, 40, 48), l=(99, 0, 0, 0), osc=A, rs=3),
              op((1, 0), 50, vel=4, r=(99, 60, 40, 48), l=(99, 0, 0, 0), osc=D, rs=3),
          ], volume=3.5, feedback=0, drift=0.1, keySync=True,
          **arp("Random", 3, "1/16T", 84, "x.xx..xx.x..", vel=[100, 0, 58, 80, 0, 0, 90, 55, 0, 72, 0, 0], gate=[60]),
          **delay("1/4", 26, 45, 6000), **reverb(38, 5.0, 80, 9000)),

    # 12 ステップの反復。和音の音の数と周期がずれて、少しずつ表情が変わる
    voice("Arp Phase Marimba", "Mallet", ["Soft", "Punchy", "Arp"],
          "Arp: a repeating 12-step mallet pattern. With 3, 4 or 5 keys the accents fall on different notes.",
          5, [
              op((1, 0), 98, vel=2, r=(99, 52, 38, 56), l=(99, 40, 0, 0), osc=A, rs=3),
              op((1, 0), 46, vel=5, r=(99, 74, 45, 60), l=(99, 0, 0, 0), osc=D, rs=3),
              op((4, 0), 78, vel=4, r=(99, 68, 45, 58), l=(99, 0, 0, 0), osc=D, rs=3),
              op((1, 0), 52, vel=5, r=(99, 76, 45, 60), l=(99, 0, 0, 0), osc=D, rs=3),
              op((10, 0), 64, vel=6, r=(99, 84, 60, 70), l=(99, 0, 0, 0), osc=D, rs=3),
              op((3, 0), 66, vel=5, r=(99, 86, 60, 70), l=(99, 0, 0, 0), osc=D, rs=3),
          ], volume=4.0, feedback=0, drift=0.1, keySync=True,
          **arp("Up", 1, "1/16", 112, "xxx.xx.x.xx.", vel=[100, 70, 82, 0, 92, 70, 0, 86, 0, 95, 72, 0], gate=[40],
                octave=[0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0]),
          **reverb(20, 1.6, 45)),

    # 短いはじく音に付点 8 分の左右のディレイ
    voice("Arp Echo Pluck", "Pluck", ["Bright", "Hard", "Arp"],
          "Arp, Up/Down over two octaves: tight sixteenth plucks bouncing through a ping-pong echo.",
          5, [
              op((1, 0), 97, vel=5, r=(99, 56, 40, 62), l=(99, 36, 0, 0), osc=A, shape=1.5, rs=2),
              op((1, 0), 78, vel=6, r=(99, 66, 44, 64), l=(99, 0, 0, 0), osc=A, rs=2),
              op((1, 0), 91, vel=5, r=(99, 56, 40, 62), l=(99, 36, 0, 0), detune=-4, osc=A, shape=1.2, rs=2),
              op((3, 0), 70, vel=6, r=(99, 70, 46, 64), l=(99, 0, 0, 0), osc=D, rs=2),
              op((2, 0), 79, vel=6, r=(99, 60, 42, 62), l=(99, 0, 0, 0), osc=A, rs=2),
              op((1, 0), 70, vel=5, r=(99, 68, 44, 64), l=(99, 0, 0, 0), osc=A, rs=2),
          ], volume=4.0, feedback=3, drift=0.25, unison=2, uniDetune=7.0, uniSpread=70.0, keySync=False,
          **arp("Up/Down", 2, "1/16", 120, "xxxxxxxxxxxxxx.x",
                vel=[100, 62, 76, 62, 92, 62, 80, 66, 100, 62, 76, 88, 62, 80, 0, 72], gate=[35]),
          **delay("1/8 D", 30, 45, 5000), **reverb(16, 2.0)),

    # ゆっくり 4 オクターブを往復する。Latch で手を離しても続く
    voice("Arp Slow Harp", "Pluck", ["Soft", "Long Tail", "Arp"],
          "Arp with Latch: a harp sweeping slowly over four octaves. Press a chord and let go; play another to change it.",
          5, [
              op((1, 0), 96, vel=2, r=(99, 40, 28, 38), l=(99, 64, 0, 0), osc=A, shape=0.4, rs=3),
              op((1, 0), 58, vel=5, r=(99, 56, 34, 44), l=(99, 24, 0, 0), osc=A, rs=3),
              op((2, 0), 76, vel=3, r=(99, 46, 32, 40), l=(99, 40, 0, 0), detune=2, osc=A, shape=0.3, rs=3),
              op((3, 0), 48, vel=6, r=(99, 66, 40, 46), l=(99, 0, 0, 0), osc=D, rs=3),
              op((1, 0), 84, vel=2, r=(99, 42, 28, 38), l=(99, 60, 0, 0), detune=-3, osc=A, rs=3),
              op((5, 0), 48, vel=6, r=(99, 76, 45, 50), l=(99, 0, 0, 0), osc=D, rs=3),
          ], volume=3.5, feedback=0, drift=0.25, keySync=False,
          **arp("Up/Down", 4, "1/8T", 72, "xxxxxx", vel=[92, 68, 74, 84, 68, 76], gate=[90], latch=True),
          **reverb(34, 3.6, 70, 7000)),

    # どの鍵でも同じハイハット。Fixed の高い周波数とノイズ。強いステップの Gate を長くして「開く」
    voice("Arp Hat Groove", "Percussion", ["Thin", "Metallic", "Arp"],
          "Arp: metallic hi-hats in sixteenths. The step lanes make the groove; long steps open the hat. Hold any one key.",
          5, [
              op((3, 72), 92, vel=5, r=(99, 62, 40, 80), l=(99, 86, 0, 0), osc=D, mode="Fixed"),
              op((3, 53), 92, vel=2, l=(99, 96, 92, 0), r=(99, 60, 50, 60), osc=D, mode="Fixed"),
              op((3, 90), 86, vel=5, r=(99, 62, 40, 80), l=(99, 84, 0, 0), osc=D, mode="Fixed"),
              op((3, 37), 94, vel=2, l=(99, 96, 92, 0), r=(99, 60, 50, 60), osc=D, mode="Fixed"),
              op((3, 80), 90, vel=5, r=(99, 64, 42, 80), l=(99, 82, 0, 0), osc=D, mode="Fixed"),
              op((3, 61), 99, vel=1, l=(99, 98, 96, 0), r=(99, 60, 50, 60), osc=D, mode="Fixed"),
          ], volume=2.0, feedback=7, drift=0.0, keySync=False,
          **arp("Up", 1, "1/16", 120, "xxxxxxxxxxxxxxxx",
                vel=[72, 40, 100, 46, 72, 40, 94, 52, 72, 40, 100, 46, 72, 56, 94, 60],
                gate=[15, 12, 85, 12, 15, 12, 35, 12, 15, 12, 85, 12, 15, 12, 35, 20], swing=15),
          **reverb(10, 0.8, 30, 9000, 500)),

    # 4 オクターブを飛び回る 32 分。S&H の LFO が変調の量を揺らす
    voice("Arp Data Stream", "FX", ["Metallic", "Evolving", "Arp"],
          "Arp, Random over four octaves in thirty-seconds: chattering machine data.",
          5, [
              op((1, 0), 92, vel=3, r=(99, 66, 44, 74), l=(99, 50, 0, 0), osc=D),
              op((1, 41), 80, vel=4, r=(99, 60, 44, 74), l=(99, 70, 50, 0), osc=D, ams=3),
              op((3, 0), 78, vel=4, r=(99, 70, 46, 74), l=(99, 30, 0, 0), osc=D),
              op((2, 77), 78, vel=4, r=(99, 60, 44, 74), l=(99, 70, 50, 0), osc=D, ams=3),
              op((0, 0), 82, vel=3, r=(99, 64, 44, 74), l=(99, 40, 0, 0), osc=A, shape=1.0),
              op((4, 20), 68, vel=4, r=(99, 66, 44, 74), l=(99, 40, 0, 0), osc=D, ams=2),
          ], volume=5.0, feedback=4, drift=0.0, keySync=False,
          lfoWave="S&H", lfoSpeed=70, lfoAmd=70, lfoPmd=0, pms=0, lfoSync=False,
          **arp("Random", 4, "1/32", 120, "xxxx.xxxxx.xx.xx", vel=[100, 55, 80, 60, 0, 92, 50, 75, 100, 65, 0, 85, 55, 0, 95, 60],
                gate=[30, 60, 30, 45]),
          **delay("1/8 T", 24, 50, 7000), **reverb(20, 2.8)),

    # 7 ステップ。4 拍子の上で頭がずれていく
    voice("Arp Seven", "Other", ["Punchy", "Evolving", "Arp"],
          "Arp: a 7-step pattern that keeps shifting against a 4/4 beat.",
          5, [
              op((1, 0), 95, vel=3, r=(99, 52, 36, 60), l=(99, 60, 0, 0), osc=A, shape=0.6, rs=2),
              op((2, 0), 72, vel=6, r=(99, 58, 38, 60), l=(99, 40, 0, 0), osc=D, rs=2),
              op((1, 0), 84, vel=3, r=(99, 52, 36, 60), l=(99, 56, 0, 0), detune=4, osc=A, shape=1.2, rs=2),
              op((3, 50), 62, vel=6, r=(99, 64, 40, 60), l=(99, 20, 0, 0), osc=D, rs=2),
              op((0, 0), 80, vel=2, r=(99, 50, 36, 62), l=(99, 66, 0, 0), osc=A, shape=0.3),
              op((1, 0), 62, vel=5, r=(99, 60, 40, 60), l=(99, 30, 0, 0), osc=A),
          ], volume=4.0, feedback=2, drift=0.3, keySync=False,
          **arp("Up", 2, "1/16", 118, "xx.xxx.", vel=[100, 60, 0, 88, 60, 78, 0], gate=[55, 35, 50, 80, 35, 50, 50],
                octave=[0, 0, 0, 1, 0, 0, 0]),
          **delay("1/8", 20, 40, 4500), **reverb(20, 2.2)),
]

VOICES = VOICES + ROUND11

ROUNDS = {1: ROUND1, 2: ROUND2, 3: ROUND3, 4: ROUND4, 5: ROUND5, 6: ROUND6, 7: ROUND7, 8: ROUND8, 9: ROUND9,
          10: ROUND10, 11: ROUND11}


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
