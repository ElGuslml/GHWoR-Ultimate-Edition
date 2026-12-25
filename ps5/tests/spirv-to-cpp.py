"""Turns the small integer compute shader of a texture load (SPIR-V words in a C header) into C++, so that a test can
run the very code the console runs. It knows only the instructions that shader has, and stops at any other."""
import re
import sys

# The second argument is the function's name, for a test with several shaders.
name_of = sys.argv[2] if len(sys.argv) > 2 else 'LoadShader'
header = open(sys.argv[1]).read()
w = [int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]{8}\b', header[header.index('{'):])]
ops, i = [], 5
while i < len(w):
    n = w[i] >> 16
    ops.append((w[i] & 0xffff, w[i + 1:i + n]))
    i += n

builtin, offsets, sets, types, storage, var_type, width, const = {}, {}, {}, {}, {}, {}, {}, {}
for o, a in ops:
    if o == 71 and a[1] == 11: builtin[a[0]] = a[2]
    elif o == 71 and a[1] == 34: sets[a[0]] = a[2]
    elif o == 72 and a[2] == 35: offsets[a[0], a[1]] = a[3]
    elif o == 16: local = a[2:]
    elif 19 <= o <= 33: types[a[0]] = (o, a[1:])
    elif o == 43: const[a[1]] = [a[2]]
    elif o == 44: const[a[1]] = [const[x][0] for x in a[2:]]
    elif o == 59: storage[a[1]], var_type[a[1]] = a[2], a[0]
    # The results of the instructions below: a scalar or a vector.
    if o in (43, 44, 61, 79, 80, 81, 124, 128, 130, 132, 134, 154, 166, 170, 171, 172, 174, 194, 195, 196, 197, 199, 245, 12, 112, 133, 142, 169):
        t = types[a[0]]
        width[a[1]] = t[1][1] if t[0] == 23 else 1


def v(x, k=0):
    return f'{const[x][k]}u' if x in const else f'v{x}[{k}]'


BINARY = {128: '+', 130: '-', 132: '*', 134: '/', 166: '|', 170: '==', 171: '!=', 172: '>', 174: '>=', 194: '>>', 196: '<<', 197: '|', 199: '&'}
phis, block, body, declared, pointer = {}, 0, [], [], {}
for o, a in ops:
    if o == 248: block = a[0]
    elif o == 245: phis.setdefault(block, []).append((a[1], dict(zip(a[3::2], a[2::2]))))


def go(to):
    sets_, takes = '', ''
    for r, sources in phis.get(to, []):
        for k in range(width[r]):
            sets_ += f'const uint32_t t{r}_{k} = {v(sources[block], k)}; '
            takes += f'v{r}[{k}] = t{r}_{k}; '
    return f'{{ {sets_}{takes}goto L{to}; }}'


inside = False
for o, a in ops:
    if o == 54: inside = True
    if not inside or o in (54, 56, 246, 247): continue
    if o == 248:
        block = a[0]
        body.append(f'[[maybe_unused]] L{block}:;')
    elif o == 249: body.append(go(a[0]))
    elif o == 250: body.append(f'if ({v(a[0])}) {go(a[1])} else {go(a[2])}')
    elif o == 251: body.append(''.join(f'if ({v(a[0])} == {x}u) {go(l)} ' for x, l in zip(a[2::2], a[3::2])) + go(a[1]))
    elif o == 253: body.append('return;')
    elif o == 65:  # a pointer: into the push constants, a built-in input or a buffer of uint4
        base, index = a[2], a[3:]
        if storage[base] == 9:
            struct_type = types[var_type[base]][1][1]
            at = f'{offsets[struct_type, const[index[0]][0]] // 4}' + (f' + {v(index[1])}' if len(index) > 1 else '')
            pointer[a[1]] = ('push', at)
        elif storage[base] == 1: pointer[a[1]] = (f'in{builtin[base]}', v(index[0]))
        else:
            assert len(index) == 2
            pointer[a[1]] = (('dest', 'source')[sets[base]], v(index[1]))
    elif o == 62:
        name, at = pointer[a[0]]
        body.append(f'{name}.Store({at}, {{{", ".join(v(a[1], k) for k in range(4))}}});')
    elif o == 99:  # a texel of a 2D r32ui image
        body.append(f'dest.Write({v(a[1], 0)}, {v(a[1], 1)}, {v(a[2], 0)});')
    elif o == 61 and types[a[0]][0] == 25: pass  # the image itself
    elif o == 245: declared.append(a[1])
    else:
        r = a[1]
        declared.append(r)
        n = width[r]
        if o == 61:
            if a[2] not in pointer: values = [f'in{builtin[a[2]]}[{k}]' for k in range(n)]
            elif pointer[a[2]][0] in ('dest', 'source'): values = [f'{pointer[a[2]][0]}.Load({pointer[a[2]][1]})[{k}]' for k in range(n)]
            else: values = [f'{pointer[a[2]][0]}[{pointer[a[2]][1]} + {k}]' for k in range(n)]
        elif o in BINARY: values = [f'uint32_t({v(a[2], k)} {BINARY[o]} {v(a[3], k)})' for k in range(n)]
        elif o == 195: values = [f'uint32_t(int32_t({v(a[2], k)}) >> {v(a[3], k)})' for k in range(n)]
        elif o == 12 and a[3] == 75: values = [f'uint32_t({v(a[4], k)} ? 31 - __builtin_clz({v(a[4], k)}) : -1)' for k in range(n)]
        elif o == 112: values = [f'Bits(float({v(a[2], k)}))' for k in range(n)]
        elif o == 133: values = [f'Bits(Float({v(a[2], k)}) * Float({v(a[3], k)}))' for k in range(n)]
        elif o == 142: values = [f'Bits(Float({v(a[2], k)}) * Float({v(a[3])}))' for k in range(n)]
        elif o == 169: values = [f'({v(a[2], k if width[a[2]] > 1 else 0)} ? {v(a[3], k)} : {v(a[4], k)})' for k in range(n)]
        elif o == 124: values = [v(a[2], k) for k in range(n)]
        elif o == 154: values = ['uint32_t(' + ' || '.join(v(a[2], k) for k in range(width[a[2]])) + ')']
        elif o == 79: values = [v(a[2], x) if x < width[a[2]] else v(a[3], x - width[a[2]]) for x in a[4:]]
        elif o == 80: values = [v(x, k) for x in a[2:] for k in range(width[x])]
        elif o == 81: values = [v(a[2], a[3])]
        else: raise SystemExit(f'instruction {o} is not known')
        assert len(values) == n
        body.append('{ const uint32_t t[] = {' + ', '.join(values) + '}; ' + ''.join(f'v{r}[{k}] = t[{k}]; ' for k in range(n)) + '}')
print('// Made by spirv-to-cpp.py.')
if name_of == 'LoadShader': print(f'inline constexpr uint32_t kGroupX = {local[0]}, kGroupY = {local[1]};')
assert local[:2] == [4, 32]
used = sorted({n for n in builtin.values() if n in (24, 26, 27, 28)})
print('// Built-in inputs used:', used)
image = any(o == 99 for o, a in ops)
print(f"inline void {name_of}(const uint32_t* push, const uint32_t (&in28)[3], const Buffer& source, {'Image' if image else 'Buffer'}& dest) {{")
for r in declared: print(f'  uint32_t v{r}[{width[r]}] = {{}};')
print('  ' + '\n  '.join(body))
print('}')
