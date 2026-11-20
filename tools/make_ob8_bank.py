# OB-8 風ブラスの DX7 32音色バンク (.syx) を作る。
# 使い方: python tools/make_ob8_bank.py [出力ファイル]   （既定: presets/OB8_Brass.syx）
#
# 考え方
# - 2段の組（モジュレーター 1:1 → キャリア）でノコギリ波に近い倍音を作り、Detune を変えて重ねる（2VCOのうなり）
# - モジュレーターの EG をキャリアより遅く立ち上げ、少し下げて保持 → フィルターが開いて閉じる「ブワッ」の代わり
# - モジュレーターのベロシティ感度で、強く弾くほど明るく
# - ピッチ EG で発音の瞬間にわずかにしゃくり上げ、LFO は遅れてかかるビブラート
# .syx には AnalogFM 独自の設定（Analog/Digital、Sin-Tri、Drive、Drift）は入らない。
import os
import sys


def op(r=(99, 99, 99, 99), l=(99, 99, 99, 0), level=0, coarse=1, fine=0, detune=7,
       vel=0, rs=0, bp=39, ld=0, rd=0, lc=0, rc=0, ams=0, fixed=0):
    return dict(r=r, l=l, level=level, coarse=coarse, fine=fine, detune=detune,
                vel=vel, rs=rs, bp=bp, ld=ld, rd=rd, lc=lc, rc=rc, ams=ams, fixed=fixed)


def voice(name, alg, ops, fb=0, osc_sync=0, peg_r=(99, 99, 99, 99), peg_l=(50, 50, 50, 50),
          lfo=(35, 0, 0, 0), lfo_sync=0, lfo_wave=4, pms=3, transpose=24):
    """alg は DX7 の番号(1〜32)、ops は OP1〜OP6 の順"""
    assert len(ops) == 6 and len(name) <= 10
    b = bytearray()
    for o in reversed(ops):  # パック形式は OP6 から
        b += bytes(o['r']) + bytes(o['l'])
        b += bytes([o['bp'], o['ld'], o['rd']])
        b.append((o['rc'] << 2) | o['lc'])
        b.append((o['detune'] << 3) | o['rs'])
        b.append((o['vel'] << 2) | o['ams'])
        b.append(o['level'])
        b.append((o['coarse'] << 1) | o['fixed'])
        b.append(o['fine'])
    b += bytes(peg_r) + bytes(peg_l)
    b.append(alg - 1)
    b.append((osc_sync << 3) | fb)
    b += bytes(lfo)  # speed, delay, pmd, amd
    b.append((pms << 4) | (lfo_wave << 1) | lfo_sync)
    b.append(transpose)
    b += name.ljust(10).encode('ascii')
    assert len(b) == 128 and all(x < 128 for x in b), name
    return bytes(b)


def init_voice():
    return voice('INIT VOICE', 1, [op(level=99)] + [op() for _ in range(5)],
                 osc_sync=1, lfo=(35, 0, 0, 0), lfo_sync=1, lfo_wave=0, pms=3)


# Detune: 0 = -7, 7 = 0, 14 = +7（C4付近で ±7 ≒ ±8セント）
LO, MID, HI = 0, 7, 14
VIB = dict(lfo_wave=4, pms=4)  # サイン波のビブラート、PMD 7 で約 ±20セント


def brass_pair(det, car_level, mod_level, car_eg, mod_eg, car_vel=1, mod_vel=3, coarse=1):
    """キャリア + モジュレーター（同じ Detune でノコギリ波寄りの1本の発振器）"""
    car = op(r=car_eg[0], l=car_eg[1], level=car_level, coarse=coarse, detune=det, vel=car_vel, rs=2)
    mod = op(r=mod_eg[0], l=mod_eg[1], level=mod_level, coarse=coarse, detune=det, vel=mod_vel, rs=2,
             bp=48, rd=12, rc=0)  # 高い鍵盤ほど少し暗く
    return car, mod


voices = []

# 1) 基本のブラス: 3本の発振器（-8 / 0 / +8 セント）
car_eg = ((72, 45, 35, 62), (99, 93, 90, 0))
mod_eg = ((58, 38, 30, 60), (99, 82, 74, 0))
c1, m2 = brass_pair(LO, 95, 80, car_eg, mod_eg)
c3, m4 = brass_pair(MID, 93, 78, car_eg, mod_eg)
c5, m6 = brass_pair(HI, 95, 74, car_eg, mod_eg)
voices.append(voice('OB BRASS 1', 5, [c1, m2, c3, m4, c5, m6], fb=6,
                    peg_r=(85, 99, 99, 0), peg_l=(50, 50, 50, 48), lfo=(33, 50, 7, 0), **VIB))

# 2) 歯切れのよいスタブ: 速いアタック、明るく、短めの余韻
car_eg = ((85, 55, 40, 70), (99, 88, 82, 0))
mod_eg = ((74, 50, 35, 70), (99, 72, 62, 0))
c1, m2 = brass_pair(LO, 95, 83, car_eg, mod_eg, mod_vel=4)
c3, m4 = brass_pair(MID, 93, 81, car_eg, mod_eg, mod_vel=4)
c5, m6 = brass_pair(HI, 95, 77, car_eg, mod_eg, mod_vel=4)
voices.append(voice('OB STAB', 5, [c1, m2, c3, m4, c5, m6], fb=6,
                    peg_r=(90, 99, 99, 0), peg_l=(50, 50, 50, 49), lfo=(33, 60, 5, 0), **VIB))

# 3) ゆっくり膨らむブラス（パッド寄り）
car_eg = ((48, 40, 30, 48), (99, 95, 93, 0))
mod_eg = ((40, 32, 28, 46), (99, 86, 80, 0))
c1, m2 = brass_pair(LO, 94, 78, car_eg, mod_eg, mod_vel=2)
c3, m4 = brass_pair(MID, 92, 76, car_eg, mod_eg, mod_vel=2)
c5, m6 = brass_pair(HI, 94, 72, car_eg, mod_eg, mod_vel=2)
voices.append(voice('OB SWELL', 5, [c1, m2, c3, m4, c5, m6], fb=5,
                    lfo=(30, 70, 8, 0), **VIB))

# 4) 4本重ね: OP6（フィードバック付き）が OP3/4/5 をまとめて変調、OP2→OP1 がもう1本
car_eg = ((72, 45, 35, 62), (99, 93, 90, 0))
mod_eg = ((58, 38, 30, 60), (99, 82, 74, 0))
c1, m2 = brass_pair(MID, 92, 79, car_eg, mod_eg)
c3 = op(r=car_eg[0], l=car_eg[1], level=91, detune=LO, vel=1, rs=2)
c4 = op(r=car_eg[0], l=car_eg[1], level=91, detune=4, vel=1, rs=2)
c5 = op(r=car_eg[0], l=car_eg[1], level=91, detune=HI, vel=1, rs=2)
m6 = op(r=mod_eg[0], l=mod_eg[1], level=76, detune=MID, vel=3, rs=2, bp=48, rd=12)
voices.append(voice('OB BRASS 2', 22, [c1, m2, c3, c4, c5, m6], fb=6,
                    peg_r=(85, 99, 99, 0), peg_l=(50, 50, 50, 48), lfo=(33, 50, 7, 0), **VIB))

# 5) 暗めで太い低音域向け（1オクターブ下、モジュレーター控えめ）
car_eg = ((66, 42, 32, 58), (99, 94, 92, 0))
mod_eg = ((52, 36, 28, 56), (99, 80, 70, 0))
c1, m2 = brass_pair(LO, 96, 75, car_eg, mod_eg, mod_vel=2)
c3, m4 = brass_pair(MID, 94, 73, car_eg, mod_eg, mod_vel=2)
c5, m6 = brass_pair(HI, 96, 69, car_eg, mod_eg, mod_vel=2)
voices.append(voice('OB LOW BR', 5, [c1, m2, c3, m4, c5, m6], fb=5, transpose=12,
                    peg_r=(85, 99, 99, 0), peg_l=(50, 50, 50, 48), lfo=(33, 50, 5, 0), **VIB))

# 6) 明るいファンファーレ: 3本目を1オクターブ上に（2VCO の片方をオクターブ上にする定番）
car_eg = ((78, 48, 36, 64), (99, 92, 88, 0))
mod_eg = ((64, 42, 32, 62), (99, 80, 72, 0))
c1, m2 = brass_pair(LO, 95, 84, car_eg, mod_eg, mod_vel=4)
c3, m4 = brass_pair(HI, 94, 82, car_eg, mod_eg, mod_vel=4)
c5, m6 = brass_pair(MID, 84, 74, car_eg, mod_eg, mod_vel=4, coarse=2)
voices.append(voice('OB FANFARE', 5, [c1, m2, c3, m4, c5, m6], fb=6,
                    peg_r=(80, 99, 99, 0), peg_l=(50, 50, 50, 47), lfo=(33, 50, 7, 0), **VIB))

while len(voices) < 32:
    voices.append(init_voice())

data = b''.join(voices)
assert len(data) == 4096
checksum = (-sum(data)) & 0x7f
syx = bytes([0xF0, 0x43, 0x00, 0x09, 0x20, 0x00]) + data + bytes([checksum, 0xF7])

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, 'presets', 'OB8_Brass.syx')
os.makedirs(os.path.dirname(out), exist_ok=True)
with open(out, 'wb') as f:
    f.write(syx)
print(out, len(syx), 'bytes')
