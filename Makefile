CC      := cc
CFLAGS  := -std=c11 -O2 -Wall -Wextra -Werror -Wconversion -Wno-sign-conversion -Iinclude
LDFLAGS := -lm

.PHONY: all test p10 clean

all: build/nobtclassic_test

build/nobtclassic_test: src/nobtclassic.c tests/nobtclassic_test.c include/nobtclassic.h
	@mkdir -p build
	$(CC) $(CFLAGS) src/nobtclassic.c tests/nobtclassic_test.c -o $@ $(LDFLAGS)

test: build/nobtclassic_test p10
	./build/nobtclassic_test

p10:
	@python3 -c 'import sys; bad=0; \
	[None for fn in ("src/nobtclassic.c","tests/nobtclassic_test.c") \
	 for lines in [open(fn).read().splitlines()] \
	 for i in range(len(lines)) \
	 if lines[i].startswith("{") and i>0 and ")" in lines[i-1] \
	 and (lambda j: (j-i+1 > 60 and print(f"P10_LONG {fn}:{i} {lines[i-1]} ({j-i+1}L)") is None and globals().__setitem__("bad", bad+1)))( \
	   next((k for k in range(i, len(lines)) if lines[k]=="}"), i))] ; \
	print(f"P10_FN_LEN_CHECK bad={bad}"); sys.exit(1 if bad else 0)'

clean:
	rm -rf build
