# Build the image, or compare it with the committed one that the core embeds.
CROSS ?= sh-elf-
PYTHON ?= python3
CFLAGS := -m1 -mb -Os -ffreestanding -fno-builtin -ffunction-sections -fdata-sections \
          -fno-common -Wall -Wextra

# The link order decides where routines of equal size go, so changing it moves them.
OBJECTS := shapes video lines clip tiles points system sound unpack bitmap maths fill \
           start assembly print registers memory smooth printer pack mechanism

all: build/gloopy_bios.bin

build:
	mkdir -p $@
build/%.o: %.c bios.h registers.h | build
	$(CROSS)gcc $(CFLAGS) -c $< -o $@
build/%.o: %.S registers.h | build
	$(CROSS)gcc $(CFLAGS) -c $< -o $@
build/combined.o: $(OBJECTS:%=build/%.o)
	$(CROSS)gcc -m1 -mb -nostdlib -Wl,-r $^ -lgcc -o $@
build/gloopy_bios.bin: build/combined.o layout.py entries.py
	$(PYTHON) -B layout.py --cross '$(CROSS)'

# `make image` updates the committed copy after a change to the source; `make check`
# fails if the two do not match.
image: build/gloopy_bios.bin
	cp $< gloopy_bios.bin
check: build/gloopy_bios.bin
	cmp $< gloopy_bios.bin
clean:
	rm -rf build

.PHONY: all image check clean
