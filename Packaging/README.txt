Études ouvertes AD-6 @VERSION@

(English follows Japanese.)

==============================================================================
日本語
==============================================================================

AD-6 は、6 オペレーターの FM シンセサイザーです。
オペレーターごとに、アナログ風の周波数変調（Analog）と、DX7 と同じ位相変調（Digital）を
切り替えられる「Bimetal 音源」を積んでいます。DX7 の音色ファイル（.syx）も読み込めます。

■ 動く環境
- Windows 10 / 11（64 ビット）
- VST3 プラグインを使える DAW（Reaper、Ableton Live、Cubase、FL Studio、Bitwig など）
  DAW がなくても、Standalone 版（AD-6.exe）で単体で鳴らせます。
- MIDI キーボード（なくても、画面の鍵盤や PC のキーボードで弾けます）

■ 入れ方（インストーラー: AD-6-@VERSION@-win64-setup.exe）
1. DAW を閉じます。
2. インストーラーを開き、画面の案内に沿って進めます。
   VST3 プラグインと Standalone 版の、片方だけを入れることもできます。
   Windows の警告が出たときは、下の「Windows の警告」をご覧ください。
3. DAW を起動して、プラグインを探し直します（DAW によっては「再スキャン」が必要です）。
   インストゥルメント（音源）の扱いで、「Etudes ouvertes」の「AD-6」として表示されます。
Standalone 版とマニュアルは、スタートメニューの「Etudes ouvertes」から開けます。
新しい版は、そのまま上から入れられます。

■ 入れ方（zip: AD-6-@VERSION@-win64.zip）
zip を展開する前に、zip を右クリック →「プロパティ」→「全般」タブの下にある「セキュリティ」欄の
「許可する」にチェック →「OK」としてください（この欄がなければ不要です）。

VST3 プラグイン:
1. DAW を閉じて、zip を展開します。
2. 「VST3」の中の「Etudes ouvertes」フォルダーを、中身ごと次のフォルダーにコピーします
   （管理者の許可を求められたら許可してください）。
     C:\Program Files\Common Files\VST3
   コピーした後は、次のようになります。
     C:\Program Files\Common Files\VST3\Etudes ouvertes\AD-6.vst3
   「AD-6.vst3」はフォルダーです。中に同じ名前のファイルがありますが、VST3 の決まりの形なので、
   フォルダーのまま動かさずにお使いください。
3. DAW を起動して、プラグインを探し直します。

Standalone 版:
- 「Standalone」の中の AD-6.exe を、好きな場所に置いて起動します。

■ 音の出力と MIDI（Standalone 版）
ウィンドウ左上の「Options」→「Audio/MIDI Settings...」で選びます。

■ 最初に起動したとき
同梱の音色（80 音色）が、次のフォルダーの「Factory」に書き出されます。
  ドキュメント\Etudes ouvertes\AD-6\Voices\Factory
「Library」のページで、一覧から選んで鳴らせます。

■ 大事なこと
- Factory の音色は、新しい版で同梱の音色が変わったときに上書きされます。
  手を加えた音色は、「Save As（名前を付けて保存）」で別のバンクに保存してください。
  Factory の音色で「Save」を押すと、上書きせずに「名前を付けて保存」の画面が開きます。
- AD-6 の画面を選んでいる間は、次のキーを AD-6 が受け取り、DAW には届きません。
  DAW のショートカットを使うときは、DAW の画面をクリックしてから押してください。
  - Z の列・Q の列と、その上の列の一部（Z S X D C … / Q 2 W 3 E …）: 鍵盤として音を鳴らす
  - ← →: PC キーボードで鳴らす音のオクターブを上下（Mini Keyboard を出しているとき）
  - ↑ ↓: Library のページで音色を選ぶ
  - Ctrl+Z / Ctrl+Y: 元に戻す / やり直し
  - Esc: 開いている画面を閉じる

■ Windows の警告
AD-6 は個人の無料配布のため、コード署名をしていません。
そのため、インストーラーや Standalone 版を開くと「Windows によって PC が保護されました」と出たり、
管理者の許可の画面に「不明な発行元」と出たりします。
下の「ソースと問い合わせ」の GitHub から落としたものであれば、「詳細情報」→「実行」で開けます。
Windows 11 の「スマート アプリ コントロール」がオンだと、開けないことや、
DAW がプラグインを読み込めないことがあります。

■ 外し方
- インストーラーで入れたとき: Windows の「設定」→「アプリ」→「インストールされているアプリ」で
  AD-6 をアンインストールします。音色と設定は残ります。
- zip から入れたとき: C:\Program Files\Common Files\VST3\Etudes ouvertes の「AD-6.vst3」フォルダーと、
  置いた AD-6.exe を削除します。
設定も消すときは、次のフォルダーも削除します。
  %APPDATA%\Etudes ouvertes\AD-6
  %APPDATA%\AD-6（Standalone 版の音の出力と MIDI の設定）
音色も消すときは、次のフォルダーを削除します。ご自分で保存した音色も消えるので、ご注意ください。
  ドキュメント\Etudes ouvertes\AD-6

■ 使い方
同梱の「AD-6 Manual (日本語).html」をブラウザーで開いてください。
画面のつまみにマウスを重ねると、そのつまみの説明が出ます。右上の「JA / EN」で英語の表示に切り替えられます。

■ ソースと問い合わせ
AD-6 は、GNU Affero General Public License 第 3 版（AGPLv3）で公開しているフリーソフトウェアです。
ソース、最新版、不具合の報告や要望（Issues）は、次の場所です。
  https://github.com/etudesouvertes/AD-6
個別のご質問への回答や、不具合の修正の時期はお約束できません。

■ ライセンス
AD-6 Copyright (C) 2026 Études ouvertes
- AD-6: AGPLv3（LICENSE.txt）。無料で使え、改変・再配布もできます。
  改変したものを配るときは、同じ AGPLv3 でソースも公開してください。
- 本ソフトウェアは無保証です。使ったことによる損害について、作者は責任を負いません。
- AD-6 で作った音や音色ファイルは、ご自由にお使いください（AGPLv3 は、作った音には及びません）。
- 使っている部品（JUCE、VST3 SDK など）のライセンスは THIRD-PARTY.txt にあります。
- Études ouvertes のロゴ（Standalone 版のアイコンと About の画面）は AGPLv3 の対象外です。
  (C) 2026 Études ouvertes. All rights reserved. 改変版を配るときは、ロゴを外すか差し替えてください。

■ 商標など
- DX7 は、ヤマハ株式会社の 1983 年のシンセサイザーです。AD-6 はその音作りへのオマージュで、
  ヤマハ株式会社とは関係ありません。DX7 はヤマハ株式会社の商標です。
- VST は Steinberg Media Technologies GmbH の商標です。
- Windows は Microsoft Corporation の商標です。

==============================================================================
English
==============================================================================

AD-6 is a six-operator FM synthesizer.
Its "Bimetal" engine lets each operator switch between analog-style frequency modulation (Analog)
and the same phase modulation as the DX7 (Digital). It can also load DX7 voice files (.syx).

■ Requirements
- Windows 10 / 11 (64-bit)
- A DAW that hosts VST3 plug-ins (Reaper, Ableton Live, Cubase, FL Studio, Bitwig, etc.)
  Without a DAW, you can play it on its own with the Standalone version (AD-6.exe).
- A MIDI keyboard (optional; you can also play with the on-screen keyboard or your computer keyboard)

■ Installation (installer: AD-6-@VERSION@-win64-setup.exe)
1. Close your DAW.
2. Open the installer and follow the steps. You can install only the VST3 plug-in or only the Standalone version.
   If Windows shows a warning, see "Windows warnings" below.
3. Start your DAW and let it rescan plug-ins (some DAWs need a manual "rescan").
   It appears as an instrument: "AD-6" by "Etudes ouvertes".
The Standalone version and the manual are in the Start menu under "Etudes ouvertes".
Install a new version over the old one.

■ Installation (zip: AD-6-@VERSION@-win64.zip)
Before extracting the zip, right-click it -> Properties -> on the General tab, tick "Unblock" next to
"Security" at the bottom -> OK (if there is no such option, skip this step).

VST3 plug-in:
1. Close your DAW and extract the zip.
2. Copy the "Etudes ouvertes" folder inside "VST3", with its contents, into the folder below
   (allow administrator access if asked).
     C:\Program Files\Common Files\VST3
   After copying, you should have:
     C:\Program Files\Common Files\VST3\Etudes ouvertes\AD-6.vst3
   "AD-6.vst3" is a folder. It contains a file with the same name; this is the standard VST3 layout,
   so keep the folder as it is.
3. Start your DAW and let it rescan plug-ins.

Standalone version:
- Put AD-6.exe from the "Standalone" folder anywhere you like and run it.

■ Audio output and MIDI (Standalone)
Choose them under "Options" -> "Audio/MIDI Settings..." at the top left of the window.

■ First launch
The bundled voices (80) are written to the "Factory" folder here:
  Documents\Etudes ouvertes\AD-6\Voices\Factory
Pick and play them on the "Library" page.

■ Important
- Factory voices are overwritten when a new version changes the bundled voice.
  Save any voice you edit to another bank with "Save As".
  If you press "Save" on a Factory voice, the "Save As" dialog opens instead of overwriting it.
- While the AD-6 window has keyboard focus, AD-6 receives the keys below and your DAW does not.
  To use a DAW shortcut on these keys, click the DAW window first.
  - The Z row and Q row and part of the rows above them (Z S X D C ... / Q 2 W 3 E ...): play notes
  - Left / Right: move the computer keyboard's octave (while the Mini Keyboard is shown)
  - Up / Down: choose a voice on the Library page
  - Ctrl+Z / Ctrl+Y: undo / redo
  - Esc: close the open dialog

■ Windows warnings
AD-6 is distributed free by an individual and is not code-signed.
When you open the installer or the Standalone version, Windows may show "Windows protected your PC",
and the administrator prompt may show "Unknown publisher".
If you downloaded it from the GitHub page under "Source code and contact", click "More info" -> "Run anyway".
With Windows 11 Smart App Control turned on, it may not open, or your DAW may be unable to load the plug-in.

■ Uninstalling
- If you used the installer: uninstall AD-6 in Windows Settings -> Apps -> Installed apps.
  Your voices and settings are kept.
- If you used the zip: delete the "AD-6.vst3" folder from
  C:\Program Files\Common Files\VST3\Etudes ouvertes, and delete AD-6.exe.
To remove the settings too, delete these folders:
  %APPDATA%\Etudes ouvertes\AD-6
  %APPDATA%\AD-6 (audio and MIDI settings of the Standalone version)
To remove the voices too, delete this folder. Note that this also deletes voices you saved yourself.
  Documents\Etudes ouvertes\AD-6

■ How to use
Open "AD-6 Manual (English).html" in your web browser.
Hover over any knob to see what it does. Switch the display language with "JA / EN" at the top right.

■ Source code and contact
AD-6 is free software released under the GNU Affero General Public License, version 3 (AGPLv3).
The source code, the latest version, bug reports and requests (Issues) are here:
  https://github.com/etudesouvertes/AD-6
Individual replies and the timing of fixes cannot be promised.

■ License
AD-6 Copyright (C) 2026 Études ouvertes
- AD-6: AGPLv3 (LICENSE.txt). You may use it free of charge, and modify and redistribute it.
  If you distribute a modified version, publish its source code under the same AGPLv3.
- This software comes with no warranty. The author is not liable for any damage arising from its use.
- Sounds and voice files you make with AD-6 are yours to use freely (the AGPLv3 does not cover them).
- Licenses of the components used (JUCE, VST3 SDK, etc.) are in THIRD-PARTY.txt.
- The Études ouvertes logo (the Standalone icon and the About window) is not covered by the AGPLv3.
  (C) 2026 Études ouvertes. All rights reserved. Remove or replace it if you distribute a modified version.

■ Trademarks
- The DX7 is a 1983 synthesizer by Yamaha Corporation. AD-6 is a homage to its sound design
  and is not affiliated with Yamaha Corporation. DX7 is a trademark of Yamaha Corporation.
- VST is a trademark of Steinberg Media Technologies GmbH.
- Windows is a trademark of Microsoft Corporation.
