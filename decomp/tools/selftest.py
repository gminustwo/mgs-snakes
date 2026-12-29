"""Break the source on purpose and see that check.py notices: selftest.py [--jobs N]"""
import argparse
import concurrent.futures as cf
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BREAKS = [      # unit, function, text, replacement; the first ones change nothing and must pass
    ('Engine/Actor.c', 'ActorAppend', 'actor->mOrder = 0;', 'actor->mOrder = actor->mFlags & 0;'),
    ('Game/Smolder.c', 'SmolderInit', 'frames / 4', '(frames - frames % 4) / 4'),
    ('Game/Smolder.c', 'SmolderUpdate', '% 6 == 0', '% 6 <= 0'),       # it is above 0 there
    ('Game/Smolder.c', 'SmolderUpdate', '--self->mDense > 0', '--self->mDense >= 0'),
    ('Game/Smolder.c', 'SmolderUpdate', 'at.z += RandomSigned(0x200)', 'at.y += RandomSigned(0x200)'),
    ('Game/Smolder.c', 'SmolderUpdate', 'RandomSigned(0x100)', 'RandomSigned(0x101)'),
    ('Game/Smolder.c', 'SmolderInit', 'frames / 4', 'frames >> 2'),
    ('Game/Smolder.c', 'SmolderInit', 'self->mPlace.z = at->z', 'self->mPlace.z = at->y'),
    ('Game/Backdrop.c', 'BackdropMakePrim', 'POINT(4, top[0], 1, kEnd', 'POINT(4, top[0], 1, kStart'),
    ('Game/Backdrop.c', 'BackdropMakePrim', 'POINT(15, bottom[2], 2, kEnd, kEnd, 0xFFF)', 'POINT(15, bottom[2], 2, kEnd, kEnd, 0x8FFF)'),
    ('Game/Backdrop.c', 'BackdropMessages', '~0x3000', '~0x1000'),
    ('Game/Backdrop.c', 'BackdropInit', 'top[i].w = 1.0f', 'top[i].w = 1.0001f'),
    ('Engine/Actor.c', 'ActorAppend', 'after->mPrev = actor;', ''),
    ('Engine/Actor.c', 'ActorUnlink', 'mSibling->mFlags |= kActorHasOwner', 'mSibling->mFlags |= 0x80'),
    ('Engine/Actor.c', 'ActorDefaultMessage', '0xFF01', '0xFF02'),
    # what the bench lets pass when it means the same: calls of pure functions in another order, texts and short constants elsewhere
    ('Game/NypMix.c', 'NypMixInit', 'NameHash("nyp_def1"), NameHash("nyp_def_epa")', 'NameHash("nyp_def_epa"), NameHash("nyp_def1")'),
    ('Game/Zones.c', 'ZoneWayLength', 'WayLengthInMap(map, place, next)', 'WayLengthInMap(map, next, place)'),
    ('Game/WatcherHelp.c', 'PlaceYaw', 'PlaceZone(to)', 'PlaceZone(from)'),
    ('Engine/FrameBars.c', 'FrameBarsInit', 'kDraw], ""', 'kDraw], "x"'),
    ('Sdk/NameCache.c', 'NameCompare', '(s8)*b) return -1', '(s8)*b) return 1'),
]


SAME = 3


def attempt(i):
    unit, fn, old, new = BREAKS[i]
    text = open(os.path.join(ROOT, 'src', unit)).read()
    at = text.find(old, text.index(f' {fn}('))
    if at < 0:
        return i, 'the text to break is gone: update BREAKS'
    tmp = tempfile.mkdtemp()
    try:
        path = os.path.join(tmp, 'src', unit)
        os.makedirs(os.path.dirname(path))
        with open(path, 'w') as f:
            f.write(text[:at] + new + text[at + len(old):])
        for extra in ('_all.json',):
            if os.path.exists(os.path.join(ROOT, 'src', os.path.dirname(unit), extra)):
                shutil.copy(os.path.join(ROOT, 'src', os.path.dirname(unit), extra), os.path.dirname(path))
        side = os.path.join(ROOT, 'src', os.path.splitext(unit)[0] + '.json')
        if os.path.exists(side):
            shutil.copy(side, os.path.dirname(path))
        env = dict(os.environ, MGS_SRC=os.path.join(tmp, 'src'), MGS_OBJ=os.path.join(tmp, 'obj'))
        p = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'check.py'), unit, '--fn', fn, '--jobs', '1'],
                           capture_output=True, text=True, env=env)
        row = next((x.strip() for x in p.stdout.splitlines() if f' {fn} ' in x), p.stdout + p.stderr)
        bad = row.startswith(('WRONG', 'partial', 'untested'))
        return i, '' if bad == (i >= SAME) else row
    finally:
        shutil.rmtree(tmp)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--jobs', type=int, default=4)
    missed, jobs = 0, ap.parse_args().jobs
    with cf.ThreadPoolExecutor(jobs) as ex:
        for i, why in ex.map(attempt, range(len(BREAKS))):
            print('FAILED' if why else 'passed' if i < SAME else 'caught', BREAKS[i][1], '|', BREAKS[i][2], '->', BREAKS[i][3], why)
            missed += bool(why)
    print(f'{len(BREAKS) - missed} of {len(BREAKS)} as expected')
    sys.exit(1 if missed else 0)


if __name__ == '__main__':
    main()
