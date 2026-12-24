#!/usr/bin/env python3
"""An order of the game's functions in the program that keeps calls short: one within 2 KB takes 2 bytes, else 4.
order.py OBJDUMP ELF ORDER_H [SECONDS]: reads a finished board build and writes order.h, the last include of the sketch.
An old order.h keeps working when the code changes, it only saves a little less. It changes no instruction, only where the functions lie.
How: the assembler sorts the numbered subsections of a section, and the section attribute goes to it word for word.
"""
import collections, math, random, re, subprocess, sys, time

Reach = 2040

def read(objdump, elf):
    """Functions in program memory with their sizes, and how often each calls or jumps to each."""
    text = subprocess.run([objdump, "-d", elf], capture_output=True, text=True, check=True).stdout
    symbols = subprocess.run([objdump, "-t", elf], capture_output=True, text=True, check=True).stdout
    code = set(re.findall(r" F \S+\s+\S+ (?:\.hidden )?(\S+)$", symbols, re.M))   # tables lie between the functions
    start, calls, f = {}, collections.Counter(), None
    for l in text.splitlines():
        if m := re.match(r"([0-9a-f]+) <(.*)>:", l):
            f = m[2]
            if int(m[1], 16) < 0x20000000 and f in code: start[f] = int(m[1], 16)
        elif m := re.match(r"\s*[0-9a-f]+:\s+[0-9a-f ]+?\s*\t(jal|j)\s+(?!t0)[^<]*<([^>+]+)>", l):
            if m[2] != f: calls[f, m[2]] += 1
    names = sorted(start, key=start.get)
    size = {a: start[b] - start[a] for a, b in zip(names, names[1:])}
    return size, {k: n for k, n in calls.items() if k[0] in size and k[1] in size}

def plain(name):
    """The name in the source, None for what order.h can not name: library functions in a namespace, copies made by the compiler."""
    m = re.fullmatch(r"_ZL?(\d+)(\w+)", name)
    return m[2][:int(m[1])] if m and not m[2].startswith("gfx_") else None   # gfx_: Device.h renames these

def arrange(size, calls, seconds):
    twice = collections.Counter(map(plain, size))   # two functions of one name: order.h can not tell them apart
    names = [n for n in size if plain(n) and twice[plain(n)] == 1]
    at = {n: i for i, n in enumerate(names)}
    sizes = [size[n] for n in names]
    edges = [(at[a], at[b], n) for (a, b), n in calls.items() if a in at and b in at]
    near = [[] for _ in names]
    for a, b, _ in edges: near[a].append(b); near[b].append(a)
    def score(order):
        place, p = [0] * len(order), 0
        for i in order: place[i] = p; p += sizes[i]
        s = 0
        for a, b, n in edges:   # the part of the caller from where the call is short
            part = min(place[a] + sizes[a], place[b] + Reach) - max(place[a], place[b] - Reach)
            if part > 0: s += n * part / sizes[a]
        return s
    order = list(range(len(names)))
    now = most = score(order)
    best, t0 = order, time.time()
    while (t := (time.time() - t0) / seconds) < 1:
        new = order[:]
        i, k = random.randrange(len(new)), random.choice((1, 1, 1, 2, 4))
        part = new[i:i + k]
        del new[i:i + k]
        to = random.randrange(len(new) + 1)
        if near[part[0]] and random.random() < .7:   # next to one it calls or that calls it
            n = random.choice(near[part[0]])
            if n not in part: to = max(0, new.index(n) + random.randint(-3, 4))
        new[to:to] = part
        s = score(new)
        if s >= now or random.random() < math.exp((s - now) / (6 * (1 - t) ** 2 + .05)):
            order, now = new, s
            if s > most: most, best = s, new
    return [plain(names[i]) for i in best], score(list(range(len(names)))), most

if __name__ == "__main__":
    objdump, elf, out = sys.argv[1:4]
    random.seed(1)
    names, before, after = arrange(*read(objdump, elf), float(sys.argv[4]) if len(sys.argv) > 4 else 50)
    with open(out, "w") as f:
        f.write("// Made by tools/order.py. Do not edit. The order of the functions in the program: calls within 2 KB take 2 bytes instead of 4.\n"
                "// A function that is gone: take its line out, or make the file again.\n"
                '#define AT(f, n) decltype(f) f __attribute__((section(".text.aw,\\"ax\\",@progbits\\n\\t.subsection " #n "\\n#")));\n')
        f.writelines(f"AT({n}, {i})\n" for i, n in enumerate(names))
        f.write("#undef AT\n")
    print(f"{len(names)} functions, short calls about {before:.0f} before, {after:.0f} after")
