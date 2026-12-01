#!/usr/bin/env python3
"""Exercise the production cockpit camera/reticle with ordinary held controls.

Uses private install/config folders and supplied archives. No original game or
career file is modified. It checks half-pitch view response, movable reticles,
offscreen glances and neutral centering at two aspect ratios in all three looks.
The bounded original camera/aim/reticle fixtures establish the underlying math.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
EDITIONS = {'dos': ('cd/MERCS/MW2.PRJ', 'retail'),
            'direct3d': ('titanium/MW2.PRJ', 'direct3d'),
            '3dfx': ('3d/models.prj', '3dfx')}
CASES = [('neutral', '', 0), ('tilt-down', 'up', 0), ('tilt-up', 'down', 0),
         ('glance-left', 'kp7', 0), ('glance-right', 'kp9', 0),
         ('twisted-tilt', 'up', 35), ('vertical-attachment', '', 0)]


def run(game, binary, out, edition, case, size):
    name, key, twist = case
    scene = 'REC1SCN1' if name == 'directional-attachment' else 'TRA1SCN1'
    w, h = map(int, size.split('x'))
    dest = out/f'{edition}-{name}-{size}'
    dest.mkdir(parents=True, exist_ok=True)
    frame = dest/'view.ppm'
    with tempfile.TemporaryDirectory(prefix='mercs-camera-') as temp:
        base = Path(temp)
        folder = base/'Mercs-game'
        folder.mkdir()
        for tree in ('cd', '3d', 'titanium'):
            (folder/tree).symlink_to(game/tree, target_is_directory=True)
        overlay = folder/'install'/EDITIONS[edition][1]
        overlay.mkdir(parents=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith(('MERCS_', 'MW2_'))}
        env.update(SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy',
                   LIBGL_ALWAYS_SOFTWARE='1',
                   MERCS_CONFIG=str(base/'port.cfg'), MERCS_SIZE=size,
                   MERCS_RENDER='0x0', MERCS_STATE_DUMP='/0.5',
                   MERCS_NO_STARTUP='1', MERCS_TEST_FPS='30',
                   MERCS_TEST_PASSIVE='1', MERCS_TEST_SKY_STILL='1',
                   MERCS_AUTOPILOT=f'2.5,0,{twist},0,{frame},1,0')
        if key:
            env['MERCS_HOLD'] = '0-3:'+key
        if name == 'vertical-attachment':
            env.update(MERCS_START='-60000,165000,5500', MERCS_PIT_NOANIM='1',
                       MERCS_TEST_FPS='15', MERCS_STATE_DUMP='/0.1')
        elif name == 'directional-attachment':
            env.update(MERCS_HOLD='0.2-1.8:home', MERCS_PIT_NOANIM='1',
                       MERCS_TEST_FPS='10', MERCS_STATE_DUMP='/0.1')
        prepared = subprocess.run([str(ROOT/'test_mercs_roundtrip'),
            str(game/EDITIONS[edition][0]), str(overlay), edition, 'prepare'],
            cwd=ROOT, env=env, capture_output=True, text=True, timeout=30)
        assert prepared.returncode == 0, prepared.stdout+prepared.stderr
        if name == 'directional-attachment':
            # Use the stock jump-capable NOVA in the private DOS overlay.
            roster = overlay / 'USERSTAR.BWD'
            data = bytearray(roster.read_bytes())
            gps = data.index(b'GPS\0') + 8
            data[gps:gps+4] = (110).to_bytes(2, 'little') + (63).to_bytes(2, 'little')
            data[gps+28:gps+37] = b'NOVA\0\0\0\0\0'
            data[gps+37:gps+46] = b'NVA00STD\0'
            roster.write_bytes(data)
        p = subprocess.run([str(binary), str(folder), '--mission', scene,
                            '--edition', edition], cwd=ROOT, env=env,
                           capture_output=True, text=True, timeout=180)
        log = p.stdout+p.stderr
        (dest/'run.log').write_text(log)
        assert p.returncode == 0, f'{dest.name}: mission exit {p.returncode}'
        states = [dict(re.findall(r'(\w+)=([^\s]+)', line))
                  for line in log.splitlines() if line.startswith('STATE ')]
        assert states and float(states[-1]['t']) >= 2.49, dest.name
        s = states[-1]
        pitch = float(s['pitch'])
        vx, vy = map(float, s['viewaim'].split(','))
        ax, ay = map(float, s['weaponaim'].split(','))
        px, py, visible = map(float, s['reticle'].split(','))
        assert int(s['pow']) == 2 and s['hud_off'] == '0', dest.name
        if name == 'neutral':
            assert visible and abs(px-w/2) <= 1 and abs(py-(h/2-1)) <= 1, (dest.name, s)
        elif name.startswith('tilt') or name == 'twisted-tilt':
            assert abs(pitch) > 20, (dest.name, 'input did not move pitch', s)
            assert abs(vy-(pitch*0.5-float(s['jolt']))) < 0.15, (dest.name, s)
            assert visible and abs(py-(h/2-1)) > h*0.1, (dest.name, s)
            assert (py < h/2) == (pitch > 0), (dest.name, s)
        elif name.startswith('glance'):
            assert not visible and abs(vx-ax) > 60, (dest.name, s)
        elif name == 'vertical-attachment':
            airborne = [row for row in states if float(row['y']) > 2000]
            assert airborne and float(airborne[0]['y']) - float(airborne[-1]['y']) > 1000, dest.name
            for row in airborne:
                eye_offset = float(row['cam_y']) - float(row['y'])
                assert abs(eye_offset - 875) <= 2, (dest.name, row['t'], eye_offset)
        elif name == 'directional-attachment':
            assert all(row['pmech'] == 'NOVA' and row['y'] == '0' for row in states), dest.name
            assert int(states[0]['x']) - int(s['x']) > 2000, dest.name
            for row in states:
                eye_offset = int(row['cam_x']) - int(row['x'])
                assert abs(eye_offset + 265) <= 1, (dest.name, row['t'], eye_offset)
        return dict(edition=edition, case=name, size=size, pitch=pitch,
                    view_angles=[vx, vy], aim_angles=[ax, ay],
                    reticle_pixel=[px, py], reticle_visible=bool(visible),
                    image=str(frame.relative_to(out)))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('game', type=Path)
    p.add_argument('--mercs', type=Path, default=ROOT/'mercs')
    p.add_argument('--out', type=Path, required=True)
    a = p.parse_args()
    a.out = a.out.resolve()
    a.out.mkdir(parents=True, exist_ok=True)
    jobs = [(edition, case, '640x480') for edition in EDITIONS for case in CASES]
    jobs.append(('dos', ('directional-attachment', '', 0), '320x240'))
    jobs += [(edition, CASES[0], '1280x720') for edition in EDITIONS]
    jobs += [(edition, CASES[0], '1280x960') for edition in EDITIONS]
    with ThreadPoolExecutor(max_workers=2) as pool:
        rows = list(pool.map(lambda job: run(a.game.resolve(), a.mercs.resolve(), a.out, *job), jobs))
    (a.out/'summary.json').write_text(json.dumps(rows, indent=2)+'\n')
    print(f'PASS {len(rows)} production camera/reticle missions in three looks; half pitch, glance clipping, aim projection, both aspect ratios and HUD scaling above768lines')


if __name__ == '__main__':
    main()
