#!/usr/bin/env python3
"""Drive the real wxWidgets editor under a clean 1600x1000 Xvfb display.

Uses standard-library X11/XTest bindings, the production toolbar and PSTG saves;
there are no production test hooks or alternate document/rendering paths.
"""
import argparse
import copy
import ctypes as C
from ctypes.util import find_library
import io
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import time
import zipfile
import zlib


def fixture(directory):
    def frame(x, y, w, h):
        return dict(x=x, y=y, width=w, height=h)

    def chunk(kind, data):
        return struct.pack('!I', len(data)) + kind + data + struct.pack('!I', zlib.crc32(kind + data))

    logo = directory / 'logo.png'
    logo.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('!2I5B', 2, 1, 8, 6, 0, 0, 0))
                     + chunk(b'IDAT', zlib.compress(b'\0' + bytes([220, 70, 40, 255]) * 2)) + chunk(b'IEND', b''))
    page = dict(name='Alignment smoke', pageSetup=dict(pageSize='A4', landscape=True),
                view2dViews=[dict(id=1, zIndex=0, frame=frame(40, 40, 150, 100), camera=dict(view=0, zoom=1),
                                 renderOptions=dict(showGrid=False),
                                 viewport=dict(mode='fixed', physical=dict(denominator=50, centerX=2, centerY=3),
                                               frameResidual=[.25, .375, .125, .25]))],
                legendViews=[dict(id=1, zIndex=1, frame=frame(260, 180, 110, 60))],
                eventTables=[dict(id=1, zIndex=2, frame=frame(400, 280, 100, 90), fields=dict(venue='Smoke'))],
                textViews=[dict(id=1, zIndex=3, frame=frame(550, 390, 120, 60), text='Alignment smoke')],
                imageViews=[dict(id=1, zIndex=4, frame=frame(680, 80, 80, 40), path=str(logo), aspectRatio=2)])
    other = dict(name='Other page', pageSetup=page['pageSetup'],
                 textViews=[dict(id=1, zIndex=0, frame=frame(20, 20, 100, 50), text='Other page')])
    config = dict(layouts_collection=json.dumps(dict(schemaVersion=1, layouts=[page, other])),
                  layout_active_name=page['name'], layout_view_mode='layout_mode_view',
                  grid_show='1', ui_language='en')
    scene = io.BytesIO()
    with zipfile.ZipFile(scene, 'w') as archive:
        archive.writestr('GeneralSceneDescription.xml', '<?xml version="1.0" encoding="UTF-8"?>'
                         '<GeneralSceneDescription verMajor="1" verMinor="6"><Scene><Layers>'
                         '<Layer name="Smoke" uuid="11111111-1111-4111-8111-111111111111">'
                         '<ChildList/></Layer></Layers></Scene></GeneralSceneDescription>')
    project = directory / 'mixed.pstg'
    with zipfile.ZipFile(project, 'w') as archive:
        archive.writestr('config.json', json.dumps(config))
        archive.writestr('scene.mvr', scene.getvalue())
    return project


class NativeInput:
    def __init__(self):
        self.x = C.CDLL(find_library('X11'))
        self.t = C.CDLL(find_library('Xtst'))
        self.x.XOpenDisplay.argtypes = [C.c_char_p]
        self.x.XOpenDisplay.restype = C.c_void_p
        self.display = self.x.XOpenDisplay(None)
        assert self.display, 'X11 display is unavailable'
        self.x.XSync.argtypes = [C.c_void_p, C.c_int]
        self.x.XSync.restype = C.c_int
        self.x.XGetInputFocus.argtypes = [C.c_void_p, C.POINTER(C.c_ulong), C.POINTER(C.c_int)]
        self.x.XCloseDisplay.argtypes = [C.c_void_p]
        self.x.XDefaultRootWindow.argtypes = [C.c_void_p]
        self.x.XDefaultRootWindow.restype = C.c_ulong
        self.x.XGetImage.argtypes = [C.c_void_p, C.c_ulong, C.c_int, C.c_int,
                                     C.c_uint, C.c_uint, C.c_ulong, C.c_int]
        self.x.XGetImage.restype = C.c_void_p
        self.x.XGetPixel.argtypes = [C.c_void_p, C.c_int, C.c_int]
        self.x.XGetPixel.restype = C.c_ulong
        self.x.XDestroyImage.argtypes = [C.c_void_p]
        self.x.XStringToKeysym.argtypes = [C.c_char_p]
        self.x.XStringToKeysym.restype = C.c_ulong
        self.x.XKeysymToKeycode.argtypes = [C.c_void_p, C.c_ulong]
        self.x.XKeysymToKeycode.restype = C.c_uint
        self.t.XTestFakeKeyEvent.argtypes = [C.c_void_p, C.c_uint, C.c_int, C.c_ulong]
        self.t.XTestFakeButtonEvent.argtypes = [C.c_void_p, C.c_uint, C.c_int, C.c_ulong]
        self.t.XTestFakeMotionEvent.argtypes = [C.c_void_p, C.c_int, C.c_int, C.c_int, C.c_ulong]

    def focus(self):
        window, revert = C.c_ulong(), C.c_int()
        self.x.XGetInputFocus(self.display, C.byref(window), C.byref(revert))
        return f'0x{window.value:x} (revert={revert.value})'

    def key(self, name, down=True):
        code = self.x.XKeysymToKeycode(self.display, self.x.XStringToKeysym(name.encode()))
        assert code, name
        self.t.XTestFakeKeyEvent(self.display, code, down, 0)
        self.x.XSync(self.display, 0)

    def chord(self, *names):
        # Synchronize with X11 before injecting a new keyboard chord.
        self.x.XSync(self.display, 0)
        for name in names:
            self.key(name)
        for name in reversed(names):
            self.key(name, False)
        time.sleep(.2)

    def move(self, x, y):
        self.t.XTestFakeMotionEvent(self.display, -1, x, y, 0)
        self.x.XSync(self.display, 0)
        time.sleep(.05)

    def button(self, down=True):
        self.t.XTestFakeButtonEvent(self.display, 1, down, 0)
        self.x.XSync(self.display, 0)
        time.sleep(.05)

    def click(self, x, y, modifier=None):
        self.move(x, y)
        if modifier:
            self.key(modifier)
        self.button()
        self.button(False)
        if modifier:
            self.key(modifier, False)
        time.sleep(.2)

    def workspace(self, row, from_layout):
        self.chord('Escape')
        # GTK skips disabled menu entries. Properties is enabled only in Layout
        # Mode, so End selects Layout Views directly in the scene workspaces.
        self.chord('Alt_L', 'v')
        self.chord('End')
        if from_layout:
            self.chord('Up')
        self.chord('Right')
        self.chord('Home')
        for _ in range(row):
            self.chord('Down')
        self.chord('Return')
        time.sleep(1)

    def paper(self):
        """Read the rendered white paper, independently of sidebar widths."""
        root = self.x.XDefaultRootWindow(self.display)
        image = self.x.XGetImage(self.display, root, 0, 0, 1600, 1000, 0xffffff, 2)
        assert image, 'Cannot read native Layout paper'

        def longest(coordinates, white):
            runs = []
            start = None
            for p in coordinates:
                if white(p):
                    if start is None:
                        start = p
                elif start is not None:
                    runs.append((start, p))
                    start = None
            return max(runs, key=lambda r: r[1] - r[0], default=(0, 0))

        def white(x, y):
            return self.x.XGetPixel(image, x, y) & 0xffffff == 0xffffff

        try:
            left, right = max(
                (longest(range(220, 1580), lambda x: white(x, y)) for y in range(150, 860, 20)),
                key=lambda r: r[1] - r[0])
            top, bottom = max(
                (longest(range(100, 960), lambda y: white(x, y)) for x in range(left + 12, right - 12, 14)),
                key=lambda r: r[1] - r[0], default=(0, 0))
            width, height = right - left, bottom - top
            assert width > 500 and height > 350 and abs(width / height - 297 / 210) < .05, (left, top, right, bottom)
            scale = width / (297 * 72 / 25.4)
            return lambda x, y: (round(left + x * scale), round(top + y * scale))
        finally:
            self.x.XDestroyImage(image)


def page(doc):
    return next(p for p in doc['layouts'] if p['name'] == 'Alignment smoke')


def frames(doc):
    result = {}
    for kind in ['view2dViews', 'legendViews', 'eventTables', 'textViews', 'imageViews']:
        for item in page(doc).get(kind, []):
            residual = item.get('viewport', {}).get('frameResidual', [0] * 4)
            result[(kind, item['id'])] = tuple(item['frame'][name] + residual[i]
                                             for i, name in enumerate(['x', 'y', 'width', 'height']))
    return result


def only_positions(before, after):
    a, b = copy.deepcopy(page(before)), copy.deepcopy(page(after))
    for p in [a, b]:
        for kind in ['view2dViews', 'legendViews', 'eventTables', 'textViews', 'imageViews']:
            for item in p.get(kind, []):
                item['frame']['x'] = item['frame']['y'] = 0
                if 'viewport' in item:
                    item['viewport']['frameResidual'][:2] = [0, 0]
    assert a == b, 'A non-position document property changed'


# wxGTK on the fixed 1600x1000 display uses 24 px per tool and 9 px per
# separator. The scene Patch toggle stays in the row when disabled in Layout.
# The Layout grid toggle also adds one separator before Alignment.
TOOL, SEPARATOR = 24, 9
ALIGNMENT_START = 1119 + 2 * TOOL + SEPARATOR
ALIGNMENT_TOOLS = {
    'first': (ALIGNMENT_START + TOOL, 66),
    'last': (ALIGNMENT_START + 2 * TOOL, 66),
    'top': (ALIGNMENT_START + 8 * TOOL + 3 * SEPARATOR, 66),
    'left': (ALIGNMENT_START + 10 * TOOL + 3 * SEPARATOR, 66),
}


def exercise(app, directory, native):
    project = fixture(directory)
    env = dict(os.environ)
    for key in ['XDG_CACHE_HOME', 'XDG_CONFIG_HOME', 'XDG_DATA_HOME', 'XDG_STATE_HOME']:
        env[key] = str(directory / key)
    with (directory / 'application.log').open('w') as log:
        process = subprocess.Popen([str(app), str(project)], cwd=app.parent, env=env, stdout=log, stderr=log)
        try:
            def render_log():
                return (directory / 'application.log').read_text(errors='replace').splitlines()

            def viewport_rasterizations():
                return sum('operation=layout_render_rebuild' in line
                           and 'active_layout="Alignment smoke"' in line
                           and 'rendered_elements=1' in line
                           and 'viewport_upload=' in line
                           for line in render_log())

            deadline = time.monotonic() + 90
            while time.monotonic() < deadline:
                assert process.poll() is None, 'Application exited before readiness'
                lines = render_log()
                if any('operation=layout_render_rebuild result=completed' in line and 'images=1' in line
                       and 'active_layout="Alignment smoke"' in line for line in lines):
                    break
                time.sleep(.2)
            else:
                raise AssertionError('Layout did not become ready')

            def save(context='Layout'):
                previous = project.stat().st_mtime_ns
                before = render_log()
                print(f'Save [{context}]: focus={native.focus()} mtime={previous}', flush=True)
                archive_error = None
                native.chord('Control_L', 's')
                for _ in range(100):
                    if project.stat().st_mtime_ns != previous:
                        try:
                            with zipfile.ZipFile(project) as archive:
                                doc = json.loads(json.loads(archive.read('config.json'))['layouts_collection'])
                                with zipfile.ZipFile(io.BytesIO(archive.read('scene.mvr'))) as scene:
                                    payloads = {name: scene.read(name) for name in scene.namelist()}
                            return doc, payloads
                        except (zipfile.BadZipFile, KeyError) as error:
                            archive_error = repr(error)
                    time.sleep(.1)
                after = render_log()[len(before):]
                raise AssertionError(
                    f'Native Save did not publish the project [{context}]; '
                    f'focus={native.focus()}, mtime={previous}->{project.stat().st_mtime_ns}, '
                    f'archive_error={archive_error}, '
                    f'new_save_messages={[line for line in after if "Project save" in line]}')

            point = native.paper()
            native.click(*point(810, 550))
            baseline, scene = save()
            def scene_grid_setting():
                with zipfile.ZipFile(project) as archive:
                    return json.loads(archive.read('config.json')).get('grid_show')

            unchanged_grid = scene_grid_setting()
            assert float(unchanged_grid) == 1.0, 'Loading Layout Mode changed the scene grid setting'
            captures = viewport_rasterizations()
            assert captures > 0, 'The fixture project did not render its Layout viewport'
            for _ in range(3):
                native.click(*point(105, 85))
                native.click(*point(810, 550))
            selected, payload = save()
            assert viewport_rasterizations() == captures, 'Selecting a Layout viewport rasterized it again'
            assert scene_grid_setting() == unchanged_grid, 'Selecting a Layout viewport applied its scene grid settings'
            assert page(selected) == page(baseline) and payload == scene, "Selection changed saved content"
            for (x, y), modifier in [((105, 85), None), ((310, 210), 'Control_L'),
                                     ((450, 320), 'Shift_L'), ((600, 415), 'Control_L'),
                                     ((720, 100), 'Shift_L')]:
                native.click(*point(x, y), modifier)
            # The existing shared toolbar: First selected, Align Left.
            native.click(*ALIGNMENT_TOOLS['first'])
            native.click(*ALIGNMENT_TOOLS['left'])
            aligned, payload = save()
            only_positions(baseline, aligned)
            a, b = frames(baseline), frames(aligned)
            assert b[('view2dViews', 1)] == a[('view2dViews', 1)], f"Align Left moved the first frame: {b}"
            assert all(abs(f[0] - 40.25) <= .5 and f[1:] == a[ref][1:] for ref, f in b.items()), b
            assert payload == scene, "Layout edit changed MVR payloads"
            native.move(*point(105, 85))
            native.button()
            native.move(*point(125, 100))
            native.button(False)
            dragged, payload = save()
            only_positions(aligned, dragged)
            deltas = {(f[0] - b[ref][0], f[1] - b[ref][1]) for ref, f in frames(dragged).items()}
            assert len(deltas) == 1 and all(abs(dx - 20) <= 1 and abs(dy - 15) <= 1 for dx, dy in deltas), deltas
            assert payload == scene, "Layout edit changed MVR payloads"
            native.chord('Control_L', 'z')
            undone, _ = save()
            assert page(undone) == page(aligned), (page(undone), page(aligned))
            native.chord('Control_L', 'y')
            assert page(save()[0]) == page(dragged), "Redo did not restore the drag"
            native.move(*point(125, 100))
            native.button()
            native.move(*point(150, 125))
            native.chord('Escape')
            native.button(False)
            assert page(save()[0]) == page(dragged), "Escape committed a drag"
            for row in [1, 0, 2]:  # Scene 2D, scene 3D, Layout.
                print(f'Workspace row={row}: focus before={native.focus()}', flush=True)
                native.workspace(row, from_layout=(row == 1))
                doc, payload = save(f'workspace row={row}')
                expected_mode = ('3d_layout_view', '2d_layout_view', 'layout_mode_view')[row]
                with zipfile.ZipFile(project) as archive:
                    actual_mode = json.loads(archive.read('config.json')).get('layout_view_mode')
                assert actual_mode == expected_mode, (
                    f"Workspace switch failed: expected {expected_mode}, got {actual_mode}")
                assert page(doc) == page(dragged) and payload == scene, f"Workspace {row} changed content"
            point = native.paper()
            native.click(*point(810, 550))
            native.key('Shift_L')
            native.move(*point(10, 12))
            native.button()
            native.move(*point(810, 510))
            native.button(False)
            native.key('Shift_L', False)
            native.click(*ALIGNMENT_TOOLS['last'])  # Last: image is last in stable marquee Z order.
            native.click(*ALIGNMENT_TOOLS['top'])  # Top.
            top, payload = save()
            expected = frames(dragged)[('imageViews', 1)][1]
            assert all(abs(f[1] - expected) <= .5 for f in frames(top).values()), f"Align Top missed target: {frames(top)}"
            assert frames(top)[('imageViews', 1)] == frames(dragged)[('imageViews', 1)], 'Align Top moved the last frame'
            assert payload == scene, "Layout edit changed MVR payloads"
            native.click(*ALIGNMENT_TOOLS['top'])  # Repeat must not add another Undo entry.
            native.chord('Control_L', 'z')
            assert page(save()[0]) == page(dragged), "Undo did not restore dragged positions"
            native.chord('Delete')
            deleted, payload = save()
            assert not frames(deleted) and payload == scene, "Delete did not remove only the selection"
            native.chord('Control_L', 'z')
            assert page(save()[0]) == page(dragged), "Undo did not restore dragged positions"
            # Restore a mixed selection after deletion/Undo before changing pages.
            point = native.paper()
            native.key('Shift_L')
            native.move(*point(10, 12))
            native.button()
            native.move(*point(810, 510))
            native.button(False)
            native.key('Shift_L', False)
            for y in [137, 115]:  # Both pages contain Text ID=1; neither inherits selection.
                native.click(70, y)
                native.click(*ALIGNMENT_TOOLS['left'])
                native.chord('Delete')  # Empty document selection must consume Delete.
                doc, payload = save()
                assert doc['layouts'] == dragged['layouts'] and payload == scene, 'Page switch leaked selection'
            print('PASS: native mixed selection, shared toolbar, group move, Undo/Redo, Escape, '
                  'workspace/page switching, marquee chronology and unchanged canonical MVR payloads.')
        except Exception:
            print((directory / 'application.log').read_text(errors='replace'))
            raise
        finally:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--app', type=Path, required=True)
    args = parser.parse_args()
    if not os.environ.get('DISPLAY') or not find_library('X11') or not find_library('Xtst'):
        print('SKIP: native Layout smoke requires X11, XTest and a clean Xvfb display')
        return 77
    native = NativeInput()
    try:
        with tempfile.TemporaryDirectory(prefix='perastage-native-layout-') as directory:
            exercise(args.app.resolve(), Path(directory), native)
    finally:
        native.x.XCloseDisplay(native.display)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
