"""Measure control response on the real Metal renderer, independent of audio devices."""
from pathlib import Path
import re
import subprocess

names = re.findall(r'PRESET\((\w+)\)', Path('src/presets.def').read_text())

def capture(style, color=0, chaos=50, signal=0, size=(192,108), frames=1, start=40):
    raw = subprocess.check_output(['build-mac/GlimlowLab', *map(str, size), str(frames),
                                   str(style), str(start), str(color), str(chaos), str(signal)],
                                  stderr=subprocess.DEVNULL)
    assert len(raw) == frames*size[0]*size[1]*4
    return raw

def change(a,b):
    return sum(abs(x-y) for x,y in zip(a,b)) / (len(a)*.75)

for i,name in enumerate(names,1):
    base = capture(i)
    altered = [capture(i,signal=.22), capture(i,signal=1), capture(i,color=5),
               capture(i,chaos=0), capture(i,chaos=100)]
    for image in altered:
        assert image != base, name
    assert altered[0] != altered[1], name
    for aspect in [(108,192),(288,81)]:
        frame = capture(i,chaos=100,size=aspect)
        assert max(frame[1::4])-min(frame[1::4])>8 or max(frame[2::4])-min(frame[2::4])>8,name
    run = capture(i,chaos=95,frames=30)
    length = len(base)
    changes = [change(run[n-length:n],run[n:n+length]) for n in range(length,len(run),length)]
    assert max(changes)>0 and max(changes)<65,(name,max(changes))
    print(f'{name:8}   ambient {change(base,altered[0]):5.2f}   visualizer {change(base,altered[1]):5.2f}   peak step {max(changes):5.2f}')
