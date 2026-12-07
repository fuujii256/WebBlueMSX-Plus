#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
# Apply patches/*.patch to the blueMSX-plus submodule working tree.
# Idempotent: a patch that reverse-applies cleanly is already applied.
set -e
cd "$(dirname "$0")/.."
for p in patches/*.patch; do
    [ -e "$p" ] || continue
    if git -C external/blueMSX-plus apply --reverse --check "../../$p" 2>/dev/null; then
        echo "patch already applied: $p"
    else
        echo "applying patch: $p"
        git -C external/blueMSX-plus apply "../../$p"
    fi
done
