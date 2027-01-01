# Études ouvertes AD-6

オペレーターごとにアナログ風の FM と DX7 と同じ位相変調を切り替えられる、6 オペレーターの FM シンセサイザーです（Windows・Mac・VST3 / AU / Standalone・無料・オープンソース）。
A free and open-source six-operator FM synthesizer for Windows and Mac (VST3 / AU / Standalone). Each operator switches between analog-style FM and the DX7's phase modulation.

**[日本語](#日本語) · [English](#english)**

<p align="center"><img src="docs/manual/images/en/screen.png" width="720" alt="AD-6"></p>

<p align="center"><a href="https://github.com/etudesouvertes/AD-6/releases/latest"><b>ダウンロード / Download</b></a></p>

---

## 日本語

### できること
- **Bimetal 音源:** 6 つのオペレーターそれぞれで、アナログ風の周波数変調（Analog）と、DX7 と同じ位相変調（Digital）を切り替えられます。1 つの音色の中で混ぜることもできます。
- Analog の波形はサイン波からのこぎり波まで、Digital の波形は 5 種類。Drive で歪みや、オペレーターごとのフィードバックを足せます。
- DX7 と同じ 32 のアルゴリズム、4 段の EG、キーボード・スケーリング、LFO、ピッチ EG。
- DX7 の音色ファイル（.syx）を読み込んで鳴らせます。1 音色 1 ファイルの .hfm に取り込むこともできます。
- 音色をバンク・カテゴリー・タグで整理する Library。同梱の音色は 80 種類（うち 16 種類はアルペジエーター用）。
- 最大 32 ステップのアルペジエーター。強さ・長さ・オクターブを画面に描けます。
- エフェクト（Tremolo、Chorus、Delay、Reverb）、12 平均律以外の音律（.scl / .kbm にも対応）、MPE。
- 波形とスペクトルの表示（2D / 3D）、画面の鍵盤と PC キーボードでの演奏。
- 画面は日本語と英語です。

### 動く環境
- Windows 10 / 11（64 ビット）、または macOS 11 以降（Apple シリコン / Intel）
- VST3 プラグインを使える DAW（Reaper、Ableton Live、Cubase、FL Studio、Bitwig など）。Mac では AU も使えます（Logic Pro、GarageBand）。DAW がなくても、Standalone 版で鳴らせます。

### 入れ方（Windows）
1. [配布ページ](https://github.com/etudesouvertes/AD-6/releases/latest)から `AD-6-<版>-win64-setup.exe` を落とします。
2. DAW を閉じてから開き、画面の案内に沿って進めます。VST3 プラグインと Standalone 版の、片方だけを入れることもできます。
3. DAW を起動して、プラグインを探し直します。インストゥルメント（音源）の扱いで、「Etudes ouvertes」の「AD-6」として表示されます。

コード署名をしていないため、開くときに Windows の警告が出ることがあります。上の配布ページから落としたものであれば、「詳細情報」→「実行」で開けます。
手で入れたいときは、同じページの `AD-6-<版>-win64.zip` を使います。入れ方は、中の README.txt をご覧ください。

### 入れ方（Mac）
1. [配布ページ](https://github.com/etudesouvertes/AD-6/releases/latest)から `AD-6-<版>-mac.zip` を落として展開します。
2. 中の README.txt の「入れ方」に沿って進めます。

Apple への登録（署名と公証）をしていないため、そのままでは Mac が開くのを止めます。README.txt の手順で、ターミナルに 5 行を貼り付けて、AD-6 のファイルだけ制限を外します。

### 不具合の報告と質問
[Issues](https://github.com/etudesouvertes/AD-6/issues) にお願いします（GitHub のアカウントが要ります）。日本語でも英語でも構いません。個別のご質問への回答や、修正の時期はお約束できません。

### ライセンス
AD-6 は [GNU Affero General Public License v3](LICENSE)（AGPLv3）で公開しているフリーソフトウェアです。無料で使え、改変・再配布もできます。改変したものを配るときは、同じ AGPLv3 でソースも公開してください。AD-6 で作った音や音色ファイルは、ご自由にお使いください。
Études ouvertes のロゴ（[Resources/Icons](Resources/Icons/README.md)）は AGPLv3 の対象外です（© 2026 Études ouvertes. All rights reserved）。改変版を配るときは、ロゴを外すか差し替えてください。
使っている部品（JUCE、VST3 SDK など）のライセンスは、同梱の THIRD-PARTY.txt にあります。

---

## English

### What it does
- **Bimetal engine:** each of the six operators switches between analog-style frequency modulation (Analog) and the same phase modulation as the DX7 (Digital). You can mix both in one voice.
- Analog waveforms range from sine to saw; Digital has five waveforms. Drive adds saturation, or per-operator feedback.
- The DX7's 32 algorithms, four-stage EGs, keyboard scaling, LFO and pitch EG.
- Loads and plays DX7 voice files (.syx), and imports them as one .hfm file per voice.
- A Library that organizes voices by bank, category and tag. 80 bundled voices, 16 of them for the arpeggiator.
- An arpeggiator with up to 32 steps; draw the velocity, length and octave of each step.
- Effects (Tremolo, Chorus, Delay, Reverb), tunings other than 12-tone equal temperament (including .scl / .kbm), and MPE.
- Waveform and spectrum display (2D / 3D); play with the on-screen keyboard or your computer keyboard.
- The interface is in English and Japanese.

### Requirements
- Windows 10 / 11 (64-bit), or macOS 11 or later (Apple silicon / Intel)
- A DAW that hosts VST3 plug-ins (Reaper, Ableton Live, Cubase, FL Studio, Bitwig, ...). On a Mac, AU works too (Logic Pro, GarageBand). Without a DAW, use the Standalone version.

### Installing on Windows
1. Download `AD-6-<version>-win64-setup.exe` from the [download page](https://github.com/etudesouvertes/AD-6/releases/latest).
2. Close your DAW, open the file and follow the steps. You can install only the VST3 plug-in or only the Standalone version.
3. Start your DAW and rescan plug-ins. AD-6 appears as an instrument from "Etudes ouvertes".

The release is not code-signed, so Windows may warn you when you open it. If you downloaded it from the page above, click "More info" → "Run anyway".
To install by hand, use `AD-6-<version>-win64.zip` from the same page and follow the README.txt inside.

### Installing on a Mac
1. Download `AD-6-<version>-mac.zip` from the [download page](https://github.com/etudesouvertes/AD-6/releases/latest) and extract it.
2. Follow "Installation" in the README.txt inside.

The release is not registered with Apple (not signed or notarized with a Developer ID), so macOS blocks it as it is. The steps in README.txt remove the block from the AD-6 files only, with five lines pasted into Terminal.

### Bugs and questions
Please use [Issues](https://github.com/etudesouvertes/AD-6/issues) (a GitHub account is needed). English or Japanese is fine. Individual replies and the timing of fixes cannot be promised.

### Licence
AD-6 is free software released under the [GNU Affero General Public License v3](LICENSE) (AGPLv3). You may use it free of charge, and modify and redistribute it. If you distribute a modified version, publish its source code under the same AGPLv3. Sounds and voice files you make with AD-6 are yours to use freely.
The Études ouvertes logo ([Resources/Icons](Resources/Icons/README.md)) is not covered by the AGPLv3 (© 2026 Études ouvertes. All rights reserved). Remove or replace it if you distribute a modified version.
Licences of the components used (JUCE, VST3 SDK, etc.) are in the included THIRD-PARTY.txt.

---

## Building from source

**Windows.** Requirements: Visual Studio 2026 with the C++ desktop workload (its bundled CMake is fine), Git. Python 3 and [pandoc](https://pandoc.org/) are needed only for the manual and the release package, which also needs [Inno Setup 6](https://jrsoftware.org/isinfo.php).

```
git clone --recursive https://github.com/etudesouvertes/AD-6.git
cd AD-6
cmake -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
```

The VST3 and Standalone builds are in `build\Diapason_artefacts\Release\`. On a Mac, use Xcode, CMake and Ninja: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build` (the files are in `build/Diapason_artefacts/Release/`; `bash scripts/test.sh` runs the tests and `bash scripts/package-mac.sh` makes the release zip). JUCE 9 is included as a Git submodule (`external/JUCE`); if you cloned without `--recursive`, run `git submodule update --init`.

| Task | Command |
|---|---|
| All tests | `powershell -ExecutionPolicy Bypass -File scripts\test.ps1` |
| Single tests (DiapasonRender) | `build\Release\DiapasonRender.exe --voice <out>`, `--library <out>`, `--lang-switch <out>`, `--review`, `--realtime` (no memory allocation while processing audio) |
| CPU benchmark | `build\Release\DiapasonRender.exe --bench` |
| pluginval | `powershell -ExecutionPolicy Bypass -File scripts\validate.ps1 [-Strictness 1-10]` |
| Manual screenshots | `build\Release\DiapasonRender.exe --manual-shots docs\manual\images` (add `--lang-en` with `docs\manual\images\en`) |
| Manual (HTML) | `python tools\build_manual.py` |
| Installer and release zip | `powershell -ExecutionPolicy Bypass -File scripts\package.ps1` |
| Draft release on GitHub | Actions → "Release draft" → "Run workflow" (builds, tests and packages the Windows and Mac versions on GitHub; see `docs/release-checklist.md`) |

The CMake project, the code and the voice file format use the development name *Diapason* (for example `DiapasonProcessor`, `build\Diapason_artefacts`, `DiapasonRender.exe`); the product name is AD-6.

Source layout: `Source/` (the plug-in), `Voices/Factory/` (bundled voices), `tools/` (test and documentation tools), `docs/` (manual and release checklist), `Packaging/` (texts for the release zip).

---

DX7 is a trademark of Yamaha Corporation. AD-6 is a homage to its sound design and is not affiliated with Yamaha Corporation.
VST is a registered trademark of Steinberg Media Technologies GmbH.
© 2026 Études ouvertes
