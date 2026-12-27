#!/usr/bin/env python3
"""An order of the game's functions in the program that keeps calls short: one within 2 KB takes 2 bytes, else 4.
order.py OBJDUMP ELF ORDER_H [SECONDS [SEED]]: reads a finished board build and writes order.h, the last include of the sketch.
Build the ELF with an empty order.h first when a function of the old one is gone. The search (order.cpp) runs 4 times side by side,
the best goes into ORDER_H. How many bytes it saves only a build shows: try some seeds. Some orders do not link ("3 bytes required for alignment").
An old order.h keeps working when the code changes, it only saves a little less. It changes no instruction, only where the functions lie.
How: the assembler sorts the numbered subsections of a section, and the section attribute goes to it word for word.
The compiler's own helpers that save and restore registers at the start and end of functions take part too, as a copy in order.h:
those that restore are jumped to from about 200 places.
"""
import collections, os, re, subprocess, sys, tempfile

Bare = ("loop", "setup", "osSystickHandler", "DMA1_Channel3_IRQHandler")   # names without C++ marks
Save = """__riscv_save_12: addi sp,sp,-64; li t1,0; sw s11,12(sp); j 1f
__riscv_save_11: __riscv_save_10: __riscv_save_9: __riscv_save_8: addi sp,sp,-64; li t1,-16; 1: sw s10,16(sp); sw s9,20(sp); sw s8,24(sp); sw s7,28(sp); j 2f
__riscv_save_7: __riscv_save_6: __riscv_save_5: __riscv_save_4: addi sp,sp,-64; li t1,-32; 2: sw s6,32(sp); sw s5,36(sp); sw s4,40(sp); sw s3,44(sp); sw s2,48(sp); sw s1,52(sp); sw s0,56(sp); sw ra,60(sp); sub sp,sp,t1; jr t0
__riscv_save_3: __riscv_save_2: __riscv_save_1: __riscv_save_0: addi sp,sp,-16; sw s2,0(sp); sw s1,4(sp); sw s0,8(sp); sw ra,12(sp); jr t0"""
Restore = """__riscv_restore_12: lw s11,12(sp); addi sp,sp,16
__riscv_restore_11: __riscv_restore_10: __riscv_restore_9: __riscv_restore_8: lw s10,0(sp); lw s9,4(sp); lw s8,8(sp); lw s7,12(sp); addi sp,sp,16
__riscv_restore_7: __riscv_restore_6: __riscv_restore_5: __riscv_restore_4: lw s6,0(sp); lw s5,4(sp); lw s4,8(sp); lw s3,12(sp); addi sp,sp,16
__riscv_restore_3: __riscv_restore_2: __riscv_restore_1: __riscv_restore_0: lw s2,0(sp); lw s1,4(sp); lw s0,8(sp); lw ra,12(sp); addi sp,sp,16; ret"""
RestoreSize = 36   # bytes

def read(objdump, elf):
    """Functions in program memory with their sizes, and every call or jump to another one: (caller, place in it, called)."""
    text = subprocess.run([objdump, "-d", "-M", "xw", elf], capture_output=True, text=True, check=True).stdout
    symbols = subprocess.run([objdump, "-t", elf], capture_output=True, text=True, check=True).stdout
    code = set(re.findall(r" F \S+\s+\S+ (?:\.hidden )?(\S+)$", symbols, re.M))   # tables lie between the functions
    start, calls, f = {}, [], None
    for l in text.splitlines():
        if m := re.match(r"([0-9a-f]+) <(?!\.L)(.*)>:", l):   # .L: a place in a function (tools/board.py has the linker keep them)
            f = m[2]
            if int(m[1], 16) < 0x20000000 and f in code: start[f] = int(m[1], 16)
        elif m := re.match(r"\s*([0-9a-f]+):\s+[0-9a-f ]+?\s*\t(jal|j)\s+(?!t0)[^<]*<([^>+]+)>", l):
            if m[3] != f: calls.append((f, int(m[1], 16), m[3]))
    names = sorted(start, key=start.get)
    size = {a: start[b] - start[a] for a, b in zip(names, names[1:])}
    return size, [(a, at - start[a], b) for a, at, b in calls if a in size]

def plain(name):
    """The name in the source, None for what order.h can not name: library functions in a namespace, copies made by the compiler."""
    if name in Bare: return name
    m = re.fullmatch(r"_ZL?(\d+)(\w+)", name)
    return m[2][:int(m[1])] if m and not m[2].startswith("gfx_") else None   # gfx_: Device.h renames these

def arrange(size, calls, seconds, seed):
    twice = collections.Counter(map(plain, size))   # two functions of one name: order.h can not tell them apart
    names = [n for n in size if plain(n) and twice[plain(n)] == 1] + [None]   # None: the helpers that restore
    at = {n: i for i, n in enumerate(names)}
    sizes = [size[n] if n else RestoreSize for n in names]
    calls = [(at[a], o, len(names) - 1 if b.startswith("__riscv_restore") else at.get(b)) for a, o, b in calls if a in at]
    calls = [c for c in calls if c[2] is not None]
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(["c++", "-O2", "-std=c++17", os.path.join(os.path.dirname(os.path.abspath(__file__)), "order.cpp"), "-o", d + "/order"], check=True)
        with open(d + "/in", "w") as f:
            f.write(f"{len(names)} {len(calls)}\n{' '.join(map(str, sizes))}\n" + "".join("%d %d %d\n" % c for c in calls))
        runs = [subprocess.Popen([d + "/order", d + "/in", f"{d}/{i}", str(seed * 4 + i), str(seconds)], stdout=subprocess.PIPE, text=True) for i in range(4)]
        found = [tuple(map(int, r.communicate()[0].split())) for r in runs]
        i = max(range(4), key=lambda i: found[i][1])
        order = [names[int(l)] for l in open(f"{d}/{i}")]
    return [n and plain(n) for n in order], *found[i], len(calls)

def helpers(n):
    """The helpers as assembler text: the saving ones behind everything (they are called through t0, always 4 bytes), the restoring ones at place n."""
    labels = lambda t: ", ".join(re.findall(r"__riscv_\w+(?=:)", t))
    rows = ['.section .text.aw,"ax",@progbits', ".subsection 900", ".globl " + labels(Save), *Save.split("\n"),
            f".subsection {n}", ".globl " + labels(Restore), *Restore.split("\n"), ".text"]
    return "asm(\n" + "".join('  "' + r.replace('"', '\\"') + '\\n"\n' for r in rows) + ");\n"

if __name__ == "__main__":
    objdump, elf, out = sys.argv[1:4]
    names, before, after, count = arrange(*read(objdump, elf), float(sys.argv[4]) if len(sys.argv) > 4 else 30, int(sys.argv[5]) if len(sys.argv) > 5 else 1)
    with open(out, "w") as f:
        f.write("// Made by tools/order.py. Do not edit. The order of the functions in the program: calls within 2 KB take 2 bytes instead of 4.\n"
                "// A function that is gone: take its line out, or make the file again.\n"
                '#define AT(f, n) decltype(f) f __attribute__((section(".text.aw,\\"ax\\",@progbits\\n\\t.subsection " #n "\\n#")));\n')
        f.writelines(f"AT({n}, {i})\n" if n else "// The compiler's helpers that save and restore registers (libgcc's save-restore.S), here so that they lie close too.\n" + helpers(i) for i, n in enumerate(names))
        f.write("#undef AT\n")
    print(f"{len(names)} functions, short calls {before} before, {after} after, of {count}")
