#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 swtdr34mz (SUPERLOVA)
"""Supernova II test dumps (tools/syx/DUMPS.md): which bytes each step moved.

    python3 tools/syx/syxdiff.py [tools/syx/dumps]

Reads NNN.syx (one dump per step) or partN.syx (a whole part, in order), and for each step prints the bytes that
differ from the step before: M<offset> in the main message (after the 16-character name), X<offset> in the extra
one. Also reads .syx and .mid banks: `syxdiff.py --list file` prints the programs found in a file.

A program is two SysEx messages, F0 00 20 29 01 22 7F <type> ...:
  type 00 00          the edit buffer's program: 16 name bytes, 270 data bytes
  type 02 <bank> <n>  a program in bank A-H (05-0C), slot n: the same
  type 1E 00 / 1F <bank> <n>   its extra data: 88 bytes
"""
import os, re, sys

HDR = tuple(bytes([0xF0, 0x00, 0x20, 0x29, 0x01, model]) for model in (0x22, 0x24))   # both seen from one Supernova II


def messages(data):
    """the SysEx messages of a raw .syx, a Standard MIDI File, or SysEx written out as hex text"""
    txt = re.sub(rb"[\s,]|0x", b"", data)
    if txt[:2].lower() == b"f0" and re.fullmatch(rb"[0-9a-fA-F]*", txt) and len(txt) % 2 == 0:
        data = bytes.fromhex(txt.decode())
    if data[:4] != b"MThd":
        out, i = [], 0
        while (s := data.find(b"\xf0", i)) >= 0:
            e = data.find(b"\xf7", s)
            if e < 0: break
            out.append(data[s:e + 1])
            i = e + 1
        return out

    def vlq(i):
        v = 0
        while True:
            c = data[i]; i += 1; v = (v << 7) | (c & 0x7F)
            if c < 0x80: return v, i

    out, i = [], 14
    while i + 8 <= len(data) and data[i:i + 4] == b"MTrk":
        end = i + 8 + int.from_bytes(data[i + 4:i + 8], "big")
        j, rs = i + 8, 0
        while j < end:
            _, j = vlq(j)
            st = data[j]
            if st == 0xFF:
                n, j = vlq(j + 2); j += n
            elif st in (0xF0, 0xF7):
                n, k = vlq(j + 1)
                out.append((b"\xf0" if st == 0xF0 else b"") + data[k:k + n]); j = k + n
            else:
                if st & 0x80: rs = st; j += 1
                j += 1 if (rs & 0xF0) in (0xC0, 0xD0) else 2
        i = end
    return out


def programs(data):
    """[(where, name, main 270 bytes, extra 88 bytes or None)]"""
    out = []
    for m in messages(data):
        if not m.startswith(HDR) or len(m) < 10: continue
        t = m[7]
        if t == 0x00: where, body = "edit", m[9:-1]
        elif t == 0x02: where, body = "%s%03d" % ("ABCDEFGH"[m[8] - 5] if 5 <= m[8] <= 12 else "?", m[9]), m[10:-1]
        elif t in (0x1E, 0x1F) and out:
            out[-1] = out[-1][:3] + (m[9:-1] if t == 0x1E else m[10:-1],)
            continue
        else: continue
        out.append((where, body[:16].decode("latin1").rstrip(), body[16:], None))
    return out


def steps(root):
    labels = {}
    tsv = os.path.join(os.path.dirname(os.path.abspath(__file__)), "steps.tsv")
    for line in open(tsv):
        if line.startswith("#"): continue
        n, _, pid, what, val = line.rstrip("\n").split("\t")
        labels[int(n)] = "%s = %s  [%s]" % (what, val, pid)
    found = []
    for f in sorted(os.listdir(root)):
        path = os.path.join(root, f)
        if m := re.fullmatch(r"(\d{3}).*\.syx", f):
            p = programs(open(path, "rb").read())
            if p: found.append((int(m.group(1)), p[-1]))
        elif m := re.fullmatch(r"part(\d).*\.syx", f):
            first = 0 if m.group(1) == "1" else 200
            nums = [n for n in sorted(labels) if n >= first and (first or n < 200)]
            for n, p in zip(nums, programs(open(path, "rb").read())): found.append((n, p))
    return labels, sorted(found, key=lambda x: x[0])


def diff(a, b, tag):
    return ["%s%d %d>%d" % (tag, i, x, y) for i, (x, y) in enumerate(zip(a or b"", b or b"")) if x != y]


def main():
    args = sys.argv[1:]
    if args[:1] == ["--list"]:
        for path in args[1:]:
            for where, name, main, extra in programs(open(path, "rb").read()):
                print(where, name, len(main), len(extra or b""))
        return
    root = args[0] if args else os.path.join(os.path.dirname(os.path.abspath(__file__)), "dumps")
    labels, found = steps(root)
    prev = None
    for n, (where, name, main, extra) in found:
        what = labels.get(n, "?")
        if prev is None:
            print("%03d  %s  (the starting point)" % (n, what))
        else:
            d = diff(prev[0], main, "M") + diff(prev[1], extra, "X")
            print("%03d  %-60s %s" % (n, what, "  ".join(d) if d else "-- nothing changed"))
        prev = (main, extra)


if __name__ == "__main__":
    main()
