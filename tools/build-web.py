#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Put the WebAssembly decoder into the page: PAGE.html DECODER.wasm OUT.html. The result is one file."""
import base64
import sys

page, wasm, out = sys.argv[1:4]
html = open(page, encoding="utf-8").read()
assert html.count("@WASM@") == 1
code = base64.b64encode(open(wasm, "rb").read()).decode()
open(out, "w", encoding="utf-8").write(html.replace("@WASM@", code))
