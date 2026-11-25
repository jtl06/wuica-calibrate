# SPDX-License-Identifier: MIT
"""launch.py [--pad N] --pairs PAIRS BIN ARGS...: runs a corpus binary with a reproducible memory layout (method "fixed-layout").

The harness's buffers are static (a fixed address in every run), but the stack is not: the kernel places it at a random address
in every process (address-space layout randomization), and its position within the page also depends on the environment and
the arguments. Loops that keep data on the stack (spilled registers, local arrays) then run at different speeds from one process
to the next when the stack lands differently against cache lines, 4 KiB pages or the static buffers. This launcher removes all
three sources: it turns randomization off for the process it starts (personality(ADDR_NO_RANDOMIZE), which needs no privilege),
replaces the environment with a fixed one, and starts the binary from its own directory as ./NAME, so that the strings at the top
of the stack, and so the stack pointer at every instruction, are the same in every run and wherever the package is unpacked.
--pad N adds an N-byte environment string, which moves the whole stack down by N bytes rounded to 16: the layouts the runner
measures. --pairs P sets RL_PAIRS, the size pairs the harness reads; nothing else of the caller's environment reaches the
binary. The binary's arguments and environment are exactly

    argv  ./NAME  CPU (4 digits)  ARGS...
    envp  LC_ALL=C  RL_PAIRS=P  RL_LAYOUT=<N times x>

The runner (kit/runner.py) starts the binaries the same way itself: the same argv and envp (argv_for, env_for), from the binary's
directory, with randomization turned off in the child before exec (fixed_layout_child), so that no Python process starts per
binary; the stack's start address is the same either way. This script is the stand-alone form. The benchmark's original
measurements were made without it."""
import ctypes, os, sys

ADDR_NO_RANDOMIZE = 0x0040000
METHOD = 'fixed-layout'


def env_for(pad, pairs):
    """the binary's whole environment, in this order (it decides the stack's layout)"""
    env = {'LC_ALL': 'C', 'RL_PAIRS': pairs}
    env['RL_LAYOUT'] = 'x' * pad  # always present (empty for pad 0), so that pad 0 and pad N differ only in its length
    return env


def argv_for(binary, args):
    """(directory, argv): the binary is started from its own directory as ./NAME, the CPU number at a fixed width"""
    d, name = os.path.split(os.path.abspath(binary))
    args = list(args)
    if args and args[0].isdigit():
        args[0] = '%04d' % int(args[0])  # the CPU number at a fixed width (the harness reads it with atoi)
    return d, ['./' + name] + args


def exec_fixed(binary, args, pad, pairs):
    """replaces this process with BINARY ARGS at the fixed layout `pad` (does not return)"""
    libc = ctypes.CDLL(None, use_errno=True)
    cur = libc.personality(0xffffffff)
    if cur == -1 or libc.personality(cur | ADDR_NO_RANDOMIZE) == -1:
        sys.stderr.write('launch.py: personality(ADDR_NO_RANDOMIZE) failed (errno %d)\n' % ctypes.get_errno())
        os._exit(126)
    d, av = argv_for(binary, args)
    os.chdir(d)
    os.execve(av[0], av, env_for(pad, pairs))


def main(argv):
    pad, pairs = 0, None
    while argv[:1] in (['--pad'], ['--pairs']) and len(argv) > 1:
        if argv[0] == '--pad':
            pad = int(argv[1])
        else:
            pairs = argv[1]
        argv = argv[2:]
    if not argv or pairs is None:
        sys.exit('usage: launch.py [--pad N] --pairs PAIRS BIN ARGS...')
    exec_fixed(argv[0], argv[1:], pad, pairs)


if __name__ == '__main__':
    main(sys.argv[1:])
