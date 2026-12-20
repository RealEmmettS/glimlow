"""Compare spatial colour averages, tolerating per-pixel escape-time differences."""
import json,os,re,subprocess,sys,tempfile
from pathlib import Path

baseline=Path(__file__).with_name('frames.json')

def fingerprint(data):
    assert len(data)==192*108*4
    tiles=[]
    for y in range(0,108,18):
        for x in range(0,192,16):
            for channel in range(3):
                total=sum(sum(data[i:i+64:4]) for i in ((row*192+x)*4+channel for row in range(y,y+18)))
                tiles.append(round(total/(16*18)))
    assert max(tiles)-min(tiles)>25,'blank frame'
    return tiles

def compare(index,rgba):
    expected=json.loads(baseline.read_text())[index-1]
    actual=fingerprint(rgba)
    errors=sorted(abs(a-b) for a,b in zip(actual,expected))
    mean=sum(errors)/len(errors)
    print(f'Preset {index}: mean tile deviation {mean:.2f}/255, p95 {errors[int(len(errors)*.95)]}/255')
    if mean>5 or errors[int(len(errors)*.95)]>16:raise ValueError('visual mismatch')

if __name__=='__main__':
    refs=[]
    with tempfile.TemporaryDirectory() as folder:
        for i,_ in enumerate(re.findall(r'PRESET\((\w+)\)',(baseline.parent.parent/'src/presets.def').read_text()),1):
            path=Path(folder)/'output.rgba'
            if sys.platform=='darwin':
                raw=subprocess.check_output(['build-mac/GlimlowLab','192','108','1',str(i),'40'])
                data=bytearray(raw);data[0::4],data[2::4]=raw[2::4],raw[0::4]
            elif os.name=='nt':
                subprocess.run(['build/Release/FractalLab.exe','capture',path,'192','108',str(i),'40','1','0','0'],
                               check=True,env=dict(os.environ,GLIMLOW_TEST_WARP='1'))
                data=path.read_bytes()
            else:
                data=Path(f'style{i}.rgba').read_bytes()
            if '--record' in sys.argv:refs.append(fingerprint(data))
            else:compare(i,data)
    if refs:baseline.write_text(json.dumps(refs)+'\n')
