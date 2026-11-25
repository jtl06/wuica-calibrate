# SPDX-License-Identifier: MIT
"""The raw counter events the probes read (move elimination, compare-and-branch fusion), per CPU, and which CPUs they were
tested on. Shared by the runner (which opens them), the validator (which checks the file names the right ones) and the report
(which marks readings from untested event codes)."""

# Intel family 6 models by core: Golden Cove and later P-cores (Alder Lake, Raptor Lake, Sapphire/Emerald Rapids, Meteor Lake,
# Granite Rapids), and the Skylake to Tiger Lake generation (Skylake, Kaby/Coffee/Comet Lake, Cannon Lake, Ice Lake client and
# server, Tiger Lake, Rocket Lake)
GOLDEN_COVE = {0x97, 0x9A, 0xB7, 0xBA, 0xBF, 0x8F, 0xCF, 0xAA, 0xAC, 0xAD, 0xAE}
INTEL_CORE = {0x4E, 0x5E, 0x55, 0x8E, 0x9E, 0xA5, 0xA6, 0x66, 0x7D, 0x7E, 0x6A, 0x6C, 0x8C, 0x8D, 0xA7}
# the CPUs on which these event codes were checked against known behavior: (vendor, family, model)
TESTED = {('GenuineIntel', 6, 0x9A): 'Alder Lake (i7-12650H)', ('GenuineIntel', 6, 0x6A): 'Ice Lake-SP (Xeon Gold 6314U)',
          ('AuthenticAMD', 0x19, 0x44): 'Zen 3+ (Ryzen 7 7735U)'}


def probe_events(vendor, family, model):
    """{'issued', 'executed', 'retired_ops'}: raw configs (umask << 8 | event) for this CPU, only those it is known to have"""
    if vendor == 'GenuineIntel' and family == 6:
        if model in GOLDEN_COVE:
            return {'issued': '0x01ae', 'executed': '0x01b1', 'retired_ops': '0x02c2'}
        if model in INTEL_CORE:
            return {'issued': '0x010e', 'executed': '0x01b1', 'retired_ops': '0x02c2'}
    if vendor == 'AuthenticAMD' and family >= 0x17:
        return {'retired_ops': '0x00c1'}
    return {}


def tested(vendor, family, model):
    """whether the event codes for this CPU were tested on one of the development machines"""
    return (vendor, family, model) in TESTED


# instruction-set levels (as /proc/cpuinfo names the features), and which corpus binaries a CPU with features `eff` can run
L2 = {'cx16', 'lahf_lm', 'popcnt', 'pni', 'ssse3', 'sse4_1', 'sse4_2'}
L3 = L2 | {'avx', 'avx2', 'bmi1', 'bmi2', 'f16c', 'fma', 'abm', 'movbe', 'xsave'}
L4 = L3 | {'avx512f', 'avx512bw', 'avx512cd', 'avx512dq', 'avx512vl'}


def binary_needs(isa, req, eff):
    """the CPU features a binary needs: its configuration's level (isa) and what its own code uses (req: corpus.json "binaries",
    "requires" and "proven_unused"). A feature proven unused (a benchmark machine lacked it and still ran the binary to completion)
    is waived, except AVX-512 extensions on a CPU that has some of AVX-512 but not all of what the binary's code uses: the proof
    came from CPUs without any AVX-512."""
    out = set(req.get('requires', [])) | {'x86-64': set(), 'x86-64-v3': L3, 'x86-64-v4': L4}[isa]
    if 'avx512f' in eff:
        out |= {f for f in req.get('proven_unused', []) if f.startswith('avx512')}
    return out


def runnable_loops(corpus, eff):
    """the corpus loops whose binary a CPU with features eff can run (the same in every mode)"""
    req = corpus.get('binaries', {})
    return [x for x in corpus['loops'] if binary_needs(x['isa'], req.get(x['bin'], {}), eff) <= set(eff)]
