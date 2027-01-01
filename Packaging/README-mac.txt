Études ouvertes AD-6 @VERSION@

(English follows Japanese.)

==============================================================================
日本語
==============================================================================

AD-6 は、6 オペレーターの FM シンセサイザーです。
オペレーターごとに、アナログ風の周波数変調（Analog）と、DX7 と同じ位相変調（Digital）を
切り替えられる「Bimetal 音源」を積んでいます。DX7 の音色ファイル（.syx）も読み込めます。

■ 動く環境
- macOS 11 以降（Apple シリコン / Intel）
- AU か VST3 のプラグインを使える DAW（Logic Pro と GarageBand は AU、Ableton Live、Cubase、Reaper などは VST3）
  DAW がなくても、Standalone 版（AD-6.app）で単体で鳴らせます。
- MIDI キーボード（なくても、画面の鍵盤や PC のキーボードで弾けます）

■ 入れ方
AD-6 は個人の無料配布のため、Apple への登録（署名と公証）をしていません。そのままでは Mac が開くのを止めるので、
「ターミナル」で制限を外してから入れます。下の「ソースと問い合わせ」の GitHub から落としたものだけにしてください。

1. DAW を終了します。
2. AD-6-@VERSION@-mac.zip をダブルクリックして展開します（自動で展開されていることもあります）。
   「AD-6 @VERSION@」というフォルダーができます。
3. 「ターミナル」を開きます（アプリケーション → ユーティリティ）。
4. 「cd」と半角の空白を打ち、「AD-6 @VERSION@」のフォルダーをターミナルの窓へドラッグして、return キーを押します。
5. 次の 5 行をまとめて貼り付け、return キーを押します。

    xattr -dr com.apple.quarantine AD-6.vst3 AD-6.component AD-6.app
    mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
    ditto AD-6.vst3 ~/Library/Audio/Plug-Ins/VST3/AD-6.vst3
    ditto AD-6.component ~/Library/Audio/Plug-Ins/Components/AD-6.component
    ls -d ~/Library/Audio/Plug-Ins/*/AD-6.*

   最後に AD-6.component と AD-6.vst3 の 2 行が出れば完了です。
6. Standalone 版を使うときは、AD-6.app を「アプリケーション」フォルダーへ移します。
7. DAW を起動します。インストゥルメント（音源）の扱いで、「Etudes ouvertes」の「AD-6」として表示されます。
   出ないときは、プラグインを探し直すか、Mac を再起動してください。

この 5 行は、AD-6 の 3 つのファイルだけから「ネットから落とした」という印を外し、プラグインを自分用の
プラグインフォルダーへ写して確かめます。Mac 全体の設定は変えず、パスワードも要りません。
「書類」フォルダーへのアクセスを聞かれたら許可してください。音色をそこに置くためです。
新しい版は、同じ手順でそのまま上から入れられます。

■ 音の出力と MIDI（Standalone 版）
ウィンドウ左上の「Options」→「Audio/MIDI Settings...」で選びます。

■ 最初に起動したとき
同梱の音色（80 音色）が、次のフォルダーの「Factory」に書き出されます。
  書類/Etudes ouvertes/AD-6/Voices/Factory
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
  - Cmd+Z / Cmd+Y: 元に戻す / やり直し
  - Esc: 開いている画面を閉じる

■ 外し方
DAW と AD-6.app を終了し、ターミナルに次の 2 行を貼り付けて return キーを押します。ゴミ箱には入らず、元に戻せません。

    rm -rf ~/Library/Audio/Plug-Ins/VST3/AD-6.vst3
    rm -rf ~/Library/Audio/Plug-Ins/Components/AD-6.component

AD-6.app は、ゴミ箱へ入れます。音色と設定は残ります。
設定も消すときは、次の 4 行も貼り付けます。

    rm -rf ~/Library/"Application Support"/"Etudes ouvertes"/AD-6
    rm -f ~/Library/"Application Support"/AD-6.settings
    rm -f ~/Library/Preferences/com.etudesouvertes.AD6.plist
    rm -rf ~/Library/"Saved Application State"/com.etudesouvertes.AD6.savedState

音色も消すときは、「書類」の「Etudes ouvertes」の中の「AD-6」フォルダーをゴミ箱へ入れます。
ご自分で保存した音色も消えるので、ご注意ください。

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
- Mac、macOS、Logic Pro、GarageBand は Apple Inc. の商標です。

==============================================================================
English
==============================================================================

AD-6 is a six-operator FM synthesizer.
Its "Bimetal" engine lets each operator switch between analog-style frequency modulation (Analog)
and the same phase modulation as the DX7 (Digital). It can also load DX7 voice files (.syx).

■ Requirements
- macOS 11 or later (Apple silicon / Intel)
- A DAW that hosts AU or VST3 plug-ins (AU for Logic Pro and GarageBand; VST3 for Ableton Live, Cubase, Reaper, etc.)
  Without a DAW, you can play it on its own with the Standalone version (AD-6.app).
- A MIDI keyboard (optional; you can also play with the on-screen keyboard or your computer keyboard)

■ Installation
AD-6 is distributed free by an individual and is not registered with Apple (not signed or notarized with a Developer ID).
macOS blocks it as it is, so you remove the block in Terminal first. Do this only with a file you downloaded from the
GitHub page under "Source code and contact".

1. Quit your DAW.
2. Double-click AD-6-@VERSION@-mac.zip to extract it (this may have happened automatically).
   You get a folder named "AD-6 @VERSION@".
3. Open Terminal (Applications -> Utilities).
4. Type "cd" and a space, drag the "AD-6 @VERSION@" folder onto the Terminal window, and press Return.
5. Paste these five lines together and press Return.

    xattr -dr com.apple.quarantine AD-6.vst3 AD-6.component AD-6.app
    mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
    ditto AD-6.vst3 ~/Library/Audio/Plug-Ins/VST3/AD-6.vst3
    ditto AD-6.component ~/Library/Audio/Plug-Ins/Components/AD-6.component
    ls -d ~/Library/Audio/Plug-Ins/*/AD-6.*

   It is done when the last two lines show AD-6.component and AD-6.vst3.
6. To use the Standalone version, move AD-6.app to your Applications folder.
7. Start your DAW. It appears as an instrument: "AD-6" by "Etudes ouvertes".
   If it does not, rescan plug-ins or restart your Mac.

The five lines remove the "downloaded from the internet" mark from the three AD-6 files only, copy the plug-ins to your
own plug-in folder, and list them. They do not change any Mac-wide setting and need no password.
If macOS asks for access to your Documents folder, allow it; your voices are kept there.
Install a new version over the old one with the same steps.

■ Audio output and MIDI (Standalone)
Choose them under "Options" -> "Audio/MIDI Settings..." at the top left of the window.

■ First launch
The bundled voices (80) are written to the "Factory" folder here:
  Documents/Etudes ouvertes/AD-6/Voices/Factory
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
  - Cmd+Z / Cmd+Y: undo / redo
  - Esc: close the open dialog

■ Uninstalling
Quit your DAW and AD-6.app, paste these two lines into Terminal and press Return. The files do not go to the Trash and
cannot be restored.

    rm -rf ~/Library/Audio/Plug-Ins/VST3/AD-6.vst3
    rm -rf ~/Library/Audio/Plug-Ins/Components/AD-6.component

Move AD-6.app to the Trash. Your voices and settings are kept.
To remove the settings too, paste these four lines.

    rm -rf ~/Library/"Application Support"/"Etudes ouvertes"/AD-6
    rm -f ~/Library/"Application Support"/AD-6.settings
    rm -f ~/Library/Preferences/com.etudesouvertes.AD6.plist
    rm -rf ~/Library/"Saved Application State"/com.etudesouvertes.AD6.savedState

To remove the voices too, move the "AD-6" folder inside "Etudes ouvertes" in your Documents folder to the Trash.
Note that this also deletes voices you saved yourself.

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
- Mac, macOS, Logic Pro and GarageBand are trademarks of Apple Inc.
