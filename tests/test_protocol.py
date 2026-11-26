import json
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from run import build

engine = subprocess.Popen([str(build())], stdin=subprocess.PIPE, stdout=subprocess.PIPE,text=True, bufsize=1)

def command(text):
    engine.stdin.write(text + '\n')
    engine.stdin.flush()
    return json.loads(engine.stdout.readline())

try:
    initial = command('STATE')
    assert len(initial['cells']) == 81 and set(initial['cells']) == {-1}
    flagged = command('FLAG 0 0')
    assert flagged['flags'] == 1 and flagged['cells'][0] == -2
    assert command('REVEAL 0 0')['status'] == 0
    command('FLAG 0 0')
    total = 0
    for rows, cols, mines in [(9,9,10), (16,16,40), (16,30,99), (12,12,24)]:
        for seed in range(1, 7):
            state = command(f'NEW {rows} {cols} {mines} 1 {seed}')
            assert state['status'] == 0 and len(state['cells']) == rows*cols
            state = command(f'REVEAL {rows//2} {cols//2}')
            assert state['status'] in (1,2)
            # A browser must not receive hidden mine locations during play.
            assert all(value >= -2 for value in state['cells'])
            for step in range(rows*cols):
                if state['status'] == 2:
                    break
                state = command('HINT')
                assert state['hintCells'], state['message']
                targets = state['hintCells']
                action = 'REVEAL' if state['hintKind'] == 'safe' else 'FLAG'
                for cell in targets:
                    state = command(f'{action} {cell//cols} {cell%cols}')
            assert state['status'] == 2
            assert state['revealed'] == rows*cols-mines
            assert state['flags'] == mines
            total += 1
    print(f'PASS: {total} complete games won through the JSON hint interface, without hidden board data')
finally:
    engine.terminate()
    engine.wait()
