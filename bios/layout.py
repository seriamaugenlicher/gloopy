"""Place the compiled routines around the fixed entry addresses and link the image.

Every address in entries.py gets a two-instruction branch to a small piece of
glue code, which calls the routine. The glue must be near its entry (a branch
reaches about 4 KB); the routines go wherever they fit, largest first. The
image is built in three steps: write the entry code, choose an address for every
section, then link with those addresses.
"""
import argparse
import re
import struct
import subprocess
from pathlib import Path

from entries import ENTRIES, FIXED, UNUSED, VECTORS

ROM_SIZE = 0x8000
VECTORS_END = 0x400
RESET, FAULT = 0x400, 0x604
BRANCH_REACH = 4000

parser = argparse.ArgumentParser()
parser.add_argument('--cross', required=True, help='toolchain prefix, such as sh-elf-')
CROSS = parser.parse_args().cross
BUILD = Path('build')


def tool(name, *args):
    return subprocess.check_output([CROSS+name, *map(str, args)], text=True)


def push(*registers):
    return [f'mov.l {r},@-r15' for r in registers]


def pop(*registers):
    return [f'mov.l @r15+,{r}' for r in registers]


def c_symbol(name):
    return '_'+name


def register_adapter(entry):
    """Save every register in memory, pass its address to C, load them all back."""
    name = f'adapter_{entry["address"]:x}'
    general = [f'r{i}' for i in range(15)]
    code = ['stc.l sr,@-r15', 'sts.l mach,@-r15', 'sts.l macl,@-r15', 'sts.l pr,@-r15']
    code += push(*reversed(general))+['mov r15,r4']
    if entry['option'] is not None:
        code += [f'mov #{entry["option"]},r5']
    code += [f'mov.l ptr_{name},r0', 'jsr @r0', 'nop']+pop(*general)
    code += ['lds.l @r15+,pr', 'lds.l @r15+,macl', 'lds.l @r15+,mach', 'ldc.l @r15+,sr',
             'rts', 'nop', '.align 2', f'ptr_{name}: .long {c_symbol(entry["routine"])}']
    return name, code


def interrupt_adapter(entry):
    """Call routine(*pointer, size) from an interrupt."""
    name = f'adapter_{entry["address"]:x}'
    saved = [f'r{i}' for i in range(15 if entry['keep_mac'] else 8)]
    code = push(*saved)+['sts.l pr,@-r15']
    if entry['keep_mac']:
        code += ['sts.l mach,@-r15', 'sts.l macl,@-r15']
    code += [f'mov.l ptr_{name},r0', 'mov.l @r0,r4', f'mov.w size_{name},r5',
             f'mov.l routine_{name},r0', 'jsr @r0', 'nop']
    if entry['keep_mac']:
        code += ['lds.l @r15+,macl', 'lds.l @r15+,mach']
    code += ['lds.l @r15+,pr']+pop(*reversed(saved))
    code += ['rte', 'nop', '.align 2', f'ptr_{name}: .long {entry["pointer"]}',
             f'routine_{name}: .long {c_symbol(entry["routine"])}', f'size_{name}: .word {entry["size"]}']
    return name, code


def glue(entry, routine):
    """The code between an entry's branch and its routine."""
    pointer = f'ptr_{entry["address"]:x}'
    if entry['kind'] == 'call':
        code = ['sts.l mach,@-r15', 'sts.l macl,@-r15', 'sts.l pr,@-r15', 'mov r15,r0', 'add #24,r0']
        for _ in range(4):              # copy the four stack arguments
            code += ['mov.l @r0,r1', 'mov.l r1,@-r15', 'add #-4,r0']
        code += [f'mov.l {pointer},r0', 'jsr @r0', 'nop', 'add #16,r15']
        if entry['status_in_r4']:
            code += ['mov r0,r4']
        code += ['lds.l @r15+,pr', 'lds.l @r15+,macl', 'lds.l @r15+,mach', 'rts', 'nop']
    elif entry['kind'] == 'jump':
        code = [f'mov.l {pointer},{entry["scratch"]}', f'jmp @{entry["scratch"]}', 'nop']
    else:                               # R0 is put back in the delay slot
        code = ['mov.l r0,@-r15', f'mov.l {pointer},r0', 'jmp @r0', 'mov.l @r15+,r0']
    return code+['.align 2', f'{pointer}: .long {routine}']


def entry_source(branch):
    """Assembly for all entries. `branch` maps an entry to its branch distance."""
    lines, code_at = [], {a: list(c) for a, c in FIXED.items()}
    code_at.update({a: ['rts', 'nop'] for a in UNUSED})

    def section(name, label, code):
        lines.extend([f'.section {name},"ax"', f'.global {label}', f'{label}:', *code])

    by_address = {e['address']: e for e in ENTRIES}
    assert len(by_address) == len(ENTRIES) and not set(by_address) & set(code_at)
    routines_at = {}
    for kind, adapter in (('registers', register_adapter), ('interrupt', interrupt_adapter)):
        for entry in ENTRIES:
            if entry['kind'] == kind:
                name, code = adapter(entry)
                routines_at[entry['address']] = name
                section(f'.text.{name}', name, code)
    for address in sorted([*by_address, *code_at]):
        label = f'entry_{address:x}'
        if address in code_at:
            section(f'.{label}', label, code_at[address])
            continue
        entry = by_address[address]
        code = [f'.word {0xa000 | branch.get(address, 0) & 0xfff}   ! bra to the glue', 'nop']
        if address == 0x06d4:           # emulators intercept printing at this nop
            code.insert(0, 'nop')
        if address == 0x0fd2:           # print_return takes the status in R4
            code[1] = 'mov r0,r4'
        section(f'.{label}', label, code)
        routine = routines_at.get(address) or (
            c_symbol(entry['routine']) if entry['kind'] == 'call' else entry['routine'])
        section(f'.glue_{address:x}', f'glue_{address:x}', glue(entry, routine))
    return '\n'.join(lines)+'\n'


def assemble(branch):
    (BUILD/'entries.S').write_text(entry_source(branch))
    tool('gcc', '-m1', '-mb', '-c', BUILD/'entries.S', '-o', BUILD/'entries.o')


def read_sections(object_name):
    for line in tool('objdump', '-h', BUILD/object_name).splitlines():
        m = re.match(r'\s*\d+\s+(\S+)\s+([0-9a-f]+)(?:\s+[0-9a-f]+){3}\s+2\*\*(\d+)', line)
        if m and int(m[2], 16) and not m[1].startswith(('.comment', '.debug', '.stab')):
            yield object_name, m[1], int(m[2], 16), 1 << int(m[3])


def place(sections):
    """Give every section an address: [(address, object, name, size)]."""
    placed, taken = [], [(0, VECTORS_END)]
    for obj, name, size, _ in sections:
        if name.startswith('.entry_'):
            address = int(name.split('_')[1], 16)
            placed.append((address, obj, name, size))
            taken.append((address, address+size))
    taken.sort()
    gaps = []
    for (_, end), (start, _) in zip(taken, taken[1:]+[(ROM_SIZE, ROM_SIZE)]):
        assert end <= start, f'entries overlap at {start:#x}'
        if end < start:
            gaps.append((end, start))
    movable = [s for s in sections if not s[1].startswith('.entry_')]
    # Glue first, because it has the least choice; then by size. Sections of the
    # same size stay in link order. Each takes the gap it fills best.
    movable.sort(key=lambda s: (not s[1].startswith('.glue_'), -s[2]))
    for obj, name, size, align in movable:
        assert not name.startswith(('.data', '.bss')), 'a ROM has no writable globals'
        align = max(align, 4)
        choices = []
        for start, end in gaps:
            address = -(-start//align)*align
            if name.startswith('.glue_'):
                entry = int(name.split('_')[1], 16)
                address = max(address, -(-(entry-BRANCH_REACH)//4)*4)
                if abs(address-entry) > BRANCH_REACH:
                    continue
            if address+size <= end:
                choices.append((end-address-size, len(choices), address, (start, end)))
        if not choices:
            raise SystemExit(f'no room for {name} ({size} bytes)')
        _, _, address, gap = min(choices)
        gaps.remove(gap)
        gaps += [g for g in ((gap[0], address), (address+size, gap[1])) if g[0] < g[1]]
        placed.append((address, obj, name, size))
    return sorted(placed), sum(end-start for start, end in gaps)


def vector_table():
    """Reset address and stack pointer (twice), then 252 exception vectors."""
    return [RESET, 0, RESET, 0]+[VECTORS.get(v, FAULT) for v in range(4, 256)]


def link(placed):
    script = ['SECTIONS {', '.vectors 0 : {', *(f'LONG({v:#x});' for v in vector_table()), '}']
    script += [f'.piece{i} {address:#x} : {{ {BUILD/obj}({name}) }}'
               for i, (address, obj, name, _) in enumerate(placed)]
    script += [f'.pad {ROM_SIZE-1:#x} : {{ BYTE(0); }}',
               '/DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }', '}']
    (BUILD/'bios.ld').write_text('\n'.join(script)+'\n')
    elf, image = BUILD/'gloopy_bios.elf', BUILD/'gloopy_bios.bin'
    tool('ld', '-T', BUILD/'bios.ld', '-Map', BUILD/'gloopy_bios.map',
         BUILD/'combined.o', BUILD/'entries.o', '-o', elf)
    tool('objcopy', '-O', 'binary', elf, image)
    return elf, image.read_bytes()


def main():
    assemble({})                        # once for the sizes, with no branch distances
    placed, free = place([*read_sections('combined.o'), *read_sections('entries.o')])
    branch = {}
    for address, _, name, _ in placed:
        if name.startswith('.glue_'):
            entry = int(name.split('_')[1], 16)
            start = entry+2 if entry == 0x06d4 else entry
            branch[entry] = (address-start-4)//2
            assert -2048 <= branch[entry] <= 2047
    assemble(branch)
    elf, image = link(placed)
    assert len(image) == ROM_SIZE
    assert image[:VECTORS_END] == struct.pack('>256I', *vector_table())
    symbols = {name: int(value, 16) for value, _, name in
               (line.split() for line in tool('nm', elf).splitlines() if len(line.split()) == 3)}
    for address in [e['address'] for e in ENTRIES]+[*FIXED, *UNUSED]:
        assert symbols[f'entry_{address:x}'] == address
    print(f'{BUILD/"gloopy_bios.bin"}: {len(image)} bytes, {free} free')


main()
