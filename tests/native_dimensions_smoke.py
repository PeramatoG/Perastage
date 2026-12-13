#!/usr/bin/env python3
# This file is part of Perastage. License: GPL-3.0-or-later.
"""Exercise the native dimension tool, table and viewport on a fixed Xvfb desktop."""

import argparse
from ctypes.util import find_library
import json
import math
import os
from pathlib import Path
import subprocess
import tempfile
import time
import zipfile

from native_layout_alignment_smoke import NativeInput, fixture


def wait_for(check, description, timeout=20):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if result := check():
            return result
        time.sleep(.15)
    raise AssertionError(description)


def exercise(app, directory, native):
    project = fixture(directory)
    with zipfile.ZipFile(project) as archive:
        members = {name: archive.read(name) for name in archive.namelist()}
    config = json.loads(members['config.json'])
    config['layout_view_mode'] = '2d_layout_view'
    members['config.json'] = json.dumps(config).encode()
    with zipfile.ZipFile(project, 'w') as archive:
        for name, contents in members.items():
            archive.writestr(name, contents)
    env = dict(os.environ)
    for key in ['XDG_CACHE_HOME', 'XDG_CONFIG_HOME', 'XDG_DATA_HOME', 'XDG_STATE_HOME']:
        env[key] = str(directory / key)
    log_path = directory / 'application.log'

    def records():
        try:
            with zipfile.ZipFile(project) as archive:
                config = json.loads(archive.read('config.json'))
                return json.loads(config.get('technical_dimensions', '{"records":[]}'))['records']
        except (FileNotFoundError, zipfile.BadZipFile):
            return []

    def save_then(check, description):
        native.chord('Control_L', 's')

        def saved():
            data = records()
            return data if check(data) else None

        return wait_for(saved, description)

    with log_path.open('w') as log:
        process = subprocess.Popen([str(app), str(project)], cwd=app.parent, env=env, stdout=log, stderr=log)
        try:
            wait_for(lambda: 'fixture render metrics:' in log_path.read_text(errors='replace'),
                     'The standalone 2D viewport did not render')
            native.click(615, 66)  # Primary tool, initially Aligned.
            native.click(640, 230)
            native.click(840, 230)
            native.click(740, 285)
            created, = save_then(lambda data: len(data) == 1, 'The viewport did not save a dimension')
            assert created['kind'] == 2 and created['plane'] == 0
            assert created['first'] != created['second'] and created['layerUuid']

            native.click(633, 66)  # Dimension split button.
            native.click(720, 176)  # Manage Dimensions.
            native.click(383, 212)
            native.click(383, 212)
            native.chord('Control_L', 'a')
            native.chord('1')
            native.chord('2')
            native.chord('Return')
            edited, = save_then(lambda data: len(data) == 1 and
                                math.isclose(math.dist(data[0]['first'], data[0]['second']), 12),
                                'A typed distance did not update point B')
            assert edited['id'] == created['id'] and edited['first'] == created['first']
            assert edited['offset'] == created['offset']

            native.click(541, 66)  # Select tool.
            native.move(640, 230)
            native.button()
            native.move(666, 260)
            native.button(False)
            dragged, = save_then(lambda data: len(data) == 1 and data[0]['first'] != edited['first'],
                                 'Point A handle did not move')
            assert dragged['second'] == edited['second']
            assert dragged['first'][2] == edited['first'][2]
            assert dragged['offset'] == edited['offset']

            native.move(666, 260)
            native.button()
            native.move(690, 285)
            native.chord('Escape')
            native.button(False)
            native.chord('Control_L', 's')
            assert records() == [dragged]

            native.click(666, 260)
            native.chord('Control_L', 'c')
            native.chord('Control_L', 'v')
            original, duplicate = save_then(lambda data: len(data) == 2, 'Copy/Paste did not duplicate the dimension')
            assert original == dragged
            assert duplicate['id'] != original['id']
            assert dict(duplicate, id=original['id']) == original

            native.chord('Delete')
            save_then(lambda data: len(data) == 1, 'Delete did not remove the pasted dimension')
            native.chord('Control_L', 'z')
            save_then(lambda data: len(data) == 2, 'Undo did not restore the deleted dimension')

        except Exception:
            print(log_path.read_text(errors='replace'))
            raise
        finally:
            process.terminate()
            process.wait(timeout=5)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--app', type=Path, required=True)
    args = parser.parse_args()
    if not os.environ.get('DISPLAY') or not find_library('X11') or not find_library('Xtst'):
        print('SKIP: native dimensions smoke requires X11 and XTest')
        return 77
    native = NativeInput()
    try:
        with tempfile.TemporaryDirectory(prefix='perastage-native-dimensions-') as directory:
            exercise(args.app.resolve(), Path(directory), native)
    finally:
        native.x.XCloseDisplay(native.display)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
