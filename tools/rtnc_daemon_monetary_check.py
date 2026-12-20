#!/usr/bin/env python3
"""Qualify the opt-in monetary daemon using a NEW isolated regtest datadir.

Build bitcoind/bitcoin-cli first. Run from the rtnc-core repository root.
Requires only Python's standard library and the committed frozen reference.
Never accepts an existing datadir. No wallet is created. P2P is disabled.
Only this script's own foreground child is stopped or killed.
Keeps its temporary test data and copies non-secret logs to the report folder.
Simulates process interruption, not physical power loss or storage failure.
"""

import argparse
import base64
from datetime import datetime, timezone
from decimal import Decimal
import http.client
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import sys
import tempfile
import time
import traceback
import urllib.error
import urllib.request


class QualificationError(RuntimeError):
    pass


class RPCError(QualificationError):
    def __init__(self, error):
        self.code = error.get('code')
        super().__init__(f"RPC {self.code}: {error.get('message')}")


def require(condition, message):
    if not condition:
        raise QualificationError(message)


def atomic(value):
    amount = Decimal(str(value)) * 100_000_000
    require(amount == amount.to_integral_value(), 'Non-atomic RPC amount')
    return int(amount)


def unused_port():
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        return sock.getsockname()[1]


class Node:
    def __init__(self, binary, workdir):
        self.binary = binary
        self.workdir = workdir
        self.datadir = workdir/'chain'
        self.datadir.mkdir()
        self.cookie = workdir/'rpc.cookie'
        self.process = None
        self.console = None
        self.port = None
        self.phase_log = None
        self.sequence = 0
        self.opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))

    def rpc(self, method, params=None, timeout=60):
        require(self.cookie.is_file(), 'RPC cookie is not ready')
        # Credentials stay in this private temporary directory and HTTP header.
        auth = base64.b64encode(self.cookie.read_bytes().strip()).decode('ascii')
        payload = json.dumps({'jsonrpc': '1.0', 'id': 'rtnc-qualification',
                              'method': method, 'params': params or []}).encode()
        request = urllib.request.Request(f'http://127.0.0.1:{self.port}/', payload,
            {'Authorization': 'Basic '+auth, 'Content-Type': 'application/json'})
        try:
            with self.opener.open(request, timeout=timeout) as response:
                raw = response.read()
        except urllib.error.HTTPError as error:
            raw = error.read()
        result = json.loads(raw, parse_float=Decimal)
        if result.get('error'):
            raise RPCError(result['error'])
        return result['result']

    def launch(self, name, monetary=True, extra=()):
        require(self.process is None, 'A child node is already tracked')
        self.sequence += 1
        self.port = unused_port()
        self.cookie.unlink(missing_ok=True)
        self.phase_log = self.workdir/f'{self.sequence:02d}-{name}.log'
        self.console = self.phase_log.open('wb')
        command = [str(self.binary), f'-datadir={self.datadir}', '-regtest',
            '-daemon=0', '-server=1', '-listen=0', '-connect=0', '-maxconnections=0',
            '-dnsseed=0', '-discover=0', '-disablewallet=1', '-persistmempool=0',
            f'-rpcport={self.port}', '-rpcbind=127.0.0.1', '-rpcallowip=127.0.0.1',
            f'-rpccookiefile={self.cookie}', '-printtoconsole=1', '-debug=coindb',
            '-dbbatchsize=1', '-dbcrashratio=0']
        if monetary:
            command.append('-rtncmonetarytest=1')
        # Replace existing options, so no duplicate-value interpretation is needed.
        for option in extra:
            key = option.split('=', 1)[0]
            command = [arg for arg in command if arg.split('=', 1)[0] != key]
            command.append(option)
        self.process = subprocess.Popen(command, stdin=subprocess.DEVNULL,
                                        stdout=self.console, stderr=subprocess.STDOUT)
        return self.phase_log

    def ready(self, expected_height=None, timeout=120):
        deadline = time.monotonic()+timeout
        last = ''
        while time.monotonic() < deadline:
            if self.process.poll() is not None:
                raise QualificationError(f'Node exited before RPC readiness; inspect {self.phase_log}')
            try:
                info = self.rpc('getblockchaininfo', timeout=3)
                require(info['chain'] == 'regtest', 'Wrong RPC network')
                if expected_height is None or info['blocks'] == expected_height:
                    return info
                last = f"height {info['blocks']}, expected {expected_height}"
            except RPCError as error:
                if error.code != -28:
                    raise
                last = str(error)
            except (OSError, urllib.error.URLError, http.client.HTTPException,
                    json.JSONDecodeError, QualificationError) as error:
                if isinstance(error, RPCError):
                    raise
                last = type(error).__name__
            time.sleep(0.1)
        raise QualificationError(f'RPC readiness timed out ({last}); inspect {self.phase_log}')

    def reap(self, timeout=60):
        require(self.process is not None, 'No tracked child to wait for')
        code = self.process.wait(timeout=timeout)
        self.console.close()
        self.console = None
        self.process = None
        return code

    def stop(self):
        if self.process is None:
            return
        if self.process.poll() is None:
            try:
                self.rpc('stop', timeout=10)
            except (OSError, urllib.error.URLError, http.client.HTTPException):
                pass
        require(self.reap() == 0, 'Normal node shutdown returned an error')

    def cleanup(self):
        if self.process is None:
            return
        try:
            if self.process.poll() is None:
                self.process.terminate()
            self.reap(timeout=20)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.reap(timeout=20)


def inventory(node, reference, height):
    outputs = []
    for h in range(1, height+1):
        block_hash = node.rpc('getblockhash', [h])
        block = node.rpc('getblock', [block_hash, 2])
        require(len(block['tx']) == 1, f'Unexpected fee transactions at height {h}')
        coinbase = block['tx'][0]
        require(atomic(coinbase['vout'][0]['value']) == reference.reward(h),
                f'Coinbase subsidy mismatch at height {h}')
        require(coinbase['vout'][0]['scriptPubKey']['hex'] == '51', 'Wrong mining output script')
        outputs.append((coinbase['txid'], reference.reward(h), h))
    return outputs


def checkpoint(node, reference, label, height, expected_tip=None, expected_outputs=None,
               expected_utxo_hash=None):
    info = node.ready(height)
    require(expected_tip is None or info['bestblockhash'] == expected_tip,
            f'{label}: best-block hash changed')
    network = node.rpc('getnetworkinfo')
    require(network['connections'] == 0, 'Test node unexpectedly has P2P connections')
    require(atomic(network['relayfee']) == 1000, 'Relay-fee baseline differs from 1000 units/kvB')
    require(node.rpc('getmempoolinfo')['size'] == 0, 'Test mempool is not empty')
    template = node.rpc('getblocktemplate', [{'rules': ['segwit']}])
    require(template['height'] == height+1, 'Wrong template height')
    require(template['coinbasevalue'] == reference.reward(height+1), 'Wrong next-block reward')
    stats = node.rpc('gettxoutsetinfo')
    require(stats['bestblock'] == info['bestblockhash'], 'UTXO view is on another tip')
    require(atomic(stats['total_amount']) == reference.total(height), 'Outstanding supply differs from reference')
    require(stats['txouts'] == height, 'Unexpected number of miner outputs in UTXO set')
    utxo_hash = stats.get('hash_serialized_3') or stats.get('muhash')
    require(bool(utxo_hash), 'Missing UTXO-set fingerprint')
    require(expected_utxo_hash is None or utxo_hash == expected_utxo_hash,
            f'{label}: UTXO-set fingerprint changed')
    outputs = expected_outputs if expected_outputs is not None else inventory(node, reference, height)
    for txid, value, h in outputs:
        coin = node.rpc('gettxout', [txid, 0, True])
        require(coin is not None and coin['coinbase'], f'Missing miner output at height {h}')
        require(atomic(coin['value']) == value and coin['scriptPubKey']['hex'] == '51',
                f'Wrong miner output at height {h}')
        require(coin['confirmations'] == height-h+1, 'Wrong miner output confirmations')
    require(node.rpc('verifychain', [4, 0]) is True, 'Daemon verifychain failed')
    print(f'PASS: {label}; height {height}, supply {reference.total(height)} atomic units.', flush=True)
    return {'name': label, 'height': height, 'tip': info['bestblockhash'],
            'supply_atomic': reference.total(height), 'miner_outputs': len(outputs),
            'utxo_hash': utxo_hash}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report-dir', type=Path,
                        help='Parent folder for a unique report copy (no cookies or databases copied)')
    args = parser.parse_args()
    root = Path.cwd().resolve()
    require((root/'src/consensus/rtnc_subsidy.h').is_file(), 'Run from rtnc-core repository root')
    binary = root/'build-recovery-verify/bin/rtncd'
    require(binary.is_file() and os.access(binary, os.X_OK), 'Build rtncd first')
    require(subprocess.run(['git', 'merge-base', '--is-ancestor', '6582eb326f', 'HEAD'],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0,
            'Expected the qualified monetary checkpoint 6582eb326f or a descendant')
    sys.path.insert(0, str(root/'tools'))
    from rtnc_issuance_frozen_reference import Schedule
    reference = Schedule()
    workdir = Path(tempfile.mkdtemp(prefix='rtnc-daemon-monetary-')).resolve()
    node = Node(binary, workdir)
    report = {'status': 'RUNNING', 'git_head': subprocess.check_output(
        ['git', 'rev-parse', 'HEAD'], text=True).strip(),
        'git_status': subprocess.check_output(['git', 'status', '--porcelain'], text=True),
        'workdir': str(workdir), 'checks': []}
    print('Fresh private test datadir:', node.datadir, flush=True)
    print('Logs and evidence retained under:', workdir, flush=True)
    exit_code = 1
    try:
        node.launch('fresh')
        node.ready(0)
        descriptor = node.rpc('getdescriptorinfo', ['raw(51)'])['descriptor']
        hashes = node.rpc('generatetodescriptor', [3, descriptor])
        require(len(hashes) == 3, 'Initial mining count mismatch')
        mined3 = checkpoint(node, reference, 'fresh mining', 3, hashes[-1])
        report['checks'].append(mined3)
        node.stop()

        node.launch('restart')
        report['checks'].append(checkpoint(node, reference, 'normal restart', 3, hashes[-1],
                                           expected_utxo_hash=mined3['utxo_hash']))
        hashes = node.rpc('generatetodescriptor', [2, descriptor])
        tip5 = hashes[-1]
        mined5 = checkpoint(node, reference, 'mining after restart', 5, tip5)
        report['checks'].append(mined5)
        node.stop()

        rejected_log = node.launch('wrong-mode', monetary=False)
        require(node.reap(timeout=60) != 0, 'Wrong monetary mode was not rejected')
        require('Monetary test mode differs' in rejected_log.read_text(encoding='utf-8', errors='replace'),
                'Wrong-mode exit did not report the expected mode mismatch')
        report['checks'].append({'name': 'wrong-mode refusal', 'passed': True})
        print('PASS: wrong-mode startup refused.', flush=True)

        node.launch('after-mode-refusal')
        report['checks'].append(checkpoint(node, reference, 'history after mode refusal', 5, tip5,
                                           expected_utxo_hash=mined5['utxo_hash']))
        node.stop()

        for flag, label in (('-reindex-chainstate=1', 'chainstate reindex'),
                            ('-reindex=1', 'full reindex')):
            node.launch(label.replace(' ', '-'), extra=(flag,))
            report['checks'].append(checkpoint(node, reference, label, 5, tip5,
                                               expected_utxo_hash=mined5['utxo_hash']))
            node.stop()

        crash_log = node.launch('partial-write-crash', extra=('-dbcrashratio=1',))
        node.ready(5)
        print('Mining 16 more private blocks before the controlled crash...', flush=True)
        hashes = node.rpc('generatetodescriptor', [16, descriptor])
        require(len(hashes) == 16, 'Crash-stage mining did not finish')
        tip21 = hashes[-1]
        expected_outputs = inventory(node, reference, 21)  # Read-only; do NOT flush coins yet.
        print('Triggering the deliberate partial coins-database write interruption...', flush=True)
        try:
            node.rpc('gettxoutsetinfo', timeout=30)
        except (OSError, urllib.error.URLError, http.client.HTTPException, json.JSONDecodeError):
            pass
        require(node.reap(timeout=60) == 0, 'Crash injector returned an unexpected exit code')
        require('Simulating a crash. Goodbye.' in crash_log.read_text(encoding='utf-8', errors='replace'),
                'The intended partial-write crash point was not observed')
        report['checks'].append({'name': 'partial-write crash hook', 'passed': True})
        print('PASS: intended partial-write crash hook observed.', flush=True)

        replay_log = node.launch('replay-recovery')
        node.ready(21)
        report['checks'].append(checkpoint(node, reference, 'crash replay recovery',
                                           21, tip21, expected_outputs))
        require('Replaying blocks' in replay_log.read_text(encoding='utf-8', errors='replace'),
                'Startup did not exercise interrupted-flush replay')
        require('Rolling forward' in replay_log.read_text(encoding='utf-8', errors='replace'),
                'Replay did not exercise the roll-forward path')
        node.stop()
        report['checks'].append({'name': 'replay and roll-forward log evidence', 'passed': True})
        report['status'] = 'PASS'
        report['final_height'] = 21
        report['final_tip'] = tip21
        report['final_supply_atomic'] = reference.total(21)
        exit_code = 0
        print('PASS: daemon monetary mining, restart, both reindexes and crash replay.', flush=True)
    except Exception as error:
        report['status'] = 'FAIL'
        report['error'] = f'{type(error).__name__}: {error}'
        print('QUALIFICATION FAILED:', report['error'], flush=True)
        traceback.print_exc()
    finally:
        try:
            node.cleanup()
        except Exception as error:
            report['cleanup_error'] = f'{type(error).__name__}: {error}'
            report['status'] = 'FAIL'
            exit_code = 1
        report['finished_utc'] = datetime.now(timezone.utc).isoformat()
        summary = workdir/'summary.json'
        summary.write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
        if args.report_dir:
            destination = args.report_dir.expanduser().resolve()/workdir.name
            destination.mkdir(parents=True, exist_ok=False)
            shutil.copyfile(summary, destination/'summary.json')
            for log in workdir.glob('*.log'):
                shutil.copyfile(log, destination/log.name)
            # Debug logs contain test diagnostics, never copy RPC cookies or databases.
            debug = node.datadir/'regtest/debug.log'
            if debug.is_file():
                shutil.copyfile(debug, destination/'debug.log')
            print('Report copy:', destination/'summary.json', flush=True)
        print('Original evidence:', summary, flush=True)
        print('This tests process interruption; physical power-loss qualification remains separate.', flush=True)
    return exit_code


if __name__ == '__main__':
    raise SystemExit(main())
