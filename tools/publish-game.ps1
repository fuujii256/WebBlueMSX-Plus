# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
param([string]$Rom, [string]$Destination, [string]$Author, [switch]$NoClipboard)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName Microsoft.VisualBasic
function Parse-Destination([string]$value) {
    $value = $value.Trim().TrimEnd('/')
    # Accept http/https, an optional www., and trailing path/query/fragment
    # (e.g. a URL copied from the repo's Settings or Pages screen).
    if ($value -match '^(?:https?://)?(?:www\.)?github\.com/(?<owner>[\w-]+)/(?<repo>[\w.-]+?)(?:\.git)?(?:[/?#].*)?$' -or
        $value -match '^(?:https?://)?(?<owner>[\w-]+)\.github\.io/(?<repo>[\w.-]+?)(?:[/?#].*)?$') {
        $owner = $Matches.owner
        $name = $Matches.repo -replace '\.git$',''
        if ($name -notmatch '^[A-Za-z0-9_-][A-Za-z0-9._-]*$') { throw "Invalid repository name: $name" }
        return "$owner/$name"
    }
    # A bare repository name (e.g. KYOUKA_MSX_Trial) is created under the
    # signed-in account; the owner is filled in after sign-in. GitHub repo
    # names are ASCII only, so non-ASCII (e.g. Japanese) is rejected here
    # with a clear message instead of a confusing API error later.
    if ($value -match '^[A-Za-z0-9_-][A-Za-z0-9._-]*$') { return $value }
    throw "Enter a repository name, a GitHub repository URL, or a github.io Pages URL (got: '$value')."
}
function Request($path, $method='Get', $data=$null) {
    $argsMap = @{Uri="https://api.github.com$path"; Method=$method; Headers=$headers}
    if ($null -ne $data) {
        $argsMap.ContentType = 'application/json; charset=utf-8'
        $argsMap.Body = [Text.Encoding]::UTF8.GetBytes(($data | ConvertTo-Json -Depth 10 -Compress))
    }
    Invoke-RestMethod @argsMap
}
function Find-Resource($path) {
    try { Request $path } catch { if ($_.Exception.Response.StatusCode.value__ -ne 404) { throw } }
}
function Get-GitCredential {
    # Feed git from a file: a PowerShell pipe can prepend a UTF-8 BOM (UTF-8
    # console or profile $OutputEncoding), which git credential rejects.
    $request = [IO.Path]::GetTempFileName()
    try {
        [IO.File]::WriteAllText($request, "protocol=https`nhost=github.com`n`n", [Text.Encoding]::ASCII)
        cmd.exe /d /c "git.exe credential fill < `"$request`""
    } finally { Remove-Item -LiteralPath $request -Force }
}
function Sign-In {
    if ($env:WEBBLUEMSX_CLIENT_ID) {
        $app = $env:WEBBLUEMSX_CLIENT_ID
        $device = Invoke-RestMethod https://github.com/login/device/code -Method Post -Headers @{Accept='application/json'} -Body @{client_id=$app;scope='public_repo'}
        Start-Process 'https://github.com/login/device'
        [void][Windows.Forms.MessageBox]::Show("Enter this code on GitHub: $($device.user_code)",'GitHub sign-in')
        $delay = [int]$device.interval
        $until = (Get-Date).AddSeconds($device.expires_in)
        while ((Get-Date) -lt $until) {
            Start-Sleep -Seconds $delay
            $result = Invoke-RestMethod https://github.com/login/oauth/access_token -Method Post -Headers @{Accept='application/json'} -Body @{client_id=$app;device_code=$device.device_code;grant_type='urn:ietf:params:oauth:grant-type:device_code'}
            if ($result.access_token) { return $result.access_token }
            if ($result.error -eq 'slow_down') { $delay += 5 }
            elseif ($result.error -ne 'authorization_pending') { throw "GitHub sign-in: $($result.error)" }
        }
        throw 'GitHub sign-in expired.'
    }
    if (Get-Command git.exe -ErrorAction SilentlyContinue) {
        $lines = Get-GitCredential
        $saved = ($lines | Where-Object { $_ -like 'password=*' }) -replace '^password='
        if ($saved) { return $saved }
    }
    $entry = Get-Credential -UserName GitHub -Message 'Enter a GitHub token with repository contents and Pages write access in the password field.'
    if (!$entry) { throw 'Sign-in cancelled.' }
    return $entry.GetNetworkCredential().Password
}
if (!$Rom) {
    $pick = New-Object Windows.Forms.OpenFileDialog
    $pick.Filter = 'MSX ROM (*.rom;*.mx1;*.mx2)|*.rom;*.mx1;*.mx2'
    if ($pick.ShowDialog() -ne 'OK') { return }
    $Rom = $pick.FileName
}
$file = Get-Item -LiteralPath $Rom
if ($file.PSIsContainer -or $file.Extension -notin '.rom','.mx1','.mx2' -or !$file.Length -or $file.Length -gt 100MB) { throw 'Invalid cartridge file (max 100 MiB).' }
if (!$Destination) {
    $Destination = [Microsoft.VisualBasic.Interaction]::InputBox('Repository name (e.g. KYOUKA_MSX_Trial), GitHub repository URL, or GitHub Pages URL','Publish MSX game')
    if (!$Destination) { return }
}
$slug = Parse-Destination $Destination
Write-Host 'GitHub にサインインしています... / Signing in to GitHub...'
$headers = @{Authorization=('Bearer '+(Sign-In));Accept='application/vnd.github+json'}
$login = (Request '/user').login
# A bare repository name belongs to the signed-in account.
if ($slug -notmatch '/') { $slug = "$login/$slug" }
if (!$Author) {
    $Author = [Microsoft.VisualBasic.Interaction]::InputBox('Copyright holder of the game (shown in its terms of use)','Publish MSX game',$slug.Split('/')[0])
    if (!$Author) { return }
}
$Author = ($Author -replace '[\p{Cc}\p{Cf}<>]', '').Trim()
$base = "/repos/$slug"
Write-Host "公開先を確認しています: $slug / Checking destination repository..."
$repo = Find-Resource $base
if (!$repo) {
    $owner,$name = $slug.Split('/')
    if ($login -ne $owner) { throw 'New repositories must belong to the signed-in account.' }
    Write-Host "新しい公開リポジトリを作成します: $slug / Creating a new public repository..."
    $repo = Request '/user/repos' Post @{name=$name;private=$false;auto_init=$true}
}
if ($repo.private -or !$repo.permissions.push) { throw 'The destination must be public and writable.' }
$branch = $repo.default_branch
$ref = 'heads/' + $branch
try { $head = Request "$base/git/ref/$ref" } catch {
    if ($_.Exception.Response.StatusCode.value__ -ne 409) { throw }
    Request "$base/contents/README.md" Put @{message='Initialize game site';content='IyBNU1ggZ2FtZQo=';branch=$branch} | Out-Null
    $head = Request "$base/git/ref/$ref"
}
$parent = Request "$base/git/commits/$($head.object.sha)"
$tree = Request "$base/git/trees/$($parent.tree.sha)"
if ('.webbluemsx-game' -notin $tree.tree.path -and @($tree.tree | Where-Object { $_.path -notin 'README.md','LICENSE','.gitignore','.gitattributes' }).Count) {
    throw 'Choose an empty repository or one created by this game publisher.'
}
$pages = Find-Resource "$base/pages"
if ($pages -and ($pages.source.branch -ne $branch -or $pages.source.path -ne '/' -or $pages.build_type -eq 'workflow')) { throw 'The destination already uses another Pages source.' }
# Terms of use for the game: play and streaming are free, redistributing
# the ROM is prohibited. They cover the ROM only; the player is GPL software.
$year = (Get-Date).Year
$termsUrl = "https://github.com/$slug/blob/$branch/GAME-TERMS.md"
$termsMd = @(
    '# Terms of use / 利用条件',
    '',
    "This game (game.rom) is copyright (c) $year $Author. All rights reserved.",
    '',
    '- You may freely play this game.',
    '- You may freely stream and record gameplay, and publish the videos and screenshots.',
    '- Redistribution of the ROM file (game.rom) is prohibited, including uploading it elsewhere or sharing a downloaded copy.',
    '',
    "このゲーム（game.rom）の著作権は $Author に帰属します（(c) $year $Author）。",
    '',
    '- このゲームは自由にプレイできます。',
    '- 実況（配信・録画、動画やスクリーンショットの公開を含む）は自由です。',
    '- ROM ファイル（game.rom）の再配布は禁止します。ダウンロードしたファイルの共有や、他の場所へのアップロードも含みます。',
    '',
    'These terms apply to the game ROM only. The player (index.html, bluemsx.js, bluemsx.wasm, bluemsx.data) is webBlueMSX+, free software under GPL-2.0-or-later; see PLAYER-SOURCE.md and licenses/.',
    '',
    'この条件はゲーム ROM にのみ適用されます。プレイヤー（webBlueMSX+）は GPL-2.0-or-later のフリーソフトウェアです。PLAYER-SOURCE.md と licenses/ をご覧ください。',
    ''
) -join "`n"
$playerMd = @(
    '# Player license / プレイヤーのライセンス',
    '',
    'The player (index.html, bluemsx.js, bluemsx.wasm, bluemsx.data) is webBlueMSX+, an unofficial web build of blueMSX+ (Hesoten). It is free software distributed under GPL-2.0-or-later, without any warranty. License texts and third-party notices are in [licenses/](licenses/).',
    '',
    'Complete corresponding source: [player-source.zip](player-source.zip) in this repository, and https://github.com/fuujii256/WebBlueMSX-Plus.',
    '',
    'プレイヤーは blueMSX+ を改変した非公式版 webBlueMSX+ で、GPL-2.0-or-later で配布しています。対応するソースコード一式は、このリポジトリの player-source.zip と上記のリポジトリにあります。',
    ''
) -join "`n"
$marker = '<!-- webbluemsx-game -->'
$readmeMd = @(
    $marker,
    "# $($slug.Split('/')[1])",
    '',
    "Play: https://$($slug.Split('/')[0].ToLower()).github.io/$($slug.Split('/')[1])/",
    '',
    "(c) $year $Author. Play and streaming are free; redistributing the ROM file is prohibited. See [GAME-TERMS.md](GAME-TERMS.md).",
    '',
    "(c) $year $Author。プレイと実況は自由、ROM ファイルの再配布は禁止です。詳しくは [GAME-TERMS.md](GAME-TERMS.md) をご覧ください。",
    '',
    'The player is webBlueMSX+ (GPL-2.0-or-later); see [PLAYER-SOURCE.md](PLAYER-SOURCE.md).',
    ''
) -join "`n"
$who = [Net.WebUtility]::HtmlEncode($Author)
$termsHtml = "<span id=`"gameTerms`">&copy; $year $who ／ プレイと実況は自由、ROM ファイルの再配布は禁止です。<span lang=`"en`">Play and streaming are free; redistributing the ROM is prohibited.</span> <a href=`"$termsUrl`" target=`"_blank`" rel=`"noopener`">利用条件</a></span>"

$template = '/repos/fuujii256/webBlueMSX-games'
$version = 'b16dd796fab71391d3346ba53542969452355680'
Write-Host 'プレイヤーを準備しています... / Preparing the player...'
$templateTree = (Request "$template/git/trees/${version}?recursive=1").tree
$files = @{}
foreach ($name in 'index.html','bluemsx.js','bluemsx.wasm','bluemsx.data','player-source.zip',
                  'licenses/index.html','licenses/GPL-2.0.txt','licenses/THIRD-PARTY-NOTICES.txt','licenses/Apache-2.0.txt') {
    $source = $templateTree | Where-Object path -eq $name
    if (!$source) { throw "Unsupported player template (missing $name)." }
    Write-Host "  取得 / fetch: $name"
    $blob = Request "$template/git/blobs/$($source.sha)"
    $bytes = [Convert]::FromBase64String($blob.content)
    if ($name -eq 'index.html') {
        $html = [Text.Encoding]::UTF8.GetString($bytes)
        $needle = 'if (!romUrl) return;'
        $slot = '<span id="gameTerms" hidden></span>'
        if (!$html.Contains($needle) -or !$html.Contains($slot)) { throw 'Unsupported player template.' }
        $html = $html.Replace($needle,"if (!romUrl) romUrl = 'game.rom';").Replace($slot, $termsHtml).
            Replace('<span>webBlueMSX+ は blueMSX+ を改変した非公式版で、Hesoten 氏・blueMSX 開発チームとは関係ありません。GPL-2.0-or-later で配布しています。</span>', '<span>webBlueMSX+ は blueMSX+ を改変した非公式版です。</span>').
            Replace('<span>ゲームパッドはボタンを押して接続。十字キー／左スティックで移動、A・B で操作。</span>', '').
            Replace('<span>MSX は MSX Licensing Corporation の商標です。</span>', '')
        $bytes = [Text.Encoding]::UTF8.GetBytes($html)
    }
    $files[$name]=$bytes
}
$files['game.rom']=[IO.File]::ReadAllBytes($file.FullName)
$files['GAME-TERMS.md']=[Text.Encoding]::UTF8.GetBytes($termsMd)
$files['PLAYER-SOURCE.md']=[Text.Encoding]::UTF8.GetBytes($playerMd)
# README.md: written when absent, a one-line stub, or written by this tool;
# a README the author wrote is kept (the terms are still in GAME-TERMS.md).
$readme = $tree.tree | Where-Object path -eq 'README.md'
$current = if ($readme) { [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String((Request "$base/git/blobs/$($readme.sha)").content)) } else { '' }
if (!$readme -or $current.Contains($marker) -or $current.Trim() -match '^#[^\n]*$') {
    $files['README.md']=[Text.Encoding]::UTF8.GetBytes($readmeMd)
} else {
    Write-Host 'README.md was kept. The terms of use are in GAME-TERMS.md.'
}
$files['.nojekyll']=[byte[]]@()
$files['.webbluemsx-game']=[Text.Encoding]::UTF8.GetBytes('v1')
Write-Host 'ファイルをアップロードしています... / Uploading files...'
$entries = foreach ($name in $files.Keys) {
    Write-Host "  $name"
    $blob = Request "$base/git/blobs" Post @{encoding='base64';content=[Convert]::ToBase64String($files[$name])}
    @{path=$name;mode='100644';type='blob';sha=$blob.sha}
}
$newTree = Request "$base/git/trees" Post @{base_tree=$parent.tree.sha;tree=@($entries)}
$revision = $head.object.sha
if ($newTree.sha -ne $parent.tree.sha) {
    $commit = Request "$base/git/commits" Post @{message='Publish MSX game';tree=$newTree.sha;parents=@($revision)}
    Request "$base/git/refs/$ref" Patch @{sha=$commit.sha;force=$false} | Out-Null
    $revision = $commit.sha
}
if (!$pages) { $pages = Request "$base/pages" Post @{source=@{branch=$branch;path='/'}} }
Write-Host 'GitHub Pages のデプロイを待っています（数分かかることがあります）... / Waiting for GitHub Pages (this can take a few minutes)...'
$waitStart=Get-Date
$deadline=(Get-Date).AddMinutes(12)
do {
    $build=Find-Resource "$base/pages/builds/latest"
    if ($build.commit -eq $revision -and $build.status -eq 'built') { break }
    if ($build.commit -eq $revision -and $build.status -eq 'errored') { throw "Deployment failed: $($build.error.message)" }
    if ((Get-Date) -gt $deadline) { throw "Deployment pending. See https://github.com/$slug/actions" }
    Write-Host ("  ... 経過 {0} 秒 / {0}s elapsed" -f [int]((Get-Date)-$waitStart).TotalSeconds)
    Start-Sleep -Seconds 6
} while ($true)
$url=$pages.html_url
Write-Host "公開が完了しました / Published: $url"
Write-Output $url
if (!$NoClipboard) {
    [Windows.Forms.Clipboard]::SetText($url)
    [void][Windows.Forms.MessageBox]::Show("Published. URL copied:`n$url",'webBlueMSX')
    # 公開直後に動作確認およびURLの再参照ができるよう、既定のブラウザで公開ページを開く
    Start-Process $url
}
