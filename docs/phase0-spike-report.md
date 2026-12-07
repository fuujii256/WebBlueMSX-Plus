# Phase 0 スパイク報告 — blueMSX+ Web版

実施日: 2026-12-06
対象: Hesoten/blueMSX-plus tag v3.2.0-alpha（commit 62368a3）
環境: Emscripten 7.0.3（emsdk latest、~/workspace/emsdk に導入）

## 結論

**ルートA（blueMSX+コアのEmscripten化）で進めることを推奨する。**

- コア379ファイル中、**350ファイル（92%）がフラグ調整のみでコンパイル可能**。残り29ファイルも小規模修正か除外で対応できる
- V9968を含むVideoChipsはGeo3D.cpp（例外有効化で対応可）を除き全てコンパイル通過
- 最大の山はコンパイルではなく、**プラットフォーム層の新規実装**と**スレッドモデルの変換**（後述）。どちらも方針は立てられる
- ルートB（libretroコアへのV9968移植）は、VDP周りの世代差が大きすぎて割に合わない

## 1. コアのコンパイル可否

MSVCプロジェクト（Make/msvc2022/blueMSX.vcxproj）のソース一覧455ファイルから、Win32プラットフォーム層（70）とImGui（6）を除いた**379ファイル**を対象に、emcc/em++でオブジェクトファイルへのコンパイルを試行した（再現スクリプト: `tools/probe_core_compile.py`）。

| 条件 | コンパイル成功 |
|---|---|
| そのまま（定義はRelease構成からWIN32/WINDOWSを除いたもの） | 170 / 379（45%） |
| 寛容フラグ追加（下記） | **350 / 379（92%）** |

### 失敗の内訳（そのままの場合、209ファイル）

| 分類 | 件数 | 対応 |
|---|---|---|
| 関数ポインタ型の不一致（`void (*)(void*)` へ `void (*)(R800*)` を代入等） | 170 | clangが既定でエラーにするMSVC許容コード。`-Wno-error=incompatible-function-pointer-types` で警告化。引数はポインタ同士で表現が同じためWASMでも実害なし見込み |
| C++ `byte` の曖昧参照（std::byteとtypedefの衝突） | 12 | OpenMsx*.h 数ファイルのtypedef修正で解消 |
| windows.h / basetsd.h / process.h 参照 | 9 | 後述。多くは除外可能 |
| MSVC固有関数（`_stricmp`, `_strdup` 等）の暗黙宣言 | 約10 | 互換シムヘッダで一括対応 |
| ファイル名の大文字小文字不一致（`romMapperSvi328rs232.c`→実体は`Rs232`、`YM2151.c`→`ym2151.c`） | 2 | パス修正のみ |
| その他（Geo3D.cppの例外使用、`<string>` include漏れ等） | 数件 | 個別に小修正 |

### 寛容フラグ後の残り29ファイル

- **除外で対応可**: Theme（デスクトップUI、3）、GameReader/msxgr（実機ハード連携、2）、Unzip/iowin32（Win32用バックエンド、1）、DebugTrace（1）
- **要判断**: Control配下3ファイル（ControlClient/ControlPath/ControlScreen）。Controlは外部制御API層で、Web版MVPでは層ごと外せる可能性があるが、コアからの参照範囲はPhase 1で確認
- **小修正**: `byte`曖昧12（ヘッダ数点）、Geo3D.cpp（`-fexceptions` 有効化）、PacketFileSystem（`strcmpnocase.h`→`StrcmpNoCase.h` のケース修正）、VeryTinyXpath（include追加）、Actions.c（シムで解消）、Y8950MultiBackend（atomic比較の小修正）、ケース不一致2

つまり**コアのソース修正は「互換シム＋ヘッダ数点＋個別小修正」の規模**で、移植の主戦場ではない。

## 2. プラットフォーム層（Arch API）

コアとプラットフォームの境界は `Src/Arch/*.h` に集約されている（**198関数**）。Win32層は194関数を実装。

既存のSDL層（`Src/Sdl`）は:
- SDL 1.2時代のコード（2008年、`SDL_SetVideoMode` 使用）
- Arch APIのうち147関数を実装、**51関数が未実装**（archBitmap系、キャプチャ/録画、ダイアログ/通知、DirDisk確認系など。多くはWeb版ではスタブ化可能だが、archBitmap系・archPumpEmuDisplay・archSemaphoreWaitTimeout・archMemoryBarrierは実実装が要る）

**判断: SDL層の「修理」ではなく、Emscripten向けプラットフォーム層を新規に書く方が速くて確実。** SDL層は各関数の意味論のリファレンスとして使う。映像（Canvas転送）・音声（WebAudio）・入力（キーボード/Gamepad）・ファイル（MEMFS）・タイマを実装し、ダイアログ/メニュー/通知/プリンタ/CD-ROM等はスタブ化する。

## 3. スレッドモデル（最大の設計判断）

エミュレータは専用スレッドで動き（`Emulator.c` の `emulatorThread` → `boardRun()` がブロッキングループ、`WaitForSync` コールバックで同期）、セマフォ/イベントでUIスレッドと連携する。

Webでの選択肢:
1. **Asyncify（推奨）**: `WaitForSync` を中断点としてWASMスタックをサスペンド/レジュームし、単一スレッドでrequestAnimationFrame駆動にする。ブロッキングループを持つエミュレータ移植の定石。代償はバイナリサイズ増と若干の性能低下
2. pthreads: SharedArrayBuffer必須でCOOP/COEPヘッダが要る。**GitHub Pagesはカスタムヘッダを設定できない**ため、coi-serviceworker等の回避策が必要になり、SNS共有リンクとしての確実性が下がる
3. boardRunの状態機械化: 最も綺麗だがコアへの侵襲が大きく、upstream追随が困難になる

→ **Asyncify＋単一スレッド**を前提にPhase 1を設計する。セマフォ類は単一スレッド前提の簡易実装（no-op寄り）で置き換える。

## 4. ルートB（libretroコアへのV9968移植）との比較

blueMSX-libretroを実際に取得して確認した:
- Makefileにemscriptenプラットフォームがあり、Webビルド実績はある
- しかしV9968/Geo3D/V9990は一切含まれていない
- VDP.cは libretro版2,308行 vs blueMSX+版5,187行、V9938.cは1,378行 vs 2,742行と、**VDP周りが2倍以上に育っている**。V9968移植は実質「新しいVDP一式の移植」になり、FrameBuffer/VideoManager/Board/マシン定義まで波及する
- blueMSX+側の音声改善等も入らず、今後のblueMSX+更新にも追随できない

→ ルートBは「土台は動くが肝心のV9968移植が重く、将来性もない」。**ルートAを推奨**。

## 5. その他の確認事項

- **マシン構成**: `ReleaseFiles/Machines/MSXturboR - C-BIOS` が同梱されている。既定構成（turbo R C-BIOS＋V9968）の材料は揃っている。V9968カートリッジ挿入はマシン定義XML側の記述方法をPhase 1〜2で確認
- **C++20**: MSVCプロジェクトはstdcpp20。em++でも `-std=c++20` で問題なし
- **例外**: Geo3D.cppがtry/catchを使用。Emscriptenの例外有効化（Wasm EH）で対応。対応ブラウザ範囲はPhase 1で確認
- **emsdk導入時の注意**: root環境ではtarの所有者保持で失敗するため `TAR_OPTIONS=--no-same-owner` が必要だった（このVM固有）

## 6. 工数感と次フェーズ

- Phase 1（起動する最小Web版）の主作業は、コア修正ではなく **(a) Emscripten向けプラットフォーム層の新規実装、(b) Asyncifyによる駆動方式、(c) JSシェル（Canvas/WebAudio/入力/ファイル読み込み）** の3点
- コア側の修正量は小さいため、blueMSX+の更新追随（フォークとして差分を保つ）も現実的
- 未検証のまま残るリスク: Asyncify適用時の性能（turbo R＋V9968の負荷）、音声レイテンシ、マシン定義XML＋C-BIOS ROM群の仮想FS展開、Control層の除外可否

次はPhase 1として、プラットフォーム層の骨格＋Asyncify駆動でC-BIOSマシンが起動し画面が出るところまでを目標にする。
