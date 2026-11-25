#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""gen.py OUTDIR: the pipeline probes, as one assembly file (OUTDIR/probes.s, GNU as, Intel syntax) and the list of probes
(OUTDIR/probes.json: name, family, ISA needed, parameter). The probe binary is harness.c + probes.s, built by package.sh
(gcc -O2 -static), so a recipient needs no assembler.

Each probe is a loop: its body, then `dec rcx; jnz`. The harness measures the slope of 256 -> 512 iterations (cycles and
instructions per iteration). rdi points at a 64 KiB zeroed load buffer, rsi at a 64 KiB store buffer (2 KiB past a page
start, so loads at rdi+X and stores at rsi+X never 4K-alias). Before the loop every general-purpose register used is zero,
xmm/ymm 0-12 and 13-14 hold 1.0f, xmm/ymm15 holds 1.0 (double); MXCSR has FTZ and DAZ set. The designs follow the
diagnoses made for wuica's models of the three development machines (in the wuica project): window probes (two independent multiply
chains with N fillers between them), scheduler probes (fillers that wait on the first chain), store-to-load forwarding,
move elimination by position, small loops across two cache lines, compare-with-memory and branch fusion, the fast-add
bypass, and the all-ones idiom."""
import json, os, sys

PROBES = []  # (name, family, isa, param, body)


def add(name, family, isa, param, body, pre=None):
    PROBES.append(dict(name=name, family=family, isa=isa, param=param, body=list(body), pre=pre))


GCHAINS = (20, 40)  # imul rax, rax (3 cycles each). Zen's per-ALU scheduler queues hold only about 20 waiting multiplies (a 40-long
#                     chain is not flat), while a wide front end needs the 40-long chain to fill a large reorder buffer before the
#                     chain ends: both are shipped, and the report uses the longest chain whose baseline is flat.
VCHAIN = 30  # vmulpd (3-4 cycles each): 90-120 cycles per chain
VA = ['vmulpd ymm0, ymm0, ymm15'] * VCHAIN
VB = ['vmulpd ymm1, ymm1, ymm15'] * VCHAIN

# 1. window probes: chain A, N fillers that do not depend on it, chain B. While A's head waits, every later instruction holds
#    its resources until A retires; B overlaps A only while A's tail, the fillers and B's head fit. The slowdown starts at the
#    first N that does not fit: the size of the resource the fillers use, minus the chain.
# 2. scheduler probes: the fillers wait on chain A's result (rax), so they sit in the scheduler; a control does the same work
#    without waiting.
for c in GCHAINS:
    CA, CB = ['imul rax, rax'] * c, ['imul rdx, rdx'] * c
    for n in range(0, 641, 16):
        add('win_rob_c%d_%03d' % (c, n), 'win_rob_c%d' % c, 'base', n, CA + ['nop'] * n + CB)
    for n in range(0, 321, 8):
        gf = [('lea r%d, [r13+r14]' % (8 + i % 5)) if i % 2 == 0 else ('mov r%d, qword ptr [rdi+%d]' % (8 + i % 5, 8 * (i % 64))) for i in range(n)]
        add('win_gpr_c%d_%03d' % (c, n), 'win_gpr_c%d' % c, 'base', n, CA + gf + CB)
    for n in range(0, 257, 8):
        add('win_ld_c%d_%03d' % (c, n), 'win_ld_c%d' % c, 'base', n, CA + ['prefetcht0 byte ptr [rdi+%d]' % (64 * (i % 64)) for i in range(n)] + CB)
    for n in range(0, 193, 8):
        add('win_st_c%d_%03d' % (c, n), 'win_st_c%d' % c, 'base', n, CA + ['mov qword ptr [rsi+%d], r13' % (8 * (i % 512)) for i in range(n)] + CB)
        add('rs_alu_c%d_%03d' % (c, n), 'rs_alu_c%d' % c, 'base', n, CA + ['cmp rax, r%d' % (13 + i % 3) for i in range(n)] + CB)
        add('rs_free_c%d_%03d' % (c, n), 'rs_free_c%d' % c, 'base', n, CA + ['cmp r13, r%d' % (14 + i % 2) for i in range(n)] + CB)
        add('rs_ld_c%d_%03d' % (c, n), 'rs_ld_c%d' % c, 'base', n, CA + ['mov r%d, qword ptr [rdi+rax*1+%d]' % (8 + i % 5, 8 * (i % 64)) for i in range(n)] + CB)
    for n in range(0, 129, 8):
        add('rs_st_c%d_%03d' % (c, n), 'rs_st_c%d' % c, 'base', n, CA + ['mov qword ptr [rsi+%d], rax' % (8 * i) for i in range(n)] + CB)
for n in range(0, 353, 8):
    vf = [('vpaddd ymm%d, ymm13, ymm14' % (2 + i % 10)) if i % 2 == 0 else ('vmovdqu ymm%d, ymmword ptr [rdi+%d]' % (2 + i % 10, 32 * (i % 64))) for i in range(n)]
    add('win_vec_%03d' % n, 'win_vec', 'avx2', n, VA + vf + VB)
    xf = ['vpaddd xmm%d, xmm13, xmm14' % (2 + i % 10) for i in range(n)]
    add('win_vecx_%03d' % n, 'win_vecx', 'avx', n, VA + xf + VB)

# 3. store-to-load forwarding: a chain runs through a store and a load (cycles per iteration = one round trip)
S = 'qword ptr [rsi+256]'
FWD = [
    ('st_q_q0', 'base', ['mov qword ptr [rsi+256], rax', 'add rax, qword ptr [rsi+256]']),
    ('st_q_d0', 'base', ['mov qword ptr [rsi+256], rax', 'add eax, dword ptr [rsi+256]']),
    ('st_q_d4', 'base', ['mov qword ptr [rsi+256], rax', 'add eax, dword ptr [rsi+260]']),
    ('st_q_d2', 'base', ['mov qword ptr [rsi+256], rax', 'add eax, dword ptr [rsi+258]']),
    ('st_q_b3', 'base', ['mov qword ptr [rsi+256], rax', 'movzx edx, byte ptr [rsi+259]', 'add rax, rdx']),
    ('st_d_w2', 'base', ['mov dword ptr [rsi+256], eax', 'movzx edx, word ptr [rsi+258]', 'add eax, edx']),
    ('st_w_b1', 'base', ['mov word ptr [rsi+256], ax', 'movzx edx, byte ptr [rsi+257]', 'add eax, edx']),
    ('st_x_d4', 'base', ['movdqu xmmword ptr [rsi+256], xmm0', 'mov eax, dword ptr [rsi+260]', 'movd xmm0, eax']),
    ('st_x_q8', 'base', ['movdqu xmmword ptr [rsi+256], xmm0', 'mov rax, qword ptr [rsi+264]', 'movq xmm0, rax']),
    ('st_x_x0', 'base', ['movdqu xmmword ptr [rsi+256], xmm0', 'paddd xmm0, xmmword ptr [rsi+256]']),
    ('ref_movd', 'base', ['movd xmm0, eax', 'movd eax, xmm0']),
    ('st_y_x16', 'avx2', ['vmovdqu ymmword ptr [rsi+256], ymm0', 'vpaddd xmm0, xmm0, xmmword ptr [rsi+272]']),
    ('st_y_y0', 'avx2', ['vmovdqu ymmword ptr [rsi+256], ymm0', 'vpaddd ymm0, ymm0, ymmword ptr [rsi+256]']),
    # failed forwarding: the load needs data from several stores
    ('st_4d_x', 'base', ['mov dword ptr [rsi+256], eax', 'mov dword ptr [rsi+260], eax', 'mov dword ptr [rsi+264], eax',
                         'mov dword ptr [rsi+268], eax', 'movdqu xmm0, xmmword ptr [rsi+256]', 'movd eax, xmm0']),
    ('st_2q_x', 'base', ['mov qword ptr [rsi+256], rax', 'mov qword ptr [rsi+264], rax', 'movdqu xmm0, xmmword ptr [rsi+256]', 'movq rax, xmm0']),
]
for name, isa, body in FWD:
    add(name, 'stf', isa, 0, body)
# failed forwarding as a throughput cost: k independent failures per iteration (no carried chain); interval = cycles / k
for k in (1, 2, 4):
    tf, tw = [], []
    for j in range(k):
        o = 256 + 64 * j
        tf += ['mov dword ptr [rsi+%d], r13d' % (o + 4 * i) for i in range(4)] + ['movdqu xmm%d, xmmword ptr [rsi+%d]' % (2 + j, o)]
        tw += ['mov qword ptr [rsi+%d], r13' % o, 'mov r%d, qword ptr [rsi+%d]' % (8 + j, o)]
    add('tfail_%d' % k, 'tfail', 'base', k, tf)
    add('tfwd_%d' % k, 'tfail', 'base', k, tw)

# 4. move elimination by position: 12 instructions, the first K are register moves (alternating destinations), the rest
#    independent adds (the ICX diagnosis's me11 set, with register sources: Golden Cove executes some adds of an immediate at
#    rename). Read with counters: moves executed = uops executed - (uops issued - K).
ADDS = ['add rax, r15', 'add rdx, r15', 'add rbx, r15', 'add rbp, r15', 'add r9, r15', 'add r10, r15', 'add r11, r15', 'add r12, r15'] * 2
for k in range(0, 13):
    mv = ['mov r8, r13' if i % 2 == 0 else 'mov r14, r13' for i in range(k)]
    add('me_g_%02d' % k, 'me', 'base', k, mv + ADDS[:12 - k])
for k in (0, 6, 12):
    mv = ['vmovdqa xmm%d, xmm13' % (i % 6) for i in range(k)]
    add('me_v_%02d' % k, 'me_v', 'avx', k, mv + ['vpaddd xmm%d, xmm%d, xmm14' % (6 + i % 3, 6 + i % 3) for i in range(12 - k)])

# 5. a small loop (21 bytes) at each 4-byte offset from a cache line: within one line or across two
for off in range(0, 64, 4):
    add('small4_off%02d' % off, 'small', 'base', off, ['add rax, 1', 'add rdx, 1', 'add rbx, 1', 'add rbp, 1'], pre=off)

# 6. compare with a memory operand and a conditional branch (never taken): fused into one op, or two
add('fus_mr', 'fusion', 'base', 4, ['cmp qword ptr [rdi+%d], r13' % (8 * i) if j == 0 else 'jb .X' for i in range(4) for j in (0, 1)])
add('fus_rm', 'fusion', 'base', 4, ['cmp r13, qword ptr [rdi+%d]' % (8 * i) if j == 0 else 'jb .X' for i in range(4) for j in (0, 1)])
add('fus_rr', 'fusion', 'base', 4, ['cmp r13, r14' if j == 0 else 'jb .X' for i in range(4) for j in (0, 1)])
add('fus_mi', 'fusion', 'base', 4, ['cmp qword ptr [rdi+%d], 1' % (8 * i) if j == 0 else 'ja .X' for i in range(4) for j in (0, 1)])

# 7. fast-add bypass: four dependent pairs per iteration on xmm0
PAIRS = [
    ('add_add', 'base', 'addss xmm0, xmm13', 'addss xmm0, xmm14'),
    ('mul_mul', 'base', 'mulss xmm0, xmm14', 'mulss xmm0, xmm14'),
    ('add_mul', 'base', 'addss xmm0, xmm13', 'mulss xmm0, xmm14'),
    ('mul_add', 'base', 'mulss xmm0, xmm14', 'addss xmm0, xmm13'),
    ('add_and', 'base', 'addps xmm0, xmm13', 'andps xmm0, xmm14'),
    ('and_and', 'base', 'andps xmm0, xmm14', 'andps xmm0, xmm14'),
    ('fma_fma', 'fma', 'vfmadd213ss xmm0, xmm14, xmm13', 'vfmadd213ss xmm0, xmm14, xmm13'),
    ('add_fma', 'fma', 'vaddss xmm0, xmm0, xmm13', 'vfmadd213ss xmm0, xmm14, xmm13'),
]
for name, isa, a, b in PAIRS:
    add('fa_' + name, 'fastadd', isa, 0, [a, b] * 4)

# 8. the all-ones idiom: is pcmpeq x, x recognized as independent of x?
add('ones_pcmpeqd_x', 'ones', 'base', 0, ['pcmpeqd xmm1, xmm1'] + ['paddd xmm1, xmm15'] * 8)
add('ones_ref_dep_x', 'ones', 'base', 0, ['paddd xmm1, xmm1'] + ['paddd xmm1, xmm15'] * 8)
add('ones_ref_zero_x', 'ones', 'base', 0, ['pxor xmm1, xmm1'] + ['paddd xmm1, xmm15'] * 8)
add('ones_vpcmpeqd_y', 'ones', 'avx2', 0, ['vpcmpeqd ymm1, ymm1, ymm1'] + ['vpaddd ymm1, ymm1, ymm15'] * 8)
add('ones_ref_dep_y', 'ones', 'avx2', 0, ['vpaddd ymm1, ymm1, ymm1'] + ['vpaddd ymm1, ymm1, ymm15'] * 8)
add('ones_ref_zero_y', 'ones', 'avx2', 0, ['vpxor ymm1, ymm1, ymm1'] + ['vpaddd ymm1, ymm1, ymm15'] * 8)

# 9. calibration: known latencies, to check the counters and the slope
add('lat_add', 'lat', 'base', 0, ['add rax, r13'] * 16)
add('lat_imul', 'lat', 'base', 0, ['imul rax, rax'] * 16)
add('lat_vmulpd', 'lat', 'avx', 0, ['vmulpd ymm0, ymm0, ymm15'] * 16)

GZERO = ['eax', 'edx', 'ebx', 'ebp', 'r8d', 'r9d', 'r10d', 'r11d', 'r12d', 'r13d', 'r14d', 'r15d']


def function(p):
    """one probe as a function f(rdi = loads, rsi = stores, rdx = iterations)."""
    n, vex = p['name'], p['isa'] != 'base'
    a = ['', '.globl pr_%s' % n, '.type pr_%s, @function' % n, 'pr_%s:' % n, 'push rbx', 'push rbp', 'push r12', 'push r13', 'push r14',
         'push r15', 'mov rcx, rdx'] + ['xor %s, %s' % (g, g) for g in GZERO]
    if vex:
        a += ['vmovups ymm%d, ymmword ptr [rip+prones]' % i for i in range(15)] + ['vmovupd ymm15, ymmword ptr [rip+prdone]']
    else:
        a += ['movups xmm%d, xmmword ptr [rip+prones]' % i for i in range(15)] + ['movupd xmm15, xmmword ptr [rip+prdone]']
    a.append('.p2align 6')
    if p['pre']:
        a.append('.nops %d' % p['pre'])
    a.append('.L%s:' % n)
    a += [x.replace('.X', '.L%s_x' % n) for x in p['body']]
    a += ['dec rcx', 'jnz .L%s' % n, '.L%s_x:' % n]
    if vex:
        a.append('vzeroupper')
    a += ['pop r15', 'pop r14', 'pop r13', 'pop r12', 'pop rbp', 'pop rbx', 'ret', '.size pr_%s, .-pr_%s' % (n, n)]
    return a


def main(out):
    os.makedirs(out, exist_ok=True)
    s = ['/* SPDX-License-Identifier: MIT */', '/* generated by kit/probes/gen.py: do not edit */', '.intel_syntax noprefix',
         '.section .rodata', '.balign 64', 'prones: .float 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0',
         'prdone: .double 1.0, 1.0, 1.0, 1.0', '.text']
    for p in PROBES:
        s += function(p)
    # the table the harness reads: name, family, isa, parameter, function
    s += ['', '.section .data.rel.ro', '.balign 8', '.globl PROBES', 'PROBES:']
    names = []
    for i, p in enumerate(PROBES):
        names.append('prs%d: .asciz "%s"' % (i, p['name']))
        s += ['.quad prs%d' % i, '.quad pr_%s' % p['name']]
    s += ['.globl NPROBES', '.balign 4', 'NPROBES: .long %d' % len(PROBES), '.section .rodata'] + names
    s += ['.section .note.GNU-stack,"",@progbits', '']
    open(os.path.join(out, 'probes.s'), 'w').write('\n'.join(s))
    with open(os.path.join(out, 'probes.json'), 'w') as f:
        f.write(listing())
    print(len(PROBES), 'probes')


def listing():
    """probes.json's exact text (the validator hashes it to check a result file's probes_sha256 in a repository checkout)"""
    lst = [{k: p[k] for k in ('name', 'family', 'isa', 'param')} for p in PROBES]
    return json.dumps({'format': 'wuica-probes 1', 'probes': lst}, indent=0) + '\n'


if __name__ == '__main__':
    main(sys.argv[1])
