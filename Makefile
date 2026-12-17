# SPDX-License-Identifier: LGPL-2.1-or-later
# For any make: GNU or BSD.
CC      ?= cc
CFLAGS  ?= -O2
CFLAGS  += -std=c99 -Wall -Wextra -pedantic
# compiler for the sanitizer build used by the tests; needs the ASan and UBSan runtimes
SAN_CC  ?= clang
SAN      = -g -fsanitize=address,undefined -fno-sanitize-recover=all

CODEC     = src/trc.c src/trc_tables.c
CODEC_H   = src/trc.h src/trc_tables.h
TRCDEC    = src/trcdec.c src/vm1.c
DEV       = build/trcdec build/trcdec-san build/trcraw build/trcraw-san

.PHONY: all check test lint memcheck web docs source-id clean
all: build/trcdec

build/trcdec: $(TRCDEC) src/vm1.h $(CODEC) $(CODEC_H)
	@mkdir -p build
	$(CC) $(CFLAGS) -Isrc -o $@ $(TRCDEC) $(CODEC)

build/trcdec-san: $(TRCDEC) src/vm1.h $(CODEC) $(CODEC_H)
	@mkdir -p build
	$(SAN_CC) $(CFLAGS) $(SAN) -Isrc -o $@ $(TRCDEC) $(CODEC)

build/trcraw: tests/trcraw.c $(CODEC) $(CODEC_H)
	@mkdir -p build
	$(CC) $(CFLAGS) -Isrc -o $@ tests/trcraw.c $(CODEC)

build/trcraw-san: tests/trcraw.c $(CODEC) $(CODEC_H)
	@mkdir -p build
	$(SAN_CC) $(CFLAGS) $(SAN) -Isrc -o $@ tests/trcraw.c $(CODEC)

# builds into build/port/native and compares decodes with tests/expected.md5; needs only sh, cc and md5sum or md5
check:
	@sh tests/portable.sh

# The web page: the decoder as WebAssembly inside one HTML file. Needs clang with the wasm32 target and wasm-ld.
WASM_LD      ?=
FIND_WASM_LD  = command -v wasm-ld || ls /usr/lib64/llvm*/bin/wasm-ld 2>/dev/null | tail -n 1
WEB_SRC       = web/wasm.c web/libc.c src/vm1.c $(CODEC)
WEB_DEPS      = $(WEB_SRC) $(CODEC_H) src/vm1.h web/include/string.h web/page.html tools/build-web.py
web: build/web/index.html
build/web/index.html: $(WEB_DEPS)
	@mkdir -p build/web/obj
	set -e; inc=$$(clang -print-resource-dir)/include; for f in $(WEB_SRC); do \
	  clang --target=wasm32 -mcpu=mvp -O2 -std=c99 -Wall -Wextra -ffreestanding -fno-builtin \
	    -nostdinc -isystem $$inc -Iweb/include -Isrc -c -o build/web/obj/$$(basename $$f .c).o $$f; done
	ld="$(WASM_LD)"; [ -n "$$ld" ] || ld=$$($(FIND_WASM_LD)); \
	  "$$ld" --no-entry --strip-all --export-dynamic -z stack-size=65536 -o build/web/trc.wasm build/web/obj/*.o
	python3 tools/build-web.py build/web/trc.wasm $@ $(WEB_DEPS)

# The committed copy of the page, served as the project's web site. Run after changing its sources.
docs: build/web/index.html
	cp build/web/index.html docs/index.html

# the hash of WEB_DEPS that a page built from them carries
SOURCE_ID = python3 tools/build-web.py --source-id $(WEB_DEPS)
source-id:
	@$(SOURCE_ID)

# the page is built for the tests where wasm-ld exists; elsewhere they check the committed copy
test: $(DEV)
	@ld="$(WASM_LD)"; [ -n "$$ld" ] || ld=$$($(FIND_WASM_LD)); [ -z "$$ld" ] || $(MAKE) web
	@WEB_ID=$$($(SOURCE_ID)) sh tests/run.sh

SRC = src/trc.c src/vm1.c src/trcdec.c tests/trcraw.c
lint:
	cppcheck --enable=all --inconclusive --check-level=exhaustive --std=c99 --error-exitcode=1 \
	  --suppress=missingIncludeSystem --suppress=checkersReport --quiet -Isrc $(SRC)
	clang-tidy --quiet $(SRC) -- -std=c99 -Isrc
	cppcheck --enable=all --inconclusive --std=c99 --error-exitcode=1 --suppress=missingIncludeSystem \
	  --suppress=checkersReport --suppress=unusedFunction --quiet -Isrc -Iweb/include web/wasm.c web/libc.c
	clang-tidy --quiet --checks=-misc-use-internal-linkage web/wasm.c web/libc.c -- --target=wasm32 -std=c99 \
	  -ffreestanding -nostdinc -isystem $$(clang -print-resource-dir)/include -Iweb/include -Isrc

memcheck: build/trcdec build/trcraw
	@sh tests/memcheck.sh

clean:
	rm -rf build/web build/webt build/port build/bm build/trcdec build/trcdec-san build/cli build/trcraw build/trcraw-san build/*.bin build/*.pcm build/*.err
