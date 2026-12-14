# SPDX-License-Identifier: LGPL-2.1-or-later
CC      ?= cc
CFLAGS  ?= -O2
# compiler for the sanitizer build used by the tests; needs the ASan and UBSan runtimes
SAN_CC  ?= clang
CFLAGS  += -std=c99 -Wall -Wextra -pedantic

CODEC = src/trc.c src/trc_tables.c

.PHONY: all test lint memcheck clean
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

test: all
	@sh tests/run.sh

SRC = src/trc.c src/vm1.c src/trcdec.c tests/trcraw.c
lint:
	cppcheck --enable=all --inconclusive --check-level=exhaustive --std=c99 --error-exitcode=1 \
	  --suppress=missingIncludeSystem --suppress=checkersReport --quiet -Isrc $(SRC)
	clang-tidy --quiet $(SRC) -- -std=c99 -Isrc

memcheck: build/trcdec build/trcraw
	@sh tests/memcheck.sh

clean:
	rm -rf build/trcdec build/trcdec-san build/cli build/trcraw build/trcraw-san build/*.bin build/*.pcm build/*.err
