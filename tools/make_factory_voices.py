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


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join("Voices", "Factory")
    os.makedirs(out, exist_ok=True)
    for v in VOICES:
        path = os.path.join(out, v["name"] + ".hfm")
        with io.open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(json.dumps(v, ensure_ascii=False, indent=2) + "\n")
    print(len(VOICES), "voices ->", out)


if __name__ == "__main__":
    main()
