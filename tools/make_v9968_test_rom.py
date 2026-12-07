#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
"""Generate the V9968 probe test ROM (self-made, no copyrighted code).

The ROM runs from cartridge slot 1 at boot and checks the V9968
cartridge that should be present in slot 2:

  1. P#4 (port 0x8C) responds and reports unlocked (open bus 0xFF
     means no cartridge).
  2. Status register S#1 ID bits read 0x06 (V9968 native mode;
     V9958 would read 0x04). Note: the core leaves S#1 at 0x04
     after reset and only updates the ID when R#21 V58 toggles,
     so the probe toggles V58 0->1->0 first (which also proves
     the extended registers are writable while unlocked).
  3. VRAM banks 0, 1 and 15 (R#28 bank select, 256KB each) hold
     independent marker bytes at address 0 -- i.e. the full 4MB
     VRAM address space is present and banks do not alias.
  4. SCREEN 7 (512 wide) pattern is drawn into bank 0 and the
     V9968 display is enabled; the bank-15 marker is re-checked
     after the fill to prove the fill did not alias into it.

On success the V9968 picture (512-wide pattern) becomes the shown
frame. On failure the ROM leaves the V9968 display off and sets the
main VDP backdrop to a stage-specific colour instead:
  dark red    = no cartridge / locked
  light red   = S#1 ID mismatch
  dark yellow = VRAM bank test failed

Usage: make_v9968_test_rom.py <output.rom>
"""

import sys

# ------------------------------------------------------------------
# Tiny two-pass assembler for the instruction subset used below.
# Anything outside the subset is an error, on purpose.
# ------------------------------------------------------------------

REG = {"b": 0, "c": 1, "d": 2, "e": 3, "h": 4, "l": 5, "a": 7}
PAIR = {"bc": 0, "de": 1, "hl": 2, "sp": 3}


def _num(tok, labels):
    tok = tok.strip()
    if tok in labels:
        return labels[tok]
    return int(tok, 0)


def assemble(source, org):
    """Return bytes assembled at org. Labels are absolute addresses."""
    lines = []
    for raw in source.splitlines():
        line = raw.split(";")[0].strip()
        if line:
            lines.append(line)

    # Pass 1: label addresses (instruction sizes must not depend on
    # label values; jr is always 2 bytes, call always 3).
    labels = {}
    addr = org
    parsed = []
    for line in lines:
        if line.endswith(":"):
            labels[line[:-1].strip()] = addr
            continue
        mnemonic, _, operands = line.partition(" ")
        ops = [o.strip() for o in operands.split(",")] if operands else []
        size = _size(mnemonic, ops)
        parsed.append((addr, mnemonic, ops))
        addr += size

    # Pass 2: emit.
    out = bytearray()
    for addr, mnemonic, ops in parsed:
        out += _emit(addr, mnemonic, ops, labels)
    return bytes(out)


def _size(mnemonic, ops):
    if mnemonic in ("di", "ret", "xor", "push", "pop", "inc", "dec"):
        return 1
    if mnemonic == "ld":
        if ops[1] in REG:            # ld r,r'
            return 1
        if ops[0] in PAIR:           # ld rr,nn
            return 3
        return 2                     # ld r,n
    if mnemonic in ("out", "in", "cp", "and", "or"):
        if mnemonic == "cp" and ops[0] in REG:
            return 1
        if mnemonic == "or" and ops[0] in REG:
            return 1
        return 2
    if mnemonic == "jr":
        return 2
    if mnemonic in ("call", "jp"):
        return 3
    raise ValueError("unsupported mnemonic: %r" % mnemonic)


def _emit(addr, mnemonic, ops, labels):
    if mnemonic == "di":
        return bytes([0xF3])
    if mnemonic == "ret":
        return bytes([0xC9])
    if mnemonic == "xor":
        assert ops == ["a"]
        return bytes([0xAF])
    if mnemonic == "push":
        return bytes([0xC5 + 16 * PAIR[ops[0]]])
    if mnemonic == "pop":
        return bytes([0xC1 + 16 * PAIR[ops[0]]])
    if mnemonic == "inc":
        return bytes([0x03 + 16 * PAIR[ops[0]]])
    if mnemonic == "dec":
        return bytes([0x0B + 16 * PAIR[ops[0]]])
    if mnemonic == "ld":
        dst, src = ops
        if src in REG:
            return bytes([0x40 + 8 * REG[dst] + REG[src]])
        if dst in PAIR:
            v = _num(src, labels)
            return bytes([0x01 + 16 * PAIR[dst], v & 0xFF, v >> 8])
        return bytes([0x06 + 8 * REG[dst], _num(src, labels) & 0xFF])
    if mnemonic == "out":
        assert ops[0].startswith("(") and ops[1] == "a"
        return bytes([0xD3, _num(ops[0][1:-1], labels) & 0xFF])
    if mnemonic == "in":
        assert ops[0] == "a" and ops[1].startswith("(")
        return bytes([0xDB, _num(ops[1][1:-1], labels) & 0xFF])
    if mnemonic == "cp":
        if ops[0] in REG:
            return bytes([0xB8 + REG[ops[0]]])
        return bytes([0xFE, _num(ops[0], labels) & 0xFF])
    if mnemonic == "and":
        return bytes([0xE6, _num(ops[0], labels) & 0xFF])
    if mnemonic == "or":
        if ops[0] in REG:
            return bytes([0xB0 + REG[ops[0]]])
        return bytes([0xF6, _num(ops[0], labels) & 0xFF])
    if mnemonic == "jr":
        if len(ops) == 1:
            opcode, target = 0x18, ops[0]
        else:
            opcode = {"z": 0x28, "nz": 0x20}[ops[0]]
            target = ops[1]
        offset = _num(target, labels) - (addr + 2)
        assert -128 <= offset <= 127, "jr out of range"
        return bytes([opcode, offset & 0xFF])
    if mnemonic == "call":
        v = _num(ops[0], labels)
        return bytes([0xCD, v & 0xFF, v >> 8])
    if mnemonic == "jp":
        if len(ops) == 1:
            opcode, target = 0xC3, ops[0]
        else:
            opcode = {"z": 0xCA, "nz": 0xC2}[ops[0]]
            target = ops[1]
        v = _num(target, labels)
        return bytes([opcode, v & 0xFF, v >> 8])
    raise ValueError("unsupported mnemonic: %r" % mnemonic)


# ------------------------------------------------------------------
# Test program. Main VDP ports 0x98/0x99, V9968 ports 0x88-0x8C.
# ------------------------------------------------------------------

SOURCE = """
start:
    di
    ld a, 4
    ld b, 7
    call main_reg
    in a, (0x8C)
    cp 0xFF
    jp z, fail_nocart
    and 0x80
    jp nz, fail_nocart
    ld a, 1
    ld b, 21
    call vdp_reg
    xor a
    ld b, 21
    call vdp_reg
    ld a, 1
    ld b, 15
    call vdp_reg
    in a, (0x89)
    and 0x3E
    cp 0x06
    jp nz, fail_id
    xor a
    ld b, 15
    call vdp_reg
    ld a, 0
    ld c, 0xA0
    call bank_write
    ld a, 1
    ld c, 0xA1
    call bank_write
    ld a, 15
    ld c, 0xAF
    call bank_write
    ld a, 0
    ld c, 0xA0
    call bank_check
    jp nz, fail_bank
    ld a, 1
    ld c, 0xA1
    call bank_check
    jp nz, fail_bank
    ld a, 15
    ld c, 0xAF
    call bank_check
    jp nz, fail_bank
    ld a, 0x0A
    ld b, 0
    call vdp_reg
    ld a, 0x1F
    ld b, 2
    call vdp_reg
    ld a, 4
    ld b, 7
    call vdp_reg
    ld a, 0x0A
    ld b, 8
    call vdp_reg
    ld a, 0x80
    ld b, 9
    call vdp_reg
    xor a
    ld b, 29
    call vdp_reg
    xor a
    ld b, 28
    call vdp_reg
    call vram_addr0_write
    ld de, 0
    ld bc, 0xD400
fill_loop:
    ld a, d
    out (0x88), a
    inc de
    dec bc
    ld a, b
    or c
    jr nz, fill_loop
    ld a, 15
    ld c, 0xAF
    call bank_check
    jp nz, fail_bank
    ld a, 0x40
    ld b, 1
    call vdp_reg
hang:
    jr hang
fail_nocart:
    ld a, 6
    jr fail
fail_id:
    ld a, 9
    jr fail
fail_bank:
    ld a, 10
fail:
    ld b, 7
    call main_reg
    jr hang
main_reg:
    out (0x99), a
    ld a, b
    or 0x80
    out (0x99), a
    ret
vdp_reg:
    out (0x89), a
    ld a, b
    or 0x80
    out (0x89), a
    ret
vram_addr0_write:
    xor a
    ld b, 14
    call vdp_reg
    xor a
    out (0x89), a
    ld a, 0x40
    out (0x89), a
    ret
vram_addr0_read:
    xor a
    ld b, 14
    call vdp_reg
    xor a
    out (0x89), a
    out (0x89), a
    ret
bank_write:
    push bc
    ld b, 28
    call vdp_reg
    pop bc
    call vram_addr0_write
    ld a, c
    out (0x88), a
    ret
bank_check:
    push bc
    ld b, 28
    call vdp_reg
    pop bc
    call vram_addr0_read
    in a, (0x88)
    cp c
    ret
"""

ROM_SIZE = 0x8000
ORG = 0x4000
INIT = 0x4010


def build_rom():
    code = assemble(SOURCE, INIT)
    rom = bytearray([0xFF] * ROM_SIZE)
    rom[0:2] = b"AB"
    rom[2] = INIT & 0xFF
    rom[3] = INIT >> 8
    rom[INIT - ORG:INIT - ORG + len(code)] = code
    return bytes(rom)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: make_v9968_test_rom.py <output.rom>")
    with open(sys.argv[1], "wb") as f:
        f.write(build_rom())
    print("wrote %s (%d bytes)" % (sys.argv[1], ROM_SIZE))
