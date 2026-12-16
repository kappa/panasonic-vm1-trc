# SPDX-License-Identifier: LGPL-2.1-or-later
# Builds trcdec with any make. GNU make reads GNUmakefile, which adds the development targets.
CC      ?= cc
CFLAGS  ?= -O2
CFLAGS  += -std=c99 -Wall -Wextra -pedantic

CODEC = src/trc.c src/trc_tables.c

.PHONY: all check
all: build/trcdec

build/trcdec: src/trcdec.c src/vm1.c src/vm1.h $(CODEC) src/trc.h src/trc_tables.h
	@mkdir -p build
	$(CC) $(CFLAGS) -Isrc -o $@ src/trcdec.c src/vm1.c $(CODEC)

# builds into build/port/native and compares decodes with tests/expected.md5
check:
	@sh tests/portable.sh
