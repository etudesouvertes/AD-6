# 借りた Mac で AD-6 を試す手順

試しの版なので、Apple の署名と公証はまだありません。配布には使いません。
所要時間の目安は、入れるのに 10 分、確かめるのに 30〜60 分、消すのに 5 分です。

## 用意するもの

- `mac-trial.zip`（USB メモリーなどで持って行く。GitHub から落とすにはログインが必要）
- macOS 11 以降の Mac と、Logic Pro または GarageBand
- Mac の持ち主の了解（プラグインを入れること、ターミナルを使うこと）
- あれば MIDI キーボード

先に、その Mac に AD-6 が入っていないことを持ち主に確かめます。入っている場合は、上書きや削除をしてしまうので始めないでください。

## 1. 入れる

1. `mac-trial.zip` をダブルクリックし、中の `trial` フォルダーにある `AD-6-mac-trial.zip` もダブルクリックします。`AD-6 Mac trial` というフォルダーができます。
2. Logic Pro や GarageBand を終了します。
3. 「ターミナル」を開きます（アプリケーション → ユーティリティ）。
4. `cd` と半角の空白を打ち、`AD-6 Mac trial` フォルダーをターミナルの窓へドラッグして、return を押します。
5. 次の行をまとめて貼り付け、return を押します。

```sh
xattr -dr com.apple.quarantine AD-6.vst3 AD-6.component AD-6.app
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
ditto AD-6.vst3 ~/Library/Audio/Plug-Ins/VST3/AD-6.vst3
ditto AD-6.component ~/Library/Audio/Plug-Ins/Components/AD-6.component
ls -d ~/Library/Audio/Plug-Ins/*/AD-6.*
```

最後に `AD-6.component` と `AD-6.vst3` の 2 行が出れば完了です。
1 行目は、「開発元を確認できない」という制限を AD-6 の 3 つだけ外すものです。Mac 全体の設定は変わりません。

6. Logic Pro か GarageBand を開き、ソフトウェア音源のトラックの音源に **AU 音源 → Etudes ouvertes → AD-6** を選びます。一覧に出ないときは、Mac を再起動してから見直します。

「書類」フォルダーへのアクセスを聞かれたら許可します。音色を `書類/Etudes ouvertes/AD-6` に置くためです。

## 2. 確かめる

おかしいところがあれば、画面の写真（shift + command + 4）と、何をしたときかを残してください。

**Logic Pro / GarageBand**

- [ ] 画面が開き、鍵盤を弾くと音が出る
- [ ] Library で音色を切り替えると、音も変わる
- [ ] つまみを上下にドラッグして動かせる。値のダブルクリックや入力も変ではない
- [ ] 右上の倍率と、右下の角のドラッグで大きさを変えられ、文字がぼけない
- [ ] JA / EN を切り替えても、文字が切れたり重なったりしない
- [ ] つまみにマウスを乗せると説明が出て、文字が読める
- [ ] つまみを動かしたあと、Undo ボタンで戻る。command + Z も試す（DAW の取り消しが働くこともあるので、どちらが戻ったかを書き残す）
- [ ] Save As で音色を保存でき、一覧に出る
- [ ] About のリンクと「開く」が動く
- [ ] リバーブのある音色で鍵盤を離すと、余韻が自然に消える。バイパスを入れ切りしても固まらない
- [ ] プロジェクトを保存して DAW を開き直すと、音色と画面の大きさが戻る
- [ ] 書き出し（バウンス）した音が、弾いたときと同じに聞こえる
- [ ] トラックを 4 つほどに増やしても、音が途切れない

**AD-6.app（DAW なしで動くもの）**

- [ ] `AD-6 Mac trial` フォルダーの `AD-6.app` が開き、音が出る
- [ ] Options の Audio/MIDI Settings で、出力先と MIDI キーボードを選べる
- [ ] パソコンのキーボード（Z の段など）で弾ける

あとで分かるように、Mac の機種、macOS の版、DAW の名前と版も書き残してください。

## 3. 消す

作った音色やプロジェクトを残したいときは、**先に** USB メモリーへ写します。音色は `書類/Etudes ouvertes/AD-6/Voices` にあります。

DAW と AD-6.app を終了してから、ターミナルに貼り付けて return を押します。消すのは AD-6 が作ったものだけですが、ゴミ箱には入らず、元に戻せません。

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
残りは手で、`mac-trial.zip`、広げたフォルダー、試しに作ったプロジェクトをゴミ箱へ入れます。
