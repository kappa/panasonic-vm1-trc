# SPDX-License-Identifier: LGPL-2.1-or-later
CC      ?= cc
CFLAGS  ?= -O2
# compiler for the sanitizer build used by the tests; needs the ASan and UBSan runtimes
SAN_CC  ?= clang
CFLAGS  += -std=c99 -Wall -Wextra -pedantic

CODEC = src/trc.c src/trc_tables.c

.PHONY: all test lint memcheck web docs clean
all: build/trcdec build/trcdec-san build/trcraw build/trcraw-san

build/trcdec: src/trcdec.c src/vm1.c src/vm1.h $(CODEC) src/trc.h src/trc_tables.h
	@mkdir -p build
	$(CC) $(CFLAGS) -Isrc -o $@ src/trcdec.c src/vm1.c $(CODEC)

build/trcraw: tests/trcraw.c $(CODEC) src/trc.h src/trc_tables.h
	@mkdir -p build
	$(CC) $(CFLAGS) -Isrc -o $@ tests/trcraw.c $(CODEC)

build/trcraw-san: tests/trcraw.c $(CODEC) src/trc.h src/trc_tables.h
	@mkdir -p build
	$(SAN_CC) $(CFLAGS) -g -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc -o $@ tests/trcraw.c $(CODEC)
build/trcdec-san: src/trcdec.c src/vm1.c src/vm1.h $(CODEC) src/trc.h src/trc_tables.h
	@mkdir -p build
	$(SAN_CC) $(CFLAGS) -g -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc -o $@ src/trcdec.c src/vm1.c $(CODEC)

# The web page: the decoder as WebAssembly inside one HTML file. Needs clang with the wasm32 target and wasm-ld.
WASM_LD ?= $(shell command -v wasm-ld || ls /usr/lib64/llvm*/bin/wasm-ld 2>/dev/null | tail -n 1)
WEB_SRC  = web/wasm.c web/libc.c src/vm1.c $(CODEC)
web: build/web/index.html
WEB_ALL := $(shell python3 tools/build-web.py --sources)
build/web/index.html: $(WEB_ALL)
	@mkdir -p build/web/obj
	cd build/web/obj && clang --target=wasm32 -mcpu=mvp -O2 -std=c99 -Wall -Wextra -ffreestanding -fno-builtin \
	  -nostdinc -isystem $$(clang -print-resource-dir)/include -I../../../web/include -I../../../src \
	  -c $(addprefix ../../../,$(WEB_SRC))
	$(WASM_LD) --no-entry --strip-all --export-dynamic -z stack-size=65536 -o build/web/trc.wasm build/web/obj/*.o
	python3 tools/build-web.py build/web/trc.wasm $@

# The committed copy of the page, served as the project's web site. Run after changing its sources.
docs: build/web/index.html
	cp build/web/index.html docs/index.html
ifneq ($(WASM_LD),)
all: build/web/index.html
endif

test: all
	@sh tests/run.sh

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
	rm -rf build/web build/webt build/trcdec build/trcdec-san build/cli build/trcraw build/trcraw-san build/*.bin build/*.pcm build/*.err
