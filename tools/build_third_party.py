"""配布物に入れる THIRD-PARTY.txt を作る（一覧のあとに、各部品のライセンスの全文を並べる）。

使い方（リポジトリの直下で）:
    python tools/build_third_party.py <win | mac> <出力するファイル>

文章は Packaging/THIRD-PARTY-header.txt。「@MAC@」で始まる行は、Mac 版だけに入れる。
ライセンスの全文は、JUCE のソースに入っているものをそのまま使う。
"""
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
JUCE = "external/JUCE/modules/"
LICENCES = [  # 名前、ファイル、Mac 版だけか
    ("zlib", JUCE + "juce_core/zip/zlib/LICENSE", False),
    ("HarfBuzz", JUCE + "juce_graphics/fonts/harfbuzz/COPYING", False),
    ("SheenBidi", JUCE + "juce_graphics/unicode/sheenbidi/LICENSE", False),
    ("LunaSVG", JUCE + "juce_graphics/drawables/lunasvg/LICENSE", False),
    ("PlutoVG", JUCE + "juce_graphics/drawables/lunasvg/plutovg/LICENSE", False),
    ("libpng", JUCE + "juce_graphics/image_formats/pnglib/LICENSE", False),
    ("Independent JPEG Group's JPEG software", JUCE + "juce_graphics/image_formats/jpglib/README", False),
    ("VST3 SDK", JUCE + "juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt", False),
    ("AudioUnitSDK", JUCE + "juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt", True),
]


def read(path):
    return io.open(os.path.join(ROOT, path), encoding="utf-8-sig").read()


def main():
    system, out = sys.argv[1:]
    if system not in ("win", "mac"):
        sys.exit("win or mac")
    mac = system == "mac"
    version = re.search(r"project\(\s*Diapason\s+VERSION\s+([0-9.]+)", read("CMakeLists.txt")).group(1)
    lines = [l for l in read("Packaging/THIRD-PARTY-header.txt").split("\n") if mac or not l.startswith("@MAC@")]
    text = "\n".join(lines).replace("@MAC@", "").replace("@VERSION@", version)
    rule = "=" * 78
    for name, path, mac_only in LICENCES:
        if mac or not mac_only:
            text += f"\n\n{rule}\n{name}\n{rule}\n\n" + read(path).strip()
    with io.open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write(text + "\n")


main()
