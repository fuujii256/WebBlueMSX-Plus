# webBlueMSX+ Ver0.1.1β

blueMSX+（Hesoten氏フォーク）をブラウザで動くWebアプリ化するプロジェクト。blueMSX+ を改変した非公式版です。
blueMSX

ソースコードの公開先: https://github.com/fuujii256/WebBlueMSX-Plus （GPL-2.0-or-later。詳しくは「[ライセンス](#ライセンス)」）

## ROM を公開して SNS で共有する

### VNStudio と同じ操作で作品のトップ URL を発行する

Windows で `PublishGame.cmd` をダブルクリックし、ROM を選んで公開先と作者名（著作権者として利用条件に表示する名前）を入力します。`https://github.com/ユーザー名/作品名` と `https://ユーザー名.github.io/作品名/` のどちらも指定できます。自分のアカウントで未作成のリポジトリを指定すると、新しい公開リポジトリを作成します。作品ごとに別の名前を使ってください。

公開が終わると作品のトップ URL がクリップボードに入ります。SNS でこの URL を開くと、その作品の ROM が自動で起動します。同じ公開先を再指定するとゲームを更新できます。初回は空か README などだけのリポジトリを指定してください。

作品の公開先には、ゲームの利用条件「プレイと実況（配信・録画・スクリーンショットの公開を含む）は自由、ROM ファイルの再配布は禁止」を `GAME-TERMS.md` に書き、作品ページの下部にも表示します。README.md は、無いか 1 行だけの場合と、このツールが書いたものの場合に作品の説明と利用条件で置き換えます。自分で書いた README は残します。プレイヤーのライセンス表示（`licenses/`、`PLAYER-SOURCE.md`）と対応ソースの ZIP（`player-source.zip`）も一緒に配置します。

プレイヤーと対応ソースは公開済みの固定バージョンから取得し、GitHub API で配置します。利用者によるビルドは不要です。認証は既存の Git Credential Manager、または GitHub トークンを利用します。既存リポジトリ用の細粒度トークンには Contents と Pages の書き込み権限が必要です。配布者が自分の GitHub OAuth App の Device Flow を有効にし、環境変数 `WEBBLUEMSX_CLIENT_ID` にクライアント ID を設定すると、VNStudio と同様にブラウザで確認コードを入力して認証できます。

### Windows から公開専用リポジトリを自動作成する

Git Credential Manager で GitHub にサインインして、プロジェクトのルートで次を実行します。

```powershell
.\tools\publish-pages.ps1
```

自分のアカウントに公開リポジトリ `webBlueMSX-games` を作成し、URL を表示します。2 回目以降は作成済みの公開先を取得します。任意の名前にするには `-Repository 名前` を指定してください。同名の別用途のリポジトリがある場合は処理を停止します。

公開するときは `make all` で生成した `dist/`、Git、Python 3 が必要です。次のコマンドは、指定した ROM、プレイヤー、ライセンス表示、対応ソース一式の ZIP（blueMSX+ 本体のソースを含む）を公開先に送信し、Pages のデプロイ完了後に SNS 用 URL を表示します。先に、同じコミットのソースを公開リポジトリ WebBlueMSX-Plus に送ります。公開するファイルに未コミットの変更があると止まります。

```powershell
.\tools\publish-pages.ps1 -Rom 'D:\Games\my-game.rom'
```

ROM を付けずにプレイヤーを公開するには `-PlayerOnly` を指定します。過去に公開したゲームは一覧に残ります。

## 目的

- VNStudio／RetroGCStudioのMSXランタイム（V9968）のPreviewをブラウザで確認できるようにする
- SNSにURLを貼るだけで、インストール不要でゲームを試遊してもらえる形にする

既定マシン構成は turbo R（C-BIOS）＋V9968カートリッジ（スロット2、4MB VRAM＋geo3d）。ホスティングはGitHub Pages想定。

## 現在の状態

**UI・表示レイアウト改善**（2026-12-08）

- フルスクリーン時やウィンドウ表示時にキャンバスが小さく表示される問題（整数倍スケーリングによる切り捨て）を解消。整数倍固定を撤廃し、アスペクト比を維持したまま表示領域いっぱいに拡大するよう `web/index.html` の `fitCanvas()` を改修した。
- 非整数拡大時でもドットをくっきり見せるため、CSS の `image-rendering: pixelated`（`crisp-edges` フォールバック付き）を維持しつつ、`window.devicePixelRatio` を考慮して物理ピクセル境界に揃える計算を追加し、高 DPI／OS 拡大率環境でのサブピクセル滲みを抑制した。また `ResizeObserver` によるサイズ追従を追加した。
- プレイ中・フルスクリーン時の視認性向上のため、キャンバスフォーカス時の枠線（`canvas#canvas:focus` の `outline`）を非表示化し、ヘッダーのタイトルテキスト（`webBlueMSX+ Ver0.1.1β V9968対応MSXエミュレータ`）を削除した。

**Phase 2: V9968カートリッジを既定構成に**（2026-12-06）

- デスクトップ版blueMSX+のV9968挿入はマシン定義XMLのデバイスではなく、カートリッジ種別 `ROM_V9968CART`（メニューの Insert Special → VDP cartridge → V9968 cartridge）として実装されている。Web版では起動前に `properties->media.carts[1]` へ同種別をプリセットする方式を採用した。再起動のたびに再挿入され、スロット1はユーザーのゲームROM用に空く。`?v9968=0` で無効化できる。
- V9968は第2VDPとしてI/Oポート 88h–8Dh／8Fh に応答し、geo3dも含む。VRAMは256KB×16バンク＝4MB（R#28でCPUアクセスバンク、R#29で表示／スプライトバンク、R#30でコマンドバンクを選択）。
- 映像提示: 512幅モード（SCREEN 7等）はフレームバッファ上272幅＋doubleWidthラインとして表され、`videoRender` が640×480テクスチャ内に展開する。インターレース等の縦長フレームはzoom 1にフォールバックし、doubleWidthライン分のピッチを確保する。
- シェルの受け付け拡張子をコア対応範囲に拡大: `.rom` `.mx1` `.mx2` `.zip` `.dsk` `.di1` `.di2` `.cas`。

**Phase 1: 起動するWeb版がビルド可能**（2026-12-06）

- blueMSX+本体はgit submodule `external/blueMSX-plus` として取り込み、v3.2.0-alpha（コミット `62368a3`）に固定。コアへの最小修正は `patches/*.patch` に分離し、ビルド時に `tools/apply_patches.sh` が適用する（submodule自体は無改変のまま再現可能）。
- Emscriptenプラットフォーム層を新規実装（`src/platform/`）。旧SDL 1.2層は使わない。
  - 映像: SDL2ストリーミングテクスチャ→canvas（320×240論理画面を2倍、アスペクト比維持の画面フィット拡大とドット鮮鋭化はシェル側CSS・JS）
  - 音声: ミキサの書き込みコールバック→リングバッファ→SDL2オーディオ（WebAudio）
  - 入力: SDL2キーボード（MSX配列マッピング）＋ゲームパッド。矢印キー／スペースはジョイスティック1にも二重マッピング
  - ファイル: MEMFSに既定マシン（MSXturboR - C-BIOS）・共有ROM・ROMデータベースをプリロード
- 単一スレッド駆動: コアの `SINGLE_THREADED` 経路＋Asyncify。`boardRun()` のブロッキングループは `WaitForSync`→`archEventWait()` でWASMスタックをサスペンドしてブラウザに譲る。GitHub PagesはCOOP/COEPヘッダを設定できずpthreadsが使えないため、この方式を採用（詳細は [docs/phase0-spike-report.md](docs/phase0-spike-report.md)）。
- JSシェル `web/index.html`: クリックで開始（音声アンロック）、ROM/DISK/CASのドラッグ＆ドロップ・ファイル選択、`?rom=<url>` 自動ロード、全画面ボタン。外部リソースなしの単一ファイル。
- スタブ（明示的に未実装）: `src/platform/arch_stubs.c` に集約 — デスクトップダイアログ／メニュー／テーマ、CD-ROM、イーサネット、MIDI、プリンタ、UART、ビデオ入力、画面キャプチャ／録画。デバッグトレース（`debug_trace_stubs.c`）も無効化スタブ。マウス／ライトガン、キーコンフィグUIも未実装。

### 検証済み（ヘッドレス、Node）

実ブラウザが無い環境のため、同一オブジェクトをNode向けにリンクし（`make node-test`、SDL映像／音声／入力は `WEBMSX_HEADLESS=1` でバイパスしフレームバッファを直接レンダリング）、以下を確認した:

- WASMがインスタンス化し、turbo R（C-BIOS）マシンが作成・起動する
- フレームが出力され、C-BIOS起動画面でチェックサムが安定する（272×240、約54fps提示、Nodeのタイマ粒度依存）
- ミキサが音声サンプルを継続生成する（44100Hzステレオ換算でほぼ実時間）
- 自作テストROM（32KB、VDPレジスタ書き込み＋無限ループ）を `webInsertMedia()` 経由で挿入すると再起動してROMが実行され、画面チェックサムが変化する（ドラッグ＆ドロップと同じ経路）
- V9968プローブROM（`make v9968-test`、自作）: P#4（8Ch）応答とアンロック状態、S#1 ID＝06h（V9968ネイティブモード）、VRAMバンク0／1／15のマーカー独立性（4MB全域が実在しエイリアスしない）、SCREEN 7パターン描画後のバンク15再確認、を全て通過した場合のみV9968表示を有効化する。既定構成では `shownMode=7` の安定フレームと多色バンドパターンが提示フレームに現れ、映像ソースが第2VDPへ切り替わることを確認。`WEBMSX_NO_V9968=1` の対照実行では同じROMが「カートリッジ無し」経路（暗赤色マーカー）に入ることも確認。geo3dとV9968コマンドエンジンは未検証。

### 実ブラウザでの確認状況

Chrome で確認済み（Ver0.1.1β）:

- Canvas描画と画面表示（共有リンクからゲーム画面まで起動）
- WebAudioの発音とクリック開始でのアンロック（自作テストROMで音程・連続性を計測）
- キーボード入力、ゲームパッド入力（仮想標準パッド）
- フレームペーシング（表示リフレッシュへの同期を計測）

## ビルドと実行

前提: emsdk（Emscripten 7.0.3で確認）を有効化し `emcc` がPATHにあること。

```sh
git clone --recurse-submodules https://github.com/fuujii256/WebBlueMSX-Plus.git
cd WebBlueMSX-Plus
make            # dist/ に index.html + bluemsx.js/.wasm/.data を生成
make serve      # http://localhost:8000 で配信
make node-test  # Nodeヘッドレス起動チェック（フレームチェックサム表示）
make v9968-test # V9968プローブROMによるヘッドレス検証（既定構成＋対照実行）
```

Windows では `StartWebBlueMSX.bat` をダブルクリックすると、ビルド済みの `dist/` をこの PC 内だけで配信してブラウザで開きます。ROM・ディスク・テープのファイルを bat にドラッグ＆ドロップすると、そのファイルを挿入した状態で起動します。ファイルは読み込みのたびに読み直すので、ROM を作り直したらページを再読み込みしてください。Python 3 が必要です。ポート 8765 が使用中なら空きポートを使います。

ローカルでも `python3 tools/package_games.py` で公開用 ROM とゲーム一覧を `dist/games/` に生成できます。

## ドキュメント

- 実装計画: [docs/implementation-plan.md](docs/implementation-plan.md)
- Phase 0スパイク報告: [docs/phase0-spike-report.md](docs/phase0-spike-report.md)

## 謝辞
この「blueMSX」という素晴らしいエミュレータを開発された、Daniel Vik さん、また、オリジナルのblueMSXの開発チームの方々およびコントリビューターの皆様に深く感謝いたします。
また、「V9968」の開発者HRA!さん、「blueMSX+」の開発者Hesotenさん の精力的な活動からも、いつも活力をいただいており、大変感謝いたしております。

## ライセンス

このプロジェクトで書いたコード（`src/`、`web/`、`tools/`、`patches/`、`Makefile` など）は **GPL-2.0-or-later** で公開しています。条文は [LICENSE](LICENSE) にあります。各ファイルの先頭に `SPDX-License-Identifier` を記載しています。

- エミュレータ本体: blueMSX+ v3.2.0-alpha（https://github.com/Hesoten/blueMSX-plus 、コミット `62368a3`）。大半のファイルが GPL-2.0-or-later です（`external/blueMSX-plus/blueMSX/license.txt`）。本体のファイルは書き換えず、変更はすべて `patches/` にあります。パッチで変更したファイルには、変更者と日付を書いた注記を加えています。
- 同梱物: ビルドしたプレイヤーには C-BIOS（BSD 2 条項）、KANJI.rom（パブリックドメイン、Sony の許諾、Apache 2.0）、OPLL 音色データ（CC BY-SA）、Emscripten のランタイム（MIT など）、SDL2（zlib）などが含まれます。必要な表示は [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt) に原文のまま収録しています。プレイヤーの画面下部から開ける `licenses/` ページにも配置します。実機の BIOS とゲーム ROM は同梱しません。
- 対応ソース: プレイヤーを公開するときは、ソース一式の ZIP（`tools/public_source.py zip`、blueMSX+ 本体のソースを含む）をプレイヤーと同じ場所に置きます。ソースの公開は `python tools/public_source.py publish` で行います。公開するのは `tools/public-paths.txt` に挙げたファイルだけです。開発用の作業記録と非公開の履歴は含めません。
- ゲーム ROM: プレイヤーとは別の著作物で、プレイヤーのライセンスは及びません。このプロジェクトのツールで公開する作品の利用条件は「プレイと実況は自由、ROM ファイルの再配布は禁止」です。
- 商標: MSX は MSX Licensing Corporation の商標です。
