@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0tools\publish-game.ps1"
if errorlevel 1 pause
