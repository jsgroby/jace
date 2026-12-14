#!/usr/bin/env python3
"""Check score orientation, runtime/compiled agreement and parameter isolation."""
import math, pathlib, re, subprocess, tempfile, sys
bindir = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv)>1 else pathlib.Path("build/release").resolve()
suffix = ".exe" if (bindir/"eval-fixed.exe").exists() else ""
root = pathlib.Path(__file__).resolve().parents[2]
params = re.findall(r'PARAM\((\w+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\)', (root/'eval_params.def').read_text())
weights = [int(p[1]) for p in params]
fens = re.findall(r'^"(.*)",$', (root/'tests/qsearch_positions.inc').read_text(), re.M)
# Quiet legal positions with either side to move test score orientation.
paired = fens.copy()
quiet = 'rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2'
paired += [quiet, quiet.replace(' w ', ' b ')]
with tempfile.TemporaryDirectory() as tmp:
    dataset = pathlib.Path(tmp)/'sample.tsv'
    dataset.write_text(''.join(f'{[0,0.5,1][i%3]}\t{fen}\n' for i,fen in enumerate(paired)))
    def run(name, requests):
        return subprocess.check_output([str(bindir/(name+suffix)), str(dataset)], input=requests, text=True).splitlines()
    fixed = list(map(int, run('eval-fixed', '0\n')))
    request = ' '.join(map(str, [0,*weights]))+'\n'
    actual = list(map(int, run('eval-tune', request)))
    assert actual == fixed, 'Mutable/default evaluation differs from production'
    # On this color-symmetric board the embedded model values the move.
    assert actual[-2:] == [6, -6], 'White-relative neural tempo changed'
    # The last FEN parsed must not supply the accumulator for earlier rows.
    dataset.write_text(''.join(f'0.5\t{fen}\n' for fen in reversed(paired)))
    assert list(map(int, run('eval-fixed', '0\n'))) == fixed[::-1]
    dataset.write_text(''.join(f'{[0,0.5,1][i%3]}\t{fen}\n' for i,fen in enumerate(paired)))
    changed = weights.copy(); changed[0] = max(int(params[0][2]), weights[0]-4)
    requests = ' '.join(map(str,[0,*changed]))+'\n'+request
    values = list(map(int, run('eval-tune', requests)))
    assert values[:len(actual)] != actual, 'Parameter perturbation ineffective'
    assert values[len(actual):] == actual, 'Weights or pawn scores leaked between requests'
    mse = float(run('eval-tune', ' '.join(map(str,[1,*weights]))+'\n')[0])
    expected = sum((1/(1+10**(-score/400))-[0,0.5,1][i%3])**2 for i,score in enumerate(actual))/len(actual)
    assert math.isclose(mse,expected,rel_tol=1e-12)
print(f'PASS: {len(actual)} scores; compiled/runtime equality, White orientation, reset/cache isolation, exact MSE')
