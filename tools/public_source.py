# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
"""Publish the source of webBlueMSX+ without the private development history.

    python tools/public_source.py zip OUT.zip
        Write the complete corresponding source of the player: the public
        paths of HEAD plus the blueMSX+ submodule at its pinned commit.

    python tools/public_source.py publish [--repo OWNER/NAME] [--tag TAG]
        Commit the public paths of HEAD on top of the public repository's
        main branch and push it (no force). Only the files listed in
        tools/public-paths.txt are sent; the commit's parents are earlier
        public snapshots, so no private commit becomes reachable.

Both refuse to run while a public path has uncommitted changes, so what is
published is exactly a committed state.
"""
import argparse
import io
import os
import re
import subprocess
import sys
import tarfile
import tempfile
import time
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CORE = "external/blueMSX-plus"
DEFAULT_REPO = "fuujii256/WebBlueMSX-Plus"


def git(*args, cwd=ROOT, env=None, check=True):
    result = subprocess.run(["git", *args], cwd=cwd, env=env, capture_output=True)
    if check and result.returncode:
        sys.stderr.write(result.stderr.decode(errors="replace"))
        raise SystemExit(f"git {' '.join(args[:2])} failed ({result.returncode})")
    return result


def public_paths():
    lines = (ROOT / "tools/public-paths.txt").read_text(encoding="utf-8").splitlines()
    return [line.strip() for line in lines if line.strip() and not line.startswith("#")]


def require_committed(paths):
    if git("diff", "--quiet", "HEAD", "--", *paths, check=False).returncode:
        raise SystemExit("Commit the changes to the published files first "
                         "(git status shows them).")


def version_label():
    html = (ROOT / "web/index.html").read_text(encoding="utf-8")
    match = re.search(r'class="version">([^<]+)<', html)
    return match.group(1) if match else ""


def write_zip(out):
    paths = public_paths()
    require_committed(paths)
    core = git("rev-parse", f"HEAD:{CORE}").stdout.decode().strip()
    archives = [
        # core.autocrlf=false: export the committed bytes (LF), also on Windows.
        git("-c", "core.autocrlf=false", "archive", "--format=tar", "HEAD", "--", *paths).stdout,
        git("-c", "core.autocrlf=false", "archive", "--format=tar", f"--prefix={CORE}/", core,
            cwd=ROOT / CORE).stdout,
    ]
    count = 0
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for data in archives:
            with tarfile.open(fileobj=io.BytesIO(data)) as tar:
                for member in tar:
                    if member.isdir() or member.name == "pax_global_header":
                        continue
                    if member.issym():
                        info = zipfile.ZipInfo(member.name, _date(member.mtime))
                        info.external_attr = (0o120777 << 16)
                        z.writestr(info, member.linkname)
                    elif member.isfile():
                        info = zipfile.ZipInfo(member.name, _date(member.mtime))
                        info.external_attr = ((0o100000 | member.mode) << 16)
                        info.compress_type = zipfile.ZIP_DEFLATED
                        z.writestr(info, tar.extractfile(member).read())
                    else:
                        continue
                    count += 1
    print(f"{out}: {count} files, blueMSX+ at {core[:7]}")


def _date(mtime):
    return time.gmtime(max(mtime, 315532800))[:6]


def publish(repo, tag):
    paths = public_paths()
    require_committed(paths)
    owner = repo.split("/")[0]
    url = f"https://github.com/{repo}.git"
    head = git("rev-parse", "--short", "HEAD").stdout.decode().strip()

    listing = git("ls-tree", "-r", "-z", "--full-tree", "HEAD", "--", *paths).stdout
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, GIT_INDEX_FILE=str(Path(tmp) / "index"))
        subprocess.run(["git", "update-index", "-z", "--index-info"], cwd=ROOT, env=env,
                       input=listing, check=True)
        tree = git("write-tree", env=env).stdout.decode().strip()

    fetched = git("fetch", "--quiet", "--no-tags", url, "refs/heads/main", check=False)
    parent = git("rev-parse", "FETCH_HEAD").stdout.decode().strip() if not fetched.returncode else ""
    if fetched.returncode and b"couldn't find remote ref" not in fetched.stderr:
        sys.stderr.write(fetched.stderr.decode(errors="replace"))
        raise SystemExit("Could not read the public repository.")

    if parent and git("rev-parse", f"{parent}^{{tree}}").stdout.decode().strip() == tree:
        commit = parent
        print("The public repository already has this source.")
    else:
        identity = dict(os.environ,
                        GIT_AUTHOR_NAME=owner, GIT_COMMITTER_NAME=owner,
                        GIT_AUTHOR_EMAIL=f"{owner}@users.noreply.github.com",
                        GIT_COMMITTER_EMAIL=f"{owner}@users.noreply.github.com")
        label = version_label()
        message = f"webBlueMSX+ {label} source (development snapshot {head})".replace("  ", " ")
        args = ["commit-tree", tree, "-m", message] + (["-p", parent] if parent else [])
        commit = git(*args, env=identity).stdout.decode().strip()
        git("push", "--quiet", url, f"{commit}:refs/heads/main")
        print(f"Pushed {commit[:7]} to {repo} main: {message}")
    if tag:
        git("push", "--quiet", url, f"{commit}:refs/tags/{tag}")
        print(f"Tagged {commit[:7]} as {tag}")
    print(f"https://github.com/{repo}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    z = sub.add_parser("zip", help="write the complete corresponding source as a ZIP")
    z.add_argument("out")
    p = sub.add_parser("publish", help="push the public source to GitHub")
    p.add_argument("--repo", default=DEFAULT_REPO)
    p.add_argument("--tag")
    args = parser.parse_args()
    if args.command == "zip":
        write_zip(args.out)
    else:
        publish(args.repo, args.tag)


if __name__ == "__main__":
    main()
