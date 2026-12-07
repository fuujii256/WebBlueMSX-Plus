# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
"""Copy publishable cartridges and write a link catalog for GitHub Pages."""
from html import escape
from pathlib import Path
from shutil import copyfile
from urllib.parse import quote, urlencode


def package(source, dist):
    catalog = dist / "games"
    catalog.mkdir(parents=True, exist_ok=True)
    entries = []
    for rom in sorted(source.iterdir()):
        if rom.is_symlink() or not rom.is_file() or rom.suffix.lower() not in {".rom", ".mx1", ".mx2"}:
            continue
        if not rom.stat().st_size:
            raise ValueError(f"空の ROM ファイルです: {rom.name}")
        destination = catalog / rom.name
        if rom.resolve() != destination.resolve():
            copyfile(rom, destination)
        media = "games/" + quote(rom.name, safe="")
        href = "../?" + urlencode({"rom": media})
        entries.append(f'<li><a href="{escape(href)}">{escape(rom.name)}</a></li>')
    content = "<ul>" + "\n".join(entries) + "</ul>" if entries else "<p>公開中のゲームはありません。</p>"
    (catalog / "index.html").write_text(
        '<!doctype html><html lang="ja"><meta charset="utf-8">'
        '<meta name="viewport" content="width=device-width, initial-scale=1">'
        '<title>公開ゲーム | webBlueMSX+</title><main><h1>公開ゲーム</h1>'
        '<p>ゲーム名を選んでプレイできます。リンク先の URL を SNS で共有できます。</p>'
        + content
        + '<h2>利用条件</h2><p>ゲーム ROM の著作権は各作者に帰属します。'
        'プレイと実況（配信・録画・スクリーンショットの公開を含む）は自由です。'
        'ROM ファイルの再配布は禁止します。</p>'
        '<p>プレイヤー（webBlueMSX+）は GPL-2.0-or-later のフリーソフトウェアです。'
        'ライセンスはゲームには適用されません。<a href="../licenses/">ライセンス</a></p>'
        '<p><a href="../">エミュレータを開く</a></p></main></html>',
        encoding="utf-8",
    )


if __name__ == "__main__":
    root = Path(__file__).resolve().parents[1]
    package(root / "games", root / "dist")
