import argparse
import json
import os
from pathlib import Path
import secrets
import shutil
import subprocess
import sys
import threading
import webbrowser
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer

ROOT = Path(__file__).resolve().parent


def build():
    compiler = shutil.which('g++') or shutil.which('clang++')
    if not compiler:
        sys.exit('A C++ compiler is needed. See README.md for setup instructions.')
    folder = ROOT / 'build'
    folder.mkdir(exist_ok=True)
    binary = folder / ('minesweeper.exe' if os.name == 'nt' else 'minesweeper')
    sources = [ROOT / 'src/main.cpp', ROOT / 'src/minesweeper.hpp']
    if not binary.exists() or any(p.stat().st_mtime > binary.stat().st_mtime for p in sources):
        print('Compiling the C++ engine...', flush=True)
        subprocess.run([compiler, '-std=c++17', '-O2', '-Wall', '-Wextra',
                        str(sources[0]), '-o', str(binary)], check=True)
    return binary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', type=int, default=8765)
    parser.add_argument('--no-open', action='store_true')
    args = parser.parse_args()
    engine = subprocess.Popen([str(build())], stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE, text=True, bufsize=1)
    lock = threading.Lock()

    class Handler(SimpleHTTPRequestHandler):
        def __init__(self, *a, **kw):
            super().__init__(*a, directory=str(ROOT / 'web'), **kw)

        def end_headers(self):
            self.send_header('Cache-Control', 'no-store')
            self.send_header('X-Content-Type-Options', 'nosniff')
            super().end_headers()

        def do_POST(self):
            if self.path != '/api':
                self.send_error(404)
                return

            expected = f'http://127.0.0.1:{self.server.server_port}'
            origin = self.headers.get('Origin')
            if origin and origin != expected:
                self.send_error(403, 'Use the local game tab.')
                return
            if self.headers.get('Content-Type', '').split(';')[0] != 'application/json':
                self.send_error(415)
                return
            try:
                length = int(self.headers.get('Content-Length', '0'))
                if not 0 < length <= 2048:
                    raise ValueError('Invalid request size')
                data = json.loads(self.rfile.read(length))
                action = data.get('action')
                if action == 'new':
                    values = [int(data[k]) for k in ('rows', 'cols', 'mines')]
                    if any(abs(v) > 10000 for v in values):
                        raise ValueError('Invalid board size')
                    command = 'NEW ' + ' '.join(map(str, values))
                    command += f' {int(bool(data.get("noGuess", True)))} {secrets.randbits(32)}'
                elif action in ('reveal', 'flag'):
                    r, c = int(data['r']), int(data['c'])
                    if abs(r) > 1000 or abs(c) > 1000:
                        raise ValueError('Invalid coordinates')
                    command = f'{action.upper()} {r} {c}'
                elif action in ('hint', 'state'):
                    command = action.upper()
                else:
                    raise ValueError('Unknown action')
                with lock:
                    engine.stdin.write(command + '\n')
                    engine.stdin.flush()
                    answer = engine.stdout.readline()
                if not answer:
                    raise RuntimeError('The C++ engine stopped.')
                payload = answer.encode()
                self.send_response(200)
                self.send_header('Content-Type', 'application/json')
                self.send_header('Content-Length', str(len(payload)))
                self.end_headers()
                self.wfile.write(payload)
            except (ValueError, KeyError, TypeError) as error:
                self.send_error(400, str(error))
            except (BrokenPipeError, RuntimeError) as error:
                self.send_error(500, str(error))

        def log_message(self, format, *args):
            if args and str(args[1]) not in ('200', '304'):
                super().log_message(format, *args)

    server = None
    try:
        server = ThreadingHTTPServer(('127.0.0.1', args.port), Handler)
        url = f'http://127.0.0.1:{server.server_port}'
        print(f'Meadow Mines is ready: {url}\nKeep this terminal open. Ctrl+C stops the game.', flush=True)
        if not args.no_open:
            webbrowser.open(url)
        server.serve_forever()
    except KeyboardInterrupt:
        print('\nClosing Meadow Mines.')
    finally:
        if server:
            server.server_close()
        engine.terminate()
        engine.wait()


if __name__ == '__main__':
    main()
