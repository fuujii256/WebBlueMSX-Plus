@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
rem Start webBlueMSX+ on this PC: serves dist\ and opens it in the browser.
rem Drop a ROM/disk/tape file on this file to start it automatically.
setlocal
set "PY="
where py >nul 2>nul && set "PY=py -3"
if not defined PY where python >nul 2>nul && set "PY=python"
if not defined PY (
  echo Python 3 was not found. Install it from https://www.python.org/ and try again.
  pause
  exit /b 1
)
%PY% "%~dp0tools\serve_local.py" %*
if errorlevel 1 pause
