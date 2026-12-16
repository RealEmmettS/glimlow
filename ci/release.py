"""Publish one verified download set. Only accept known asset names from fixed GitHub routes."""
import argparse,hashlib,json,os,shutil,subprocess,tempfile
from pathlib import Path
from urllib.request import urlopen
from scope import git, semver

PRODUCTS={
    'windows':['Glimlow-x64.msi','Glimlow.exe','Glimlow.scr','ScreenFractal-x64.msi','ScreenFractal.exe','ScreenFractal.scr'],
    'mac':['Glimlow-macOS-universal.pkg'],
    'linux':[f'Glimlow-linux-{cpu}.{kind}' for cpu in ('x64','arm64') for kind in ('AppImage','deb','rpm')]}
FILES=set(sum(PRODUCTS.values(),[]))
ASSETS=FILES|{'releases.json','updates.txt','SHA256SUMS.txt'}
OUTPUT=Path('release')
REPO='RealEmmettS/glimlow'
CATALOG=Path('public/releases.json')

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

def update_feed(data):
    version = data['tag'].removeprefix('v')
    lines = []
    for platform in PRODUCTS:
        item = data['platforms'][platform]
        for name in item['files']:
            lines.append(f"{version} {name} {item['version']} {item['sha256'][name]}\n")
    return ''.join(lines).encode()

def assemble(version,commit,changed,old,folder):
    tag='v'+version
    data={'tag':tag,'commit':commit,'platforms':{}}
    for key,files in PRODUCTS.items():
        item={'version':version,'source':commit,'files':[f for f in files if not f.startswith('ScreenFractal') and not f.endswith('.scr')],'sha256':{}}
        if key not in changed:item=old['platforms'][key]
        for name in files:
            path=folder/name
            if not path.is_file() or path.is_symlink() or path.stat().st_size<1024:raise ValueError(f'Missing or invalid {name}')
            digest=sha(path)
            if key not in changed and item['sha256'][name]!=digest:raise ValueError(f'Changed carry-forward file {name}')
            item['sha256'][name]=digest
        data['platforms'][key]=item
    validate(data,tag)
    for name in PRODUCTS['windows'][:3]:
        if sha(folder/name)!=sha(folder/name.replace('Glimlow','ScreenFractal')):raise ValueError('Broken compatibility alias')
    (folder/'updates.txt').write_bytes(update_feed(data))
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
    shutil.copyfile(out/'releases.json',CATALOG)
    Path('notes.md').write_text('## Downloads\n\n'+''.join(f"- {key} {item['version']} ({'updated' if key in changed else 'unchanged'})\n" for key,item in data['platforms'].items()))

def site(catalog=CATALOG):
    info=metadata('latest')
    if info['tag_name']=='v1.1.0':
        if json.loads(catalog.read_text())['tag']!='v1.1.0':raise ValueError('Invalid bootstrap catalog')
        return
    with tempfile.TemporaryDirectory() as d:
        manifest=retrieve(info,'releases.json',Path(d))
        validate(json.loads(manifest.read_text()),info['tag_name'])
        shutil.copyfile(manifest,catalog)

def upload_files(folder):
    if {p.name for p in folder.iterdir()} != ASSETS:
        raise ValueError('Release directory does not match the list of public assets')
    paths = [folder/name for name in sorted(ASSETS)]
    if any(p.is_symlink() or not p.is_file() for p in paths):
        raise ValueError('Expected regular release files')
    return paths

def publish():
    tag=os.environ['GITHUB_REF_NAME']
    commit=os.environ['GITHUB_SHA']
    if metadata('latest')['tag_name']!=os.environ['PREVIOUS']:raise ValueError('Newer release found')
    if gh('api',f'repos/{REPO}/commits/{tag}','--jq','.sha')!=commit:raise ValueError('Moved tag')
    data=validate(json.loads((OUTPUT/'releases.json').read_text()),tag)
    if data['commit']!=commit:raise ValueError('Wrong source')
    files=upload_files(OUTPUT)
    if (OUTPUT/'releases.json').read_bytes()!=CATALOG.read_bytes() or (OUTPUT/'updates.txt').read_bytes()!=update_feed(data):
        raise ValueError('Staged release metadata does not match the website and updater')
    drafts=json.loads(gh('api',f'repos/{REPO}/releases'))
    existing=next((d for d in drafts if d['tag_name']==tag),None)
    if existing:
        if not existing['draft'] or existing['target_commitish']!=commit:raise ValueError('Unexpected draft')
    else:
        # An intervening tag may have failed before publication.
        gh('release','create',tag,'--repo',REPO,'--draft','--verify-tag','--target',commit,
           '--title','Glimlow '+tag,'--notes-file','notes.md','--generate-notes',
           '--notes-start-tag',os.environ['PREVIOUS'])
    gh('release','upload',tag,'--repo',REPO,'--clobber',*map(str,files))
    expected={p.name:'sha256:'+sha(p) for p in files}
    uploaded=json.loads(gh('release','view',tag,'--repo',REPO,'--json','assets'))['assets']
    if {a['name']:a['digest'] for a in uploaded}!=expected:raise ValueError('Draft verification failed')
    gh('release','edit',tag,'--repo',REPO,'--draft=false','--latest')
def verify(catalog=CATALOG):
    data=json.loads(catalog.read_text())
    info=metadata('latest')
    if data['tag']!=info['tag_name']:raise ValueError('Latest release changed')
    if data['tag']!='v1.1.0':
        validate(data,info['tag_name'])
        if {asset['name'] for asset in info['assets']} != ASSETS:
            raise ValueError('Unexpected public asset list')
        if data['commit']!=gh('api',f"repos/{REPO}/commits/{data['tag']}",'--jq','.sha'):
            raise ValueError('Public catalog does not match tag commit')
    with tempfile.TemporaryDirectory() as d:
        folder=Path(d)
        checks=retrieve(info,'SHA256SUMS.txt',folder).read_text()
        sums={line.split()[1]:line.split()[0] for line in checks.splitlines() if line.strip()}
        for item in data['platforms'].values():
            for name in item.get('sha256',item['files']):
                if name not in FILES or sha(retrieve(info,name,folder))!=sums[name]:raise ValueError(f'Bad public asset {name}')
                if 'sha256' in item and sums[name]!=item['sha256'][name]:raise ValueError('Catalog hash mismatch')
        if data['tag']!='v1.1.0':
            if len(checks.splitlines())!=len(sums) or set(sums)!=ASSETS-{'SHA256SUMS.txt'}:
                raise ValueError('Invalid checksum list')
            for name,expected in [('releases.json',catalog.read_bytes()),('updates.txt',update_feed(data))]:
                path=retrieve(info,name,folder)
                if sha(path)!=sums[name] or path.read_bytes()!=expected:
                    raise ValueError(f'Bad public metadata {name}')
    print('Verified GitHub downloads for',data['tag'])

def verify_live(expect_tag=None):
    """Check production against this checkout without updating the bootstrap catalog."""
    commit = git('rev-parse','HEAD')
    with tempfile.TemporaryDirectory() as directory:
        catalog = Path(directory)/'releases.json'
        shutil.copyfile(CATALOG,catalog)
        site(catalog)
        data = json.loads(catalog.read_text())
        if expect_tag and (data['tag']!=expect_tag or data.get('commit')!=commit):
            raise ValueError('Latest release does not match the expected tag and checkout')
        verify(catalog)
        for route,path in [('releases.json',catalog),('',Path('public/index.html'))]:
            expected = path.read_bytes()
            with urlopen(f'https://glimlow.vercel.app/{route}?commit={commit}',timeout=30) as response:
                if response.read(len(expected)+1)!=expected:
                    raise ValueError(f'Production /{route} does not match the expected content')
        with urlopen(f'https://glimlow.vercel.app/glimlow-deployment.json?commit={commit}', timeout=30) as response:
            marker = json.loads(response.read(4096))
        if marker.get('source') != commit or marker.get('release') != data['tag']:
            raise ValueError('Production marker does not match the checkout and release')
        print('Verified production homepage, catalog and deployment marker for',commit)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    commands=parser.add_subparsers(required=True)
    for action in (stage,site,publish,verify):
        commands.add_parser(action.__name__).set_defaults(action=action)
    live=commands.add_parser('verify-live',help=verify_live.__doc__)
    live.add_argument('--expect-tag',help='Also require this release tag to match the current checkout')
    live.set_defaults(action=verify_live)
    args=vars(parser.parse_args())
    action=args.pop('action')
    action(**args)
