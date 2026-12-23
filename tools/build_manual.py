"""マニュアルを 1 つの HTML ファイルにする（図・CSS を埋め込む）。

使い方（リポジトリの直下で）:
    python tools/build_manual.py [出力先のフォルダー]

- docs/manual/manual.<言語>.md を読み、@VERSION@ を CMakeLists.txt の版に置き換える
- <!-- PARAMS --> を、Source/ParamHelp.h（画面のつまみの説明）から作ったパラメーターの一覧に置き換える
- pandoc で、図と CSS を埋め込んだ HTML にする（既定の出力先は build/manual）
"""
import io
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "docs", "manual")
LANGS = {
    "ja": {"file": "AD-6 Manual (日本語).html", "toc": "目次", "param": "パラメーター", "desc": "はたらき",
           "pitchEg": "Pitch EG", "where": "図の番号", "at": "{fig}-{n}", "none": "—", "all4": {"r": "（R1〜R4）", "l": "（L1〜L4）"},
           "figures": {
               "params-main": "上段と Main ページ（オペレーターは OP1 の行）",
               "params-eg": "EG ページ（OP1 の行）",
               "params-keyscaling": "Key Scaling ページ（OP1 の行）",
               "params-lfo": "LFO / Pitch EG ページ",
               "params-arp": "Arp ページ",
               "params-effects": "Effects ページ",
           },
           "intro": "図の番号は、各図の丸の番号です。オペレーターのつまみは OP1 の行に振ってあります（OP2〜OP6 も同じ並びです）。"
                    "On はオペレーター名のクリックで切り替えるので、図に番号はありません。"},
    "en": {"file": "AD-6 Manual (English).html", "toc": "Contents", "param": "Parameter", "desc": "What it does",
           "pitchEg": "Pitch EG", "where": "Figure", "at": "{fig}-{n}", "none": "—", "all4": {"r": " (R1–R4)", "l": " (L1–L4)"},
           "figures": {
               "params-main": "Top area and the Main page (operator controls on the OP1 row)",
               "params-eg": "EG page (OP1 row)",
               "params-keyscaling": "Key Scaling page (OP1 row)",
               "params-lfo": "LFO / Pitch EG page",
               "params-arp": "Arp page",
               "params-effects": "Effects page",
           },
           "intro": "The numbers refer to the circled numbers in each figure. Operator controls are numbered on the OP1 row "
                    "(OP2–OP6 are laid out the same way). On is toggled by clicking the operator name, so it has no number."},
}
# ParamHelp.h の区切りのコメント → 一覧の見出し
SECTIONS = {
    "オペレーター": ("オペレーター", "Operators"),
    "全体": ("全体", "Global"),
    "LFO": ("LFO", "LFO"),
    "ピッチベンドとコントローラー": ("ピッチベンドとコントローラー", "Pitch bend and controllers"),
    "演奏": ("演奏", "Playing"),
    "エフェクト": ("エフェクト", "Effects"),
    "アルペジエーター": ("アルペジエーター", "Arpeggiator"),
}


def version():
    text = io.open(os.path.join(ROOT, "CMakeLists.txt"), encoding="utf-8").read()
    return re.search(r"project\(\s*Diapason\s+VERSION\s+([0-9.]+)", text).group(1)


LIT = r'"(?:[^"\\]|\\.)*"'


def join(lits):
    return "".join(bytes(x, "utf-8").decode("unicode_escape").encode("latin-1").decode("utf-8")
                   for x in re.findall(r'"((?:[^"\\]|\\.)*)"', lits))


def params(lang):
    """ParamHelp.h から (見出し, [(名前, 説明)]) の並びを作る。EG の Rate / Level は「オペレーター」に入れる"""
    src = io.open(os.path.join(ROOT, "Source", "ParamHelp.h"), encoding="utf-8").read()
    pick = 0 if lang == "ja" else 1
    sections = []
    current = None
    eg, pitch_eg = [], []
    # tr ("名前\n説明", "Name\nText") の形（EG と Pitch EG の Rate / Level）。鍵は画面の番号の対応（params.json）に合わせる
    for m in re.finditer(r'tr \(((?:\s*' + LIT + r')+),((?:\s*' + LIT + r')+)\)', src):
        text = join(m.group(1 + pick))
        en = join(m.group(2))
        if "\n" in text:
            key = ("peg_" if en.startswith("Pitch EG") else "") + ("r" if " Rate" in en.split("\n")[0] else "l")
            (pitch_eg if en.startswith("Pitch EG") else eg).append((key, text))
    body = src[src.index("static const Entry entries[]"):]
    pattern = re.compile(r'//\s*(\S+)|\{\s*"(\w+)",((?:\s*' + LIT + r')+)\s*,((?:\s*' + LIT + r')+)\s*\}')
    for m in pattern.finditer(body):
        if m.group(1):
            key = m.group(1)
            if key in SECTIONS:
                current = (SECTIONS[key][pick], [])
                sections.append(current)
                if key == "オペレーター":
                    current[1].extend(eg)
                if key == "ピッチベンドとコントローラー":  # LFO の次に Pitch EG
                    sections.insert(len(sections) - 1, (LANGS[lang]["pitchEg"], list(pitch_eg)))
            continue
        if current is not None:
            current[1].append((m.group(2), join(m.group(3 + pick))))
    out = []
    for title, items in sections:
        rows = []
        for key, t in items:
            name, _, desc = t.partition("\n")
            if key in ("r", "l", "peg_r", "peg_l"):
                name = name.strip() + LANGS[lang]["all4"][key[-1]]
            rows.append((key, name.strip(), desc.replace("\n", " ").strip()))
        out.append((title, rows))
    return out


def image_dir(lang):
    """図のフォルダー（docs/manual から）。日本語は images、英語は images/en（--manual-shots --lang-en で撮る）"""
    return "images" if lang == "ja" else "images/" + lang


def params_markdown(lang):
    """付録 A: 見出しごとの表。初めて出てくる図（tools の --manual-shots で撮った番号付きの図）を表の前に置く"""
    words = LANGS[lang]
    mapping = json.load(io.open(os.path.join(DOCS, image_dir(lang), "params.json"), encoding="utf-8"))
    labels = {name: "A-" + str(i + 1) for i, name in enumerate(mapping["figures"])}
    shown = set()
    lines = [words["intro"], ""]
    order = {name: i for i, name in enumerate(mapping["figures"])}

    def place(row):  # 図の順、図の中の番号の順。図にないもの（On）は最後
        m = mapping["params"].get(row[0])
        return (order[m["figure"]], m["n"]) if m else (len(order), 0)

    for title, rows in params(lang):
        rows = sorted(rows, key=place)
        lines += ["### " + title, ""]
        for key, _, _ in rows:
            fig = mapping["params"].get(key, {}).get("figure")
            if fig and fig not in shown:
                shown.add(fig)
                prefix = "図 " if lang == "ja" else "Figure "
                lines += ["![" + prefix + labels[fig] + " " + words["figures"][fig] + "](images/" + fig + ".png)", ""]
        lines += ["| " + words["where"] + " | " + words["param"] + " | " + words["desc"] + " |", "|---|---|---|"]
        for key, name, desc in rows:
            m = mapping["params"].get(key)
            where = words["at"].format(fig=labels[m["figure"]], n=m["n"]) if m else words["none"]
            nowrap = lambda t: '<span class="nowrap">' + t.replace("|", "\\|") + "</span>"  # 番号と名前は折り返さない
            lines.append("| " + nowrap(where) + " | " + nowrap(name) + " | " + desc.replace("|", "\\|") + " |")
        lines.append("")
    return "\n".join(lines)


def build(lang, out_dir):
    words = LANGS[lang]
    src = os.path.join(DOCS, "manual." + lang + ".md")
    if not os.path.exists(src):
        print("skip (no file):", src)
        return
    text = io.open(src, encoding="utf-8").read()
    text = text.replace("@VERSION@", version()).replace("<!-- PARAMS -->", params_markdown(lang))
    text = text.replace("](images/", "](" + image_dir(lang) + "/")  # 英語の画面の図は images/en
    # 先頭の「# 題名」と次の段落（版など）は、本文から外して題名と副題にする（目次に題名を入れない）
    head, _, text = text.partition("\n\n")
    subtitle, _, text = text.partition("\n\n")
    title = head.lstrip("# ").strip()
    tmp = os.path.join(out_dir, "manual." + lang + ".tmp.md")
    io.open(tmp, "w", encoding="utf-8", newline="\n").write(text)
    out = os.path.join(out_dir, words["file"])
    css_var = os.path.join(out_dir, "toc." + lang + ".css")
    io.open(css_var, "w", encoding="utf-8").write(':root { --toc-title: "' + words["toc"] + '"; }\n')
    cmd = ["pandoc", tmp, "--from", "gfm+implicit_figures", "--to", "html5", "--standalone", "--embed-resources",
           "--toc", "--toc-depth", "2", "--resource-path", DOCS,
           "--css", os.path.join(DOCS, "manual.css"), "--css", css_var,
           "--metadata", "title=" + title, "--metadata", "subtitle=" + subtitle.strip(), "--metadata", "lang=" + lang,
           "-o", out]
    subprocess.run(cmd, check=True)
    os.remove(tmp)
    os.remove(css_var)
    print(out, os.path.getsize(out) // 1024, "KB")


def main():
    out_dir = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(ROOT, "build", "manual")
    os.makedirs(out_dir, exist_ok=True)
    for lang in LANGS:
        build(lang, out_dir)


if __name__ == "__main__":
    main()
