#!/usr/bin/env python3
"""Sends one key combination to the X display, the way a keyboard would (the X test extension), for
tests/linux_smoke.sh: the launcher's stop key is an X grab, and keys made with XTEST go through grabs like
real ones.

    python3 tests/x11_key.py ctrl+alt+Home

Exit 0: the key was sent. 3: the X test libraries or the display are not here (the caller skips the press).
4: a key of the combination is not on this keyboard's map. 1: the argument is not a combination.
"""
import ctypes
import sys


def main():
    if len(sys.argv) != 2:
        sys.stderr.write("usage: x11_key.py ctrl+alt+End\n")
        return 1
    parts = sys.argv[1].split("+")
    mods = {"ctrl": b"Control_L", "alt": b"Alt_L", "shift": b"Shift_L", "super": b"Super_L"}
    if len(parts) < 2 or any(p.lower() not in mods for p in parts[:-1]):
        sys.stderr.write("x11_key: not a modifier combination: %s\n" % sys.argv[1])
        return 1
    try:
        x11 = ctypes.CDLL("libX11.so.6")
        xtst = ctypes.CDLL("libXtst.so.6")
    except OSError as e:
        sys.stderr.write("x11_key: %s\n" % e)
        return 3
    x11.XOpenDisplay.restype = ctypes.c_void_p
    x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
    x11.XStringToKeysym.restype = ctypes.c_ulong
    x11.XStringToKeysym.argtypes = [ctypes.c_char_p]
    x11.XKeysymToKeycode.restype = ctypes.c_ubyte
    x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
    x11.XSync.argtypes = [ctypes.c_void_p, ctypes.c_int]
    x11.XCloseDisplay.argtypes = [ctypes.c_void_p]
    xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
    d = x11.XOpenDisplay(None)
    if not d:
        sys.stderr.write("x11_key: no X display\n")
        return 3
    codes = []
    for name in [mods[p.lower()] for p in parts[:-1]] + [parts[-1].encode()]:
        code = x11.XKeysymToKeycode(d, x11.XStringToKeysym(name))
        if not code:
            sys.stderr.write("x11_key: %s is not on this keyboard\n" % name.decode())
            x11.XCloseDisplay(d)
            return 4
        codes.append(code)
    for code in codes:
        xtst.XTestFakeKeyEvent(d, code, 1, 0)
    for code in reversed(codes):
        xtst.XTestFakeKeyEvent(d, code, 0, 0)
    x11.XSync(d, 0)
    x11.XCloseDisplay(d)
    return 0


if __name__ == "__main__":
    sys.exit(main())
