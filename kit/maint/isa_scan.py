#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""isa_scan.py ROOT OUT.json [BIN...]: the instruction-set extensions each binary's own code uses (on the build machine).

For every binary ROOT/bin/LIB.CONFIG, disassembles its driver and library objects (ROOT/build/LIB.CONFIG/*.o; not the
harness's main.o, and not the static C runtime, whose CPU-specific code is selected at run time by CPUID) with objdump and
lists the CPUID features of the instructions found, as /proc/cpuinfo names them. The runner then runs a binary only if the
CPU has every feature listed, except those proven unused: a feature that one of the benchmark's machines lacks although the
binary ran to completion there (corpus.py records which). Writes {"BIN": ["avx2", "sha_ni", ...]}."""
import json, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

SSE3 = {'addsubps', 'addsubpd', 'haddps', 'haddpd', 'hsubps', 'hsubpd', 'lddqu', 'movddup', 'movshdup', 'movsldup', 'fisttp'}
SSSE3 = {'pabsb', 'pabsw', 'pabsd', 'palignr', 'phaddw', 'phaddd', 'phaddsw', 'phsubw', 'phsubd', 'phsubsw', 'pmaddubsw', 'pmulhrsw',
         'pshufb', 'psignb', 'psignw', 'psignd'}
SSE41 = {'blendps', 'blendpd', 'blendvps', 'blendvpd', 'dpps', 'dppd', 'extractps', 'insertps', 'movntdqa', 'mpsadbw', 'packusdw',
         'pblendvb', 'pblendw', 'pcmpeqq', 'pextrb', 'pextrd', 'pextrq', 'phminposuw', 'pinsrb', 'pinsrd', 'pinsrq', 'pmaxsb', 'pmaxsd',
         'pmaxud', 'pmaxuw', 'pminsb', 'pminsd', 'pminud', 'pminuw', 'pmovsxbw', 'pmovsxbd', 'pmovsxbq', 'pmovsxwd', 'pmovsxwq',
         'pmovsxdq', 'pmovzxbw', 'pmovzxbd', 'pmovzxbq', 'pmovzxwd', 'pmovzxwq', 'pmovzxdq', 'pmuldq', 'pmulld', 'ptest', 'roundps',
         'roundpd', 'roundss', 'roundsd'}
SSE42 = {'pcmpestri', 'pcmpestrm', 'pcmpistri', 'pcmpistrm', 'pcmpgtq', 'crc32'}
SCALAR = {'popcnt': 'popcnt', 'lzcnt': 'abm', 'movbe': 'movbe', 'andn': 'bmi1', 'bextr': 'bmi1', 'blsi': 'bmi1', 'blsmsk': 'bmi1',
          'blsr': 'bmi1', 'tzcnt': 'bmi1', 'bzhi': 'bmi2', 'mulx': 'bmi2', 'pdep': 'bmi2', 'pext': 'bmi2', 'rorx': 'bmi2', 'sarx': 'bmi2',
          'shlx': 'bmi2', 'shrx': 'bmi2', 'adcx': 'adx', 'adox': 'adx', 'rdrand': 'rdrand', 'rdseed': 'rdseed', 'crc32': 'sse4_2',
          'aesenc': 'aes', 'aesenclast': 'aes', 'aesdec': 'aes', 'aesdeclast': 'aes', 'aesimc': 'aes', 'aeskeygenassist': 'aes',
          'pclmulqdq': 'pclmulqdq', 'sha1rnds4': 'sha_ni', 'sha1nexte': 'sha_ni', 'sha1msg1': 'sha_ni', 'sha1msg2': 'sha_ni',
          'sha256rnds2': 'sha_ni', 'sha256msg1': 'sha_ni', 'sha256msg2': 'sha_ni', 'gf2p8affineqb': 'gfni', 'gf2p8affineinvqb': 'gfni',
          'gf2p8mulb': 'gfni'}
AVX2_ONLY = {'vbroadcasti128', 'vperm2i128', 'vpermd', 'vpermq', 'vpermps', 'vpermpd', 'vpblendd', 'vpsllvd', 'vpsllvq', 'vpsravd',
             'vpsrlvd', 'vpsrlvq', 'vpmaskmovd', 'vpmaskmovq', 'vinserti128', 'vextracti128', 'vpbroadcastb', 'vpbroadcastw',
             'vpbroadcastd', 'vpbroadcastq', 'vgatherdps', 'vgatherdpd', 'vgatherqps', 'vgatherqpd', 'vpgatherdd', 'vpgatherdq',
             'vpgatherqd', 'vpgatherqq', 'vbroadcastss_reg'}
AVX512X = {  # AVX-512 extensions beyond x86-64-v4 (F, CD, BW, DQ, VL)
    'avx512vbmi': {'vpermb', 'vpermi2b', 'vpermt2b', 'vpmultishiftqb'},
    'avx512_vbmi2': {'vpcompressb', 'vpcompressw', 'vpexpandb', 'vpexpandw', 'vpshldw', 'vpshldd', 'vpshldq', 'vpshrdw', 'vpshrdd',
                     'vpshrdq', 'vpshldvw', 'vpshldvd', 'vpshldvq', 'vpshrdvw', 'vpshrdvd', 'vpshrdvq'},
    'avx512_bitalg': {'vpopcntb', 'vpopcntw', 'vpshufbitqmb'},
    'avx512_vpopcntdq': {'vpopcntd', 'vpopcntq'},
    'avx512ifma': {'vpmadd52luq', 'vpmadd52huq'},
    'avx512_bf16': {'vcvtne2ps2bf16', 'vcvtneps2bf16', 'vdpbf16ps'},
}
VNNI = {'vpdpbusd', 'vpdpbusds', 'vpdpwssd', 'vpdpwssds'}
V4 = ['avx512f', 'avx512cd', 'avx512bw', 'avx512dq', 'avx512vl']
LINE = re.compile(r'^\s*[0-9a-f]+:\s+(?:\{\w+\}\s+)?([a-z][a-z0-9_.]*)\s*(.*)$')


def features(insns):
    f = set()
    for mn, ops in insns:
        mn = mn.split('.')[0]
        evex = bool(re.search(r'\bzmm\d|\bk[1-7]\b|\{k[1-7]\}|\{1to\d+\}|\b[xy]mm(1[6-9]|2\d|3[01])\b', ops))
        if mn in SCALAR:
            f.add(SCALAR[mn])
        base = mn[1:] if mn.startswith('v') else mn
        if mn.startswith('v') and mn not in ('verr', 'verw', 'vmcall', 'vmlaunch', 'vmresume', 'vmxoff', 'vmread', 'vmwrite'):
            f.add('avx')
            if evex or mn.startswith(('vpternlog', 'vpermi2', 'vpermt2', 'vpcompress', 'vpexpand', 'vcompress', 'vexpand', 'vprol', 'vpror',
                                      'vpmovq', 'vpmovd', 'vpmovw', 'vpmovus', 'vpmovs', 'vpmovm2', 'vpmovb2m', 'vpmovd2m', 'vpmovq2m',
                                      'vpmovw2m', 'vextracti32x', 'vextracti64x', 'vinserti32x', 'vinserti64x', 'vextractf32x',
                                      'vextractf64x', 'vinsertf32x', 'vinsertf64x', 'vbroadcasti32x', 'vbroadcasti64x', 'vbroadcastf32x',
                                      'vbroadcastf64x', 'vpconflict', 'vplzcnt', 'vrcp14', 'vrsqrt14', 'vgetexp', 'vgetmant', 'vscalef',
                                      'vfixupimm', 'vrange', 'vreduce', 'vfpclass', 'vdbpsadbw', 'vpabsq', 'vpmaxsq', 'vpmaxuq',
                                      'vpminsq', 'vpminuq', 'vpmullq', 'vcvtqq', 'vcvtuqq', 'vcvtpd2qq', 'vcvtpd2uqq', 'vcvtps2qq',
                                      'vcvtps2uqq', 'vcvttpd2qq', 'vcvttpd2uqq', 'vcvttps2qq', 'vcvttps2uqq', 'vcvtudq', 'vcvtusi',
                                      'vcvtpd2udq', 'vcvtps2udq', 'vcvttpd2udq', 'vcvttps2udq', 'vcvtss2usi', 'vcvtsd2usi', 'vpsraq',
                                      'vpsravq', 'valign', 'vshuf32x4', 'vshuf64x2', 'vpermw', 'vpsllvw', 'vpsrlvw', 'vpsravw',
                                      'vpcmpu', 'vpcmpb', 'vpcmpw', 'vpcmpd', 'vpcmpq', 'vptestm', 'vptestnm', 'vpblendm', 'vblendm',
                                      'vmovdqu8', 'vmovdqu16', 'vmovdqu32', 'vmovdqu64', 'vmovdqa32', 'vmovdqa64', 'vpandd', 'vpandq',
                                      'vpandnd', 'vpandnq', 'vpord', 'vporq', 'vpxord', 'vpxorq', 'vpmadd52', 'vpopcnt', 'vpshufbitqmb')):
                f.update(V4)
            for ext, s in AVX512X.items():
                if mn in s:
                    f.add(ext)
                    f.update(V4)
            if mn in VNNI:
                f.add('avx512_vnni' if evex else 'avx_vnni')
            if mn.startswith(('vfmadd', 'vfmsub', 'vfnmadd', 'vfnmsub')):
                f.add('fma')
            if mn in ('vcvtph2ps', 'vcvtps2ph'):
                f.add('f16c')
            if mn.startswith('vaes'):
                f.add('aes')
                if 'ymm' in ops or 'zmm' in ops:
                    f.add('vaes')
            if mn == 'vpclmulqdq':
                f.add('pclmulqdq')
                if 'ymm' in ops or 'zmm' in ops:
                    f.add('vpclmulqdq')
            if mn.startswith('vgf2p8'):
                f.add('gfni')
            if mn in AVX2_ONLY or (mn.startswith('vp') and 'ymm' in ops) or mn.startswith(('vpgather', 'vgather')):
                f.add('avx2')
            if mn in ('vbroadcastss', 'vbroadcastsd') and '[' not in ops:
                f.add('avx2')
        if base in SSE3 and not mn.startswith('v'):
            f.add('pni')
        if base in SSSE3 and not mn.startswith('v'):
            f.add('ssse3')
        if base in SSE41 and not mn.startswith('v'):
            f.add('sse4_1')
        if base in SSE42 and not mn.startswith('v'):
            f.add('sse4_2')
    return f


def scan(root, b):
    d = os.path.join(root, 'build', b)
    objs = sorted(os.path.join(d, o) for o in os.listdir(d) if o.endswith('.o') and o != 'main.o')
    r = subprocess.run(['objdump', '-d', '-M', 'intel', '--no-show-raw-insn'] + objs, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                       universal_newlines=True)
    insns = []
    for line in r.stdout.split('\n'):
        m = LINE.match(line)
        if m:
            insns.append((m.group(1), m.group(2)))
    return b, sorted(features(insns)), len(insns)


def main(root, out, *bins):
    bins = bins or sorted(os.listdir(os.path.join(root, 'bin')))
    res = {}
    with ThreadPoolExecutor(int(os.environ.get('JOBS', '6'))) as ex:
        for b, f, n in ex.map(lambda b: scan(root, b), bins):
            res[b] = f
            if not n:
                print('no instructions found:', b, file=sys.stderr)
    json.dump(res, open(out, 'w'), indent=0, sort_keys=True)
    print(len(res), 'binaries')


if __name__ == '__main__':
    main(*sys.argv[1:])
