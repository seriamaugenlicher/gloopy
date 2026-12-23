# Build the image, or compare it with the committed one that the core embeds.
PYTHON ?= python3

SOURCES := $(wildcard *.py recipes/*.toml drums/*.wav)

all: build/gloopy_soundbank.bin

build/gloopy_soundbank.bin: $(SOURCES)
	$(PYTHON) -B build.py

# `make image` updates the committed copy after a change to the source; `make check`
# fails if the two do not match.
image: build/gloopy_soundbank.bin
	cp $< gloopy_soundbank.bin
check: build/gloopy_soundbank.bin
	cmp $< gloopy_soundbank.bin
clean:
	rm -rf build

.PHONY: all image check clean
