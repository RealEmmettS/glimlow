"""Publish one verified download set. Only accept known asset names from fixed GitHub routes."""
import hashlib,json,os,shutil,subprocess,sys,tempfile
from pathlib import Path
from scope import semver

PRODUCTS={
    'windows':['Glimlow-x64.msi','Glimlow.exe','Glimlow.scr','ScreenFractal-x64.msi','ScreenFractal.exe','ScreenFractal.scr'],
    'mac':['Glimlow-macOS-universal.pkg'],
    'linux':[f'Glimlow-linux-{cpu}.{kind}' for cpu in ('x64','arm64') for kind in ('AppImage','deb','rpm')]}
FILES=set(sum(PRODUCTS.values(),[]))
OUTPUT=Path('release')
REPO='RealEmmettS/glimlow'

def gh(*args):
    return subprocess.check_output(['gh',*args],text=True,timeout=300).strip()
def metadata(tag):
    endpoint='latest' if tag=='latest' else 'tags/'+tag
    return json.loads(gh('api',f'repos/{REPO}/releases/{endpoint}'))
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
def retrieve(release,name,folder):
    asset=next(a for a in release['assets'] if a['name']==name)
    dest=folder/name
    gh('release','download',release['tag_name'],'--repo',REPO,'--pattern',name,'--dir',str(folder))
    if 'sha256:'+sha(dest)!=asset['digest']:raise ValueError(f'Unexpected {name} contents')
    return dest
def validate(data,tag):
    if data['tag']!=tag or set(data['platforms'])!=set(PRODUCTS):raise ValueError('Missing platform')
    current=semver(tag.removeprefix('v'))
    for name,files in PRODUCTS.items():
        item=data['platforms'][name]
        ver=semver(item['version'])
        if ver[:2]!=current[:2] or ver>current or item['files']!=[f for f in files if not f.startswith('ScreenFractal') and not f.endswith('.scr')]:
            raise ValueError(f'{name} version or installer list inconsistent')
        if set(item['sha256'])!=set(files):raise ValueError('Missing file hashes')
    return data
def assemble(version,commit,changed,old,folder):
    tag='v'+version
    data={'tag':tag,'commit':commit,'platforms':{}}
    lines=[]
    for key,files in PRODUCTS.items():
        item={'version':version,'source':commit,'files':[f for f in files if not f.startswith('ScreenFractal') and not f.endswith('.scr')],'sha256':{}}
        if key not in changed:item=old['platforms'][key]
        for name in files:
            path=folder/name
            if not path.is_file() or path.is_symlink() or path.stat().st_size<1024:raise ValueError(f'Missing or invalid {name}')
            digest=sha(path)
            if key not in changed and item['sha256'][name]!=digest:raise ValueError(f'Changed carry-forward file {name}')
            item['sha256'][name]=digest
            if name in item['files']:lines.append(f"{version} {name} {item['version']} {digest}\n")
        data['platforms'][key]=item
    validate(data,tag)
    for name in PRODUCTS['windows'][:3]:
        if sha(folder/name)!=sha(folder/name.replace('Glimlow','ScreenFractal')):raise ValueError('Broken compatibility alias')
    (folder/'updates.txt').write_text(''.join(lines))
    (folder/'releases.json').write_text(json.dumps(data,indent=2)+'\n')
    (folder/'SHA256SUMS.txt').write_text(''.join(f'{sha(folder/name)}  {name}\n' for name in sorted(FILES|{'releases.json','updates.txt'})))
    return data

def stage():
    out=OUTPUT;out.mkdir(exist_ok=True)
    previous=os.environ['PREVIOUS']
    version=Path('VERSION').read_text().strip()
    changed=set(os.environ['PLATFORMS'].split(','))
    old=None
    if not changed<=PRODUCTS.keys():raise ValueError('Unknown build target')
    if changed!=PRODUCTS.keys():
        info=metadata(previous)
        with tempfile.TemporaryDirectory() as d:
            old=validate(json.loads(retrieve(info,'releases.json',Path(d)).read_text()),previous)
        if old['commit']!=gh('api',f'repos/{REPO}/commits/{previous}','--jq','.sha'):
            raise ValueError('Unexpected manifest source')
    for key,files in PRODUCTS.items():
        for name in files:
            if key not in changed:retrieve(info,name,out)
            else:
                matches=list(Path('incoming').rglob(name))
                if len(matches)!=1:raise ValueError(f'Expected one artifact for {name}')
                shutil.copyfile(matches[0],out/name)
    data=assemble(version,os.environ['GITHUB_SHA'],changed,old,out)
    shutil.copyfile(out/'releases.json','public/releases.json')
    Path('notes.md').write_text('## Downloads\n\n'+''.join(f"- {key} {item['version']} ({'updated' if key in changed else 'unchanged'})\n" for key,item in data['platforms'].items()))

def site():
    info=metadata('latest')
    if info['tag_name']=='v1.1.0':
        if json.loads(Path('public/releases.json').read_text())['tag']!='v1.1.0':raise ValueError('Invalid bootstrap catalog')
        return
    with tempfile.TemporaryDirectory() as d:
        manifest=retrieve(info,'releases.json',Path(d))
        validate(json.loads(manifest.read_text()),info['tag_name'])
        shutil.copyfile(manifest,'public/releases.json')

def publish():
    tag=os.environ['GITHUB_REF_NAME']
    commit=os.environ['GITHUB_SHA']
    if metadata('latest')['tag_name']!=os.environ['PREVIOUS']:raise ValueError('Newer release found')
    if gh('api',f'repos/{REPO}/commits/{tag}','--jq','.sha')!=commit:raise ValueError('Moved tag')
    data=validate(json.loads((OUTPUT/'releases.json').read_text()),tag)
    if data['commit']!=commit:raise ValueError('Wrong source')
    drafts=json.loads(gh('api',f'repos/{REPO}/releases'))
    existing=next((d for d in drafts if d['tag_name']==tag),None)
    if existing:
        if not existing['draft'] or existing['target_commitish']!=commit:raise ValueError('Unexpected draft')
    else:gh('release','create',tag,'--repo',REPO,'--draft','--verify-tag','--target',commit,'--title','Glimlow '+tag,'--notes-file','notes.md','--generate-notes')
    gh('release','upload',tag,'--repo',REPO,'--clobber',*map(str,OUTPUT.iterdir()))
    expected={p.name:'sha256:'+sha(p) for p in OUTPUT.iterdir()}
    uploaded=json.loads(gh('release','view',tag,'--repo',REPO,'--json','assets'))['assets']
    if {a['name']:a['digest'] for a in uploaded}!=expected:raise ValueError('Draft verification failed')
    gh('release','edit',tag,'--repo',REPO,'--draft=false','--latest')
def verify():
    data=json.loads(Path('public/releases.json').read_text())
    info=metadata('latest')
    if data['tag']!=info['tag_name']:raise ValueError('Latest release changed')
    with tempfile.TemporaryDirectory() as d:
        folder=Path(d)
        checks=retrieve(info,'SHA256SUMS.txt',folder).read_text()
        sums={line.split()[1]:line.split()[0] for line in checks.splitlines() if line.strip()}
        for item in data['platforms'].values():
            for name in item.get('sha256',item['files']):
                if name not in FILES or sha(retrieve(info,name,folder))!=sums[name]:raise ValueError(f'Bad public asset {name}')
                if 'sha256' in item and sums[name]!=item['sha256'][name]:raise ValueError('Catalog hash mismatch')
        if data['tag']!='v1.1.0':
            for name in ['releases.json','updates.txt']:
                if sha(retrieve(info,name,folder))!=sums[name]:raise ValueError(f'Bad public metadata {name}')
if __name__=='__main__':
    {'stage':stage,'site':site,'publish':publish,'verify':verify}[sys.argv[1]]()
