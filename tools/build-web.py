#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Put the WebAssembly decoder into the page: build-web.py DECODER.wasm OUT.html. The result is one file.

The page carries a source id: a hash of every file it is built from (SOURCES below). With --source-id the
script only prints that id, so a built page can be checked against the sources without rebuilding it;
--sources lists the files.
"""
import base64
import hashlib
import os
import sys

SOURCES = """
    src/trc.c src/trc.h src/trc_tables.c src/trc_tables.h src/vm1.c src/vm1.h
    tools/build-web.py web/include/string.h web/libc.c web/page.html web/wasm.c
""".split()

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


def source_id():
    h = hashlib.sha256()
    for name in sorted(SOURCES):
        data = open(os.path.join(root, name), "rb").read()
        h.update(b"%s %d\n" % (name.encode(), len(data)))
        h.update(data)
    return h.hexdigest()[:16]


if sys.argv[1:] == ["--sources"]:
    print(" ".join(SOURCES))
    sys.exit(0)
if sys.argv[1:] == ["--source-id"]:
    print(source_id())
    sys.exit(0)
wasm, out = sys.argv[1:3]
html = open(os.path.join(root, "web/page.html"), encoding="utf-8").read()
assert html.count("@WASM@") == 1 and html.count("@SOURCE@") == 2
html = html.replace("@WASM@", base64.b64encode(open(wasm, "rb").read()).decode())
open(out, "w", encoding="utf-8").write(html.replace("@SOURCE@", source_id()))
