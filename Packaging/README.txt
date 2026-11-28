Diapason @VERSION@
Études ouvertes

(English follows Japanese.)

==============================================================================
日本語
==============================================================================

Diapason は、6 オペレーターの FM シンセサイザーです。
オペレーターごとに、アナログ風の周波数変調（Analog）と、DX7 と同じ位相変調（Digital）を
切り替えられる「Bimetal 音源」を積んでいます。DX7 の音色ファイル（.syx）も読み込めます。

■ 動く環境
- Windows 10 / 11（64 ビット）
- VST3 プラグインを使える DAW（Reaper、Ableton Live、Cubase、FL Studio、Bitwig など）
  DAW がなくても、同梱の Standalone 版（Diapason.exe）で単体で鳴らせます。
- MIDI キーボード（なくても、画面の鍵盤や PC のキーボードで弾けます）

■ 入れ方
zip を展開する前に、zip を右クリック →「プロパティ」→「全般」タブの下にある「セキュリティ」欄の
「許可する」にチェック →「OK」としてください（この欄がなければ不要です）。
こうすると、Standalone 版の起動時に Windows の警告が出なくなります（下の「Standalone 版の警告」を参照）。

VST3 プラグイン:
1. zip を展開します。
2. 「VST3」の中の「Etudes ouvertes」フォルダーを、中身ごと次のフォルダーにコピーします
   （管理者の許可を求められたら許可してください）。
     C:\Program Files\Common Files\VST3
   コピーした後は、次のようになります。
     C:\Program Files\Common Files\VST3\Etudes ouvertes\Diapason.vst3
   「Diapason.vst3」はフォルダーです。中に同じ名前のファイルがありますが、VST3 の決まりの形なので、
   フォルダーのまま動かさずにお使いください。
3. DAW を起動して、プラグインを探し直します（DAW によっては「再スキャン」が必要です）。
   インストゥルメント（音源）の扱いで、「Etudes ouvertes」の「Diapason」として表示されます。

Standalone 版:
- 「Standalone」の中の Diapason.exe を、好きな場所に置いて起動します。
- 音の出力と MIDI の入力は、ウィンドウ左上の「Options」→「Audio/MIDI Settings...」で選びます。

■ 最初に起動したとき
同梱の音色（64 音色）が、次のフォルダーの「Factory」に書き出されます。
  ドキュメント\Etudes ouvertes\Diapason\Voices\Factory
「Library」のページで、一覧から選んで鳴らせます。

■ 大事なこと
- Factory の音色は、新しい版で同梱の音色が変わったときに上書きされます。
  手を加えた音色は、「Save As（名前を付けて保存）」で別のバンクに保存してください。
  Factory の音色で「Save」を押すと、上書きせずに「名前を付けて保存」の画面が開きます。
- Diapason の画面を選んでいる間は、次のキーを Diapason が受け取り、DAW には届きません。
  DAW のショートカットを使うときは、DAW の画面をクリックしてから押してください。
  - Z の列・Q の列と、その上の列の一部（Z S X D C … / Q 2 W 3 E …）: 鍵盤として音を鳴らす
  - ← →: PC キーボードで鳴らす音のオクターブを上下（Mini Keyboard を出しているとき）
  - ↑ ↓: Library のページで音色を選ぶ
  - Ctrl+Z / Ctrl+Y: 元に戻す / やり直し
  - Esc: 開いている画面を閉じる

■ Standalone 版の警告
Diapason は個人の無料配布のため、コード署名をしていません。
そのため、Standalone 版を起動すると「Windows によって PC が保護されました」と出ることがあります。
そのときは「詳細情報」→「実行」で起動できます。
（入れ方の最初に書いた「許可する」をしておくと、この警告は出ません。）
ソースは GitHub で公開しています（下の「ソースと問い合わせ」を参照）。

■ 外し方
- VST3: C:\Program Files\Common Files\VST3\Etudes ouvertes から「Diapason.vst3」フォルダーを削除します
  （Etudes ouvertes フォルダーが空になったら、それも削除して構いません）。
- Standalone: 置いた Diapason.exe を削除します。
設定も消すときは、次のフォルダーも削除します。
  %APPDATA%\Etudes ouvertes\Diapason
  %APPDATA%\Diapason（Standalone 版の音の出力と MIDI の設定）
音色も消すときは、次のフォルダーを削除します。ご自分で保存した音色も消えるので、ご注意ください。
  ドキュメント\Etudes ouvertes\Diapason

■ 使い方
同梱の「Diapason Manual (日本語).html」をブラウザーで開いてください。
画面のつまみにマウスを重ねると、そのつまみの説明が出ます。右上の「JA / EN」で英語の表示に切り替えられます。

■ ソースと問い合わせ
Diapason は、GNU Affero General Public License 第 3 版（AGPLv3）で公開しているフリーソフトウェアです。
ソース、最新版、不具合の報告や要望（Issues）は、次の場所です。
  https://github.com/etudesouvertes/Diapason
個別のご質問への回答や、不具合の修正の時期はお約束できません。

■ ライセンス
Diapason Copyright (C) 2026 Études ouvertes
- Diapason: AGPLv3（LICENSE.txt）。無料で使え、改変・再配布もできます。
  改変したものを配るときは、同じ AGPLv3 でソースも公開してください。
- 本ソフトウェアは無保証です。使ったことによる損害について、作者は責任を負いません。
- Diapason で作った音や音色ファイルは、ご自由にお使いください（AGPLv3 は、作った音には及びません）。
- 使っている部品（JUCE、VST3 SDK など）のライセンスは THIRD-PARTY.txt にあります。
- Études ouvertes のロゴ（Standalone 版のアイコンと About の画面）は AGPLv3 の対象外です。
  (C) 2026 Études ouvertes. All rights reserved. 改変版を配るときは、ロゴを外すか差し替えてください。

■ 商標など
- DX7 は、ヤマハ株式会社の 1983 年のシンセサイザーです。Diapason はその音作りへのオマージュで、
  ヤマハ株式会社とは関係ありません。DX7 はヤマハ株式会社の商標です。
- VST は Steinberg Media Technologies GmbH の商標です。
- Windows は Microsoft Corporation の商標です。

==============================================================================
English
==============================================================================

Diapason is a six-operator FM synthesizer.
Its "Bimetal" engine lets each operator switch between analog-style frequency modulation (Analog)
and the same phase modulation as the DX7 (Digital). It can also load DX7 voice files (.syx).

■ Requirements
- Windows 10 / 11 (64-bit)
- A DAW that hosts VST3 plug-ins (Reaper, Ableton Live, Cubase, FL Studio, Bitwig, etc.)
  Without a DAW, you can play it on its own with the included Standalone version (Diapason.exe).
- A MIDI keyboard (optional; you can also play with the on-screen keyboard or your computer keyboard)

■ Installation
Before extracting the zip, right-click it -> Properties -> on the General tab, tick "Unblock" next to
"Security" at the bottom -> OK (if there is no such option, skip this step).
This stops Windows from warning you when you start the Standalone version (see "Standalone warning" below).

VST3 plug-in:
1. Extract the zip.
2. Copy the "Etudes ouvertes" folder inside "VST3", with its contents, into the folder below
   (allow administrator access if asked).
     C:\Program Files\Common Files\VST3
   After copying, you should have:
     C:\Program Files\Common Files\VST3\Etudes ouvertes\Diapason.vst3
   "Diapason.vst3" is a folder. It contains a file with the same name; this is the standard VST3 layout,
   so keep the folder as it is.
3. Start your DAW and let it rescan plug-ins (some DAWs need a manual "rescan").
   It appears as an instrument: "Diapason" by "Etudes ouvertes".

Standalone version:
- Put Diapason.exe from the "Standalone" folder anywhere you like and run it.
- Choose the audio output and MIDI input under "Options" -> "Audio/MIDI Settings..." at the top left of the window.

■ First launch
The bundled voices (64) are written to the "Factory" folder here:
  Documents\Etudes ouvertes\Diapason\Voices\Factory
Pick and play them on the "Library" page.

■ Important
- Factory voices are overwritten when a new version changes the bundled voice.
  Save any voice you edit to another bank with "Save As".
  If you press "Save" on a Factory voice, the "Save As" dialog opens instead of overwriting it.
- While the Diapason window has keyboard focus, Diapason receives the keys below and your DAW does not.
  To use a DAW shortcut on these keys, click the DAW window first.
  - The Z row and Q row and part of the rows above them (Z S X D C ... / Q 2 W 3 E ...): play notes
  - Left / Right: move the computer keyboard's octave (while the Mini Keyboard is shown)
  - Up / Down: choose a voice on the Library page
  - Ctrl+Z / Ctrl+Y: undo / redo
  - Esc: close the open dialog

■ Standalone warning
Diapason is distributed free by an individual and is not code-signed.
Starting the Standalone version may show "Windows protected your PC".
Click "More info" -> "Run anyway" to start it.
(If you used "Unblock" as described at the start of "Installation", this warning does not appear.)
The source code is public on GitHub (see "Source code and contact" below).

■ Uninstalling
- VST3: delete the "Diapason.vst3" folder from C:\Program Files\Common Files\VST3\Etudes ouvertes
  (you may also delete the Etudes ouvertes folder if it is empty).
- Standalone: delete Diapason.exe.
To remove the settings too, delete these folders:
  %APPDATA%\Etudes ouvertes\Diapason
  %APPDATA%\Diapason (audio and MIDI settings of the Standalone version)
To remove the voices too, delete this folder. Note that this also deletes voices you saved yourself.
  Documents\Etudes ouvertes\Diapason

■ How to use
Open "Diapason Manual (English).html" in your web browser.
Hover over any knob to see what it does. Switch the display language with "JA / EN" at the top right.

■ Source code and contact
Diapason is free software released under the GNU Affero General Public License, version 3 (AGPLv3).
The source code, the latest version, bug reports and requests (Issues) are here:
  https://github.com/etudesouvertes/Diapason
Individual replies and the timing of fixes cannot be promised.

■ License
Diapason Copyright (C) 2026 Études ouvertes
- Diapason: AGPLv3 (LICENSE.txt). You may use it free of charge, and modify and redistribute it.
  If you distribute a modified version, publish its source code under the same AGPLv3.
- This software comes with no warranty. The author is not liable for any damage arising from its use.
- Sounds and voice files you make with Diapason are yours to use freely (the AGPLv3 does not cover them).
- Licenses of the components used (JUCE, VST3 SDK, etc.) are in THIRD-PARTY.txt.
- The Études ouvertes logo (the Standalone icon and the About window) is not covered by the AGPLv3.
  (C) 2026 Études ouvertes. All rights reserved. Remove or replace it if you distribute a modified version.

■ Trademarks
- The DX7 is a 1983 synthesizer by Yamaha Corporation. Diapason is a homage to its sound design
  and is not affiliated with Yamaha Corporation. DX7 is a trademark of Yamaha Corporation.
- VST is a trademark of Steinberg Media Technologies GmbH.
- Windows is a trademark of Microsoft Corporation.
