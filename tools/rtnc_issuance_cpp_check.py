#!/usr/bin/env python3
"""Compile standalone C++ and compare its reward stream with frozen Python.

Default: every height from genesis through one block after primary issuance.
--quick checks knots, correction boundaries, milestones and adjacent heights.
Temporary binaries/fixtures are deleted on exit; no chain data is opened.
"""

import argparse
import os
from pathlib import Path
import shlex
import struct
import subprocess
import sys
import tempfile
import time

from rtnc_issuance_frozen_reference import COIN, END, FINAL, TARGETS, Schedule


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def boundary_heights(schedule):
    centers = {0, 1, END, END+1}
    for x in schedule.xs:
        centers.update((x, x+1))
    for lo, hi, _ in schedule.corrections:
        centers.update((lo, hi))
    centers.update(h for h, _ in TARGETS)
    return sorted({h+d for h in centers for d in (-1, 0, 1)
                   if 0 <= h+d <= END+1})


def write_fixture(path, schedule, queries):
    with path.open('w', encoding='ascii', newline='\n') as output:
        output.write(f'1 {END} {COIN} {FINAL}\n{len(schedule.knots)}\n')
        for x, value in schedule.knots:
            output.write(f'{x} {value}\n')
        output.write(f'{len(schedule.corrections)}\n')
        for lo, hi, delta in schedule.corrections:
            output.write(f'{lo} {hi} {delta}\n')
        output.write(f'{len(queries)}\n')
        output.write('\n'.join(map(str, queries))+'\n')


def compare_stream(stream, heights, oracle, progress):
    """Read a bounded amount at a time; never save the full reward stream."""
    iterator = iter(heights)
    checked = 0
    pending = b''
    for chunk in iter(lambda: stream.read(65536), b''):
        chunk = pending + chunk
        complete = len(chunk) - len(chunk) % 8
        pending = chunk[complete:]
        for (actual,) in struct.iter_unpack('<q', chunk[:complete]):
            try:
                height = next(iterator)
            except StopIteration:
                raise AssertionError('C++ emitted extra rewards') from None
            expected = oracle(height)
            require(actual == expected,
                    f'Height {height}: C++ {actual}, Python {expected}')
            checked += 1
            if progress and checked % 1_000_000 == 0:
                print(f'Compared {checked:,} heights...', flush=True)
    require(not pending, 'Truncated binary reward record')
    require(next(iterator, None) is None, 'C++ reward stream ended early')
    return checked


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--quick', action='store_true')
    parser.add_argument('--core', action='store_true',
                        help='Compile and qualify the reusable core function')
    args = parser.parse_args()
    started = time.monotonic()
    schedule = Schedule()  # Verifies frozen table SHA256 before any build.
    queries = boundary_heights(schedule)
    for h, target in TARGETS:
        require(schedule.total(h) == target, f'Python target {h}')
    source = Path(__file__).with_name('rtnc_issuance_cpp_reference.cpp')
    require(source.is_file(), f'Missing C++ source: {source}')
    compiler = shlex.split(os.environ.get('CXX', 'c++'))
    require(bool(compiler), 'CXX is empty')
    mode = '--quick' if args.quick else '--full'
    heights = queries if args.quick else range(END+2)
    print('Building standalone C++20 evaluator with undefined-behavior checks...', flush=True)
    with tempfile.TemporaryDirectory(prefix='rtnc-issuance-cpp-') as temp:
        root = Path(temp)
        binary = root / ('issuance-check.exe' if os.name == 'nt' else 'issuance-check')
        fixture = root / 'integer-fixture.txt'
        write_fixture(fixture, schedule, queries)
        core_src = source.resolve().parents[1] / 'src'
        core_flags = (['-DRTNC_CHECK_PRIMARY_CORE', '-I', str(core_src),
                       str(core_src / 'consensus/rtnc_subsidy.cpp')]
                      if args.core else [])
        print('Arithmetic target: '+('compiled core' if args.core else 'standalone reference'), flush=True)
        subprocess.run(compiler + core_flags + ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
                       '-fsanitize=undefined', '-fno-sanitize-recover=undefined',
                       str(source), '-o', str(binary)], check=True)
        print(f'Comparing {len(heights):,} heights against the frozen Python reader.', flush=True)
        print('Full mode can take several minutes; progress appears every million heights.', flush=True)
        process = subprocess.Popen([str(binary), str(fixture), mode], stdout=subprocess.PIPE)
        try:
            require(process.stdout is not None, 'Missing C++ stdout')
            checked = compare_stream(process.stdout, heights, schedule.reward,
                                     progress=not args.quick)
            process.stdout.close()
            require(process.wait() == 0, 'C++ evaluator or sanitizer failed')
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
    print(f'PASS: {checked:,} C++ rewards match Python exactly ({time.monotonic()-started:.1f}s).')
    if args.quick:
        print('Boundary comparison only. Run without --quick for every primary block.')
    else:
        print('Every primary block checked; all four cumulative totals exact.')
        print('Non-increasing rewards; final primary reward exactly 0.75 RTNC.')
    print('Qualification only; no active mining or validation call sites changed.')


if __name__ == '__main__':
    main()
