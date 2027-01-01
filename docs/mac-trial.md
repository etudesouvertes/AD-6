# AD-6 Mac 版の試用のお願い

AD-6 は、シンセサイザーのプラグインです。Windows 版は公開していますが、Mac 版は試作の段階で、まだ実際の Mac で人が使ったことがありません。動くかどうかを見ていただけると助かります。

- **必要なもの**：macOS 11 以降の Mac。Logic Pro、GarageBand などの DAW があると助かりますが、なくても試せます
- **時間の目安**：入れるのに 10 分、確かめるのに 15 分、消すのに 5 分
- 途中でやめても、全部の項目を見なくても構いません。書いてある通りに進まないときは、そこで止めて知らせてください

## 1. 入れる

Apple の署名がまだない試作版なので、そのままでは Mac が開くのを止めます。そのため「ターミナル」を使います。

1. 大事な作業のプロジェクトは保存し、DAW を終了します。
2. 届いた `AD-6-mac-trial.zip` をダブルクリックします。`AD-6 Mac trial` というフォルダーができます（自動で広がっていることもあります）。
3. 「ターミナル」を開きます（アプリケーション → ユーティリティ）。
4. `cd` と半角の空白を打ち、`AD-6 Mac trial` フォルダーをターミナルの窓へドラッグして、return キーを押します。
5. 次の 5 行をまとめて貼り付け、return キーを押します。

```sh
xattr -dr com.apple.quarantine AD-6.vst3 AD-6.component AD-6.app
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
ditto AD-6.vst3 ~/Library/Audio/Plug-Ins/VST3/AD-6.vst3
ditto AD-6.component ~/Library/Audio/Plug-Ins/Components/AD-6.component
ls -d ~/Library/Audio/Plug-Ins/*/AD-6.*
```

最後に `AD-6.component` と `AD-6.vst3` の 2 行が出れば完了です。

この 5 行がすること：1 行目は「開発元を確認できない」という制限を、AD-6 の 3 つのファイルだけ外します。残りは、プラグインを自分用のプラグインフォルダーへ写して確かめます。Mac 全体の設定は変えず、パスワードも要りません。

「書類」フォルダーへのアクセスを聞かれたら許可してください。音色を `書類/Etudes ouvertes/AD-6` に置くためです。

## 2. 確かめる

最初は音量を下げておいてください。

**DAW がある場合**：新しいプロジェクトで音源のトラックを作り、音源に AD-6 を選びます（Logic Pro では AU 音源 → Etudes ouvertes → AD-6）。一覧に出ないときは、Mac を再起動してみてください。

**DAW がない場合**：`AD-6 Mac trial` フォルダーの `AD-6.app` を開きます。音が出ないときは、Options の Audio/MIDI Settings で出力先を選びます。

まず、この 6 つをお願いします。

1. 画面が開き、画面の鍵盤をクリックすると音が出る
2. Library で音色を切り替えると、音も変わる
3. つまみをドラッグして動かせる
4. 右下の角をドラッグして、画面の大きさを変えられる
5. 文字が切れたり、重なったり、ぼけたりしていない（右上の JA / EN で日本語と英語を切り替えられます）
6. DAW の場合、プロジェクトを保存して開き直すと、同じ音色に戻る

余裕があれば、こちらもお願いします。

7. つまみを動かしたあと、Undo ボタンで戻る
8. つまみにマウスを乗せると、説明が出る
9. Save As で音色を保存でき、Library に出る
10. About のリンクが開く
11. MIDI キーボードで弾ける
12. トラックを 4 つほどに増やしても音が途切れず、バイパスを入れ切りしても固まらない

## 3. 知らせる

メールの返信で、次のことを教えてください。分かる範囲で構いません。

```text
Mac の機種（例: MacBook Air M2）:
macOS の版:
DAW の名前と版（なければ「AD-6.app だけ」）:
入れるとき: うまくいった / 困った（どこで:            ）
1〜6 でだめだった番号:
7〜12 でだめだった番号（試したものだけ）:
気づいたこと:
```

機種と macOS の版は、画面左上のリンゴのマーク →「この Mac について」で分かります（シリアル番号は不要です）。
おかしいところは、画面の写真（shift + command + 4 を押して範囲をドラッグ）があると助かります。

## 4. 消す

自分で作った音色を残したいときは、先に `書類/Etudes ouvertes/AD-6/Voices` から別の場所へ写してください。

DAW と AD-6.app を終了し、ターミナルに次をまとめて貼り付けて return キーを押します。消えるのは AD-6 のファイルだけですが、ゴミ箱には入らず、元に戻せません。

```sh
rm -rf ~/Library/Audio/Plug-Ins/VST3/AD-6.vst3
rm -rf ~/Library/Audio/Plug-Ins/Components/AD-6.component
rm -rf ~/Documents/"Etudes ouvertes"/AD-6
rm -rf ~/Library/"Application Support"/"Etudes ouvertes"/AD-6
rm -f ~/Library/"Application Support"/AD-6.settings
rm -f ~/Library/Preferences/com.etudesouvertes.AD6.plist
rm -rf ~/Library/"Saved Application State"/com.etudesouvertes.AD6.savedState
rmdir ~/Documents/"Etudes ouvertes" ~/Library/"Application Support"/"Etudes ouvertes" 2>/dev/null
ls -d ~/Library/Audio/Plug-Ins/*/AD-6.*
```

最後に `No such file or directory` か `no matches found` と出れば、プラグインは消えています。
届いた zip、`AD-6 Mac trial` フォルダー、試しに作ったプロジェクトは、ゴミ箱へ入れてください。

---

AD-6 はフリーソフトウェア（GNU AGPL v3）で、無保証です。この試作版のソースコードは <https://github.com/etudesouvertes/AD-6/tree/mac/trial> にあります。
