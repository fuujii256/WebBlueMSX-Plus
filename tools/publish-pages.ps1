# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
param(
    [Parameter(Position=0)][string]$Rom,
    [ValidatePattern('^[A-Za-z0-9][A-Za-z0-9_-]{0,80}$')]
    [string]$Repository = 'webBlueMSX-games',
    [switch]$PlayerOnly
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$dist = Join-Path $root 'dist'
$assets = 'index.html','bluemsx.js','bluemsx.wasm','bluemsx.data',
    'licenses/index.html','licenses/GPL-2.0.txt','licenses/THIRD-PARTY-NOTICES.txt','licenses/Apache-2.0.txt'
foreach ($file in $assets) {
    if (($Rom -or $PlayerOnly) -and !(Test-Path -LiteralPath (Join-Path $dist $file) -PathType Leaf)) {
        throw "Missing dist/$file. Build the emulator with make all first."
    }
}
if ($Rom) {
    $game = Get-Item -LiteralPath $Rom
    if ($game.PSIsContainer -or $game.Extension -notin '.rom','.mx1','.mx2' -or !$game.Length) {
        throw 'Select a non-empty .rom, .mx1 or .mx2 file.'
    }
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
function Git {
    & git.exe @args
    if ($LASTEXITCODE -ne 0) { throw "Git command failed ($LASTEXITCODE)." }
}
$credential = Get-GitCredential
$token = ($credential | Where-Object { $_ -like 'password=*' }) -replace '^password='
if (!$token) { throw 'Sign in to github.com with Git Credential Manager.' }
$headers = @{ Authorization = "Bearer $token"; Accept = 'application/vnd.github+json' }
function Api($path, $method='Get', $body=$null) {
    $request = @{ Uri="https://api.github.com$path"; Headers=$headers; Method=$method }
    if ($body) { $request.Body=$body | ConvertTo-Json -Compress; $request.ContentType='application/json' }
    Invoke-RestMethod @request
}
function Lookup($path) {
    try { Api $path } catch { if ($_.Exception.Response.StatusCode.value__ -ne 404) { throw } }
}
$owner = (Api '/user').login
$path = "/repos/$owner/$Repository"
$marker = 'webBlueMSX dedicated public game player (publish-pages.ps1)'
$repo = Lookup $path
if (!$repo) {
    $repo = Api '/user/repos' Post @{name=$Repository; description=$marker; private=$false; auto_init=$true}
}
if ($repo.private -or $repo.description -cne $marker -or $repo.owner.login -ne $owner -or $repo.fork) {
    throw "Repository name already in use. Select another -Repository name."
}
$branch = $repo.default_branch
if (!$Rom -and !$PlayerOnly) {
    Write-Output $repo.html_url
    return
}
function Invoke-Python {
    & python.exe -B @args
    if ($LASTEXITCODE -ne 0) { throw "Python command failed ($LASTEXITCODE)." }
}
# The player is GPL software: publish its source first, from the same
# committed state, to the public source repository.
Invoke-Python (Join-Path $PSScriptRoot 'public_source.py') publish
$work = Join-Path ([IO.Path]::GetTempPath()) ('webbluemsx-' + [guid]::NewGuid())
try {
    Git clone --depth 1 --branch $branch $repo.clone_url $work
    foreach ($file in $assets) {
        $target = Join-Path $work $file
        [IO.Directory]::CreateDirectory((Split-Path $target -Parent)) | Out-Null
        Copy-Item -LiteralPath (Join-Path $dist $file) -Destination $target -Force
    }
    $utf8 = New-Object System.Text.UTF8Encoding($false)
    # Complete corresponding source next to the binaries: the public source
    # plus blueMSX+ at its pinned commit, without private Git history or ROMs.
    Invoke-Python (Join-Path $PSScriptRoot 'public_source.py') zip "$work/player-source.zip"
    $core = (Git -C $root rev-parse 'HEAD:external/blueMSX-plus').Trim()
    $readme = @(
        '# webBlueMSX+ games',
        '',
        'MSX games playable in the browser with webBlueMSX+, an unofficial web build of blueMSX+ (Hesoten).',
        '',
        '## Player license',
        '',
        'The player (index.html, bluemsx.js, bluemsx.wasm, bluemsx.data) is free software under GPL-2.0-or-later, without any warranty. License texts and third-party notices are in [licenses/](licenses/).',
        '',
        "Complete corresponding source: [player-source.zip](player-source.zip) (includes blueMSX+ at commit $core) and https://github.com/fuujii256/WebBlueMSX-Plus. Build with Emscripten 7.0.3 and ``make all``.",
        '',
        '## Games',
        '',
        'Game ROMs under games/ are separate works and are not covered by the player license. Copyright belongs to their authors. Playing them and streaming or recording gameplay is free; redistributing the ROM files is prohibited.',
        '',
        'games/ のゲーム ROM はプレイヤーとは別の著作物で、著作権は各作者に帰属します。プレイと実況（配信・録画・スクリーンショットの公開を含む）は自由です。ROM ファイルの再配布は禁止します。',
        ''
    ) -join "`n"
    [IO.File]::WriteAllText("$work/README.md", $readme, $utf8)
    [IO.File]::WriteAllText("$work/.nojekyll", '')
    $games = Join-Path $work 'games'
    [IO.Directory]::CreateDirectory($games) | Out-Null
    if ($Rom) { Copy-Item -LiteralPath $game.FullName -Destination $games -Force }
    & python -B -c "import sys; from pathlib import Path; sys.path.insert(0,sys.argv[1]); from package_games import package; p=Path(sys.argv[2]); package(p/'games',p)" $PSScriptRoot $work
    if ($LASTEXITCODE -ne 0) { throw 'Could not generate game links.' }
    Git -C $work add --all
    if (Git -C $work status --porcelain) {
        Git -C $work -c "user.name=$owner" -c "user.email=$owner@users.noreply.github.com" commit -m 'Publish webBlueMSX game player'
        Git -C $work push origin $branch
    }
    $pages = Lookup "$path/pages"
    if (!$pages) {
        $pages = Api "$path/pages" Post @{source=@{branch=$branch;path='/'}}
    }
    if ($pages.source.branch -ne $branch -or $pages.source.path -ne '/' -or $pages.build_type -eq 'workflow') {
        throw 'Unexpected Pages source on the destination repository.'
    }
    $revision = Git -C $work rev-parse HEAD
    $deadline = (Get-Date).AddMinutes(12)
    do {
        $build = Lookup "$path/pages/builds/latest"
        if ($build.commit -eq $revision) {
            if ($build.status -eq 'built') { break }
            if ($build.status -eq 'errored') { throw "Pages build failed: $($build.error.message)" }
        }
        if ((Get-Date) -gt $deadline) { throw "Pages deployment is pending. Check $($repo.html_url)/actions." }
        Start-Sleep -Seconds 6
    } while ($true)
    $base = $pages.html_url.TrimEnd('/') + '/'
    if ($Rom) {
        $media = 'games/' + [Uri]::EscapeDataString($game.Name)
        $url = $base + '?rom=' + [Uri]::EscapeDataString($media)
    } else { $url = $base + 'games/' }
    Write-Output $url
} finally {
    if (Test-Path -LiteralPath $work) {
        $resolved = (Resolve-Path -LiteralPath $work).Path
        if ((Split-Path $resolved -Parent) -eq [IO.Path]::GetTempPath().TrimEnd('\') -and (Split-Path $resolved -Leaf) -match '^webbluemsx-[0-9a-f-]{36}$') {
            Remove-Item -LiteralPath $resolved -Recurse -Force
        }
    }
}
