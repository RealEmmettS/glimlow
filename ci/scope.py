"""Map complete git changes to the jobs which consume them."""
import json
import os
from pathlib import Path
import re
import subprocess

NATIVE={'mac','windows','linux'}
ALL=NATIVE|{'web'}
DOCS={'AGENTS.md','CLAUDE.md','README.md'}
# Exercise the full matrix when editing the planner or publisher. These files
# never enter a native build, so they cannot by themselves require new binaries.
RELEASE_POLICY={'ci/scope.py','ci/test_policy.py','ci/release.py'}
SHARED={'src/art.hlsl','src/journey.h','src/scene.h','src/presets.def','tools/shaders.py',
        'tests/visual.py','tests/frames.json','docs/icon.png','CMakeLists.txt','LICENSE'}
WINDOWS={'src/main.cpp','src/options.h','src/display.h','src/renderer.cpp','src/renderer.h',
         'src/app.rc','src/app.ico','build.ps1','tests/lab.cpp','tests/preview.cpp','tests/installer.ps1'}
def consumers(name):
    if name=='script/release-setup.py':return set()
    if name in DOCS or name.startswith('docs/') and name.endswith('.md'):return set()
    if name in SHARED:return ALL
    if name in ('src/update.h','tests/core.cpp','tests/feed.py'):return NATIVE
    if name in WINDOWS or name.startswith(('windows/','installer/')):return {'windows'}
    if name.startswith(('macos/','.codex/')) or name in ('script/build_and_run.sh','script/build-macos.sh','script/package-macos.sh','script/notarize.sh','ci/test_notarize.py'):return {'mac'}
    if name.startswith('linux/') or name=='script/package-linux.sh':return {'linux'}
    if name.startswith('public/') or name in ('vercel.json','tools/build_wordmark.py','tests/web.py','script/preview.py'):return {'web'}
    if name=='script/capture.sh':return {'mac','web'}
    if name==".github/workflows/macos.yml":return {"mac"}
    for key in NATIVE:
        if name==f'.github/workflows/{key}.yml':return {key}
    if name=='VERSION':return set()
    return ALL

def classify(paths,release=False):
    result=set()
    for path in paths:
        if release and path in RELEASE_POLICY:continue
        result.update(consumers(path))
    if not paths or ('VERSION' in paths and not release and not result & NATIVE):return ALL.copy()
    return result

def run(*args):
    return subprocess.check_output(args,timeout=60).decode().strip()
def git(*args):return run('git',*args)
def diff(base,head):
    data=subprocess.check_output(['git','diff','--name-only','--no-renames','-z','--no-ext-diff',base,head,'--'],timeout=60)
    return set(data.decode().split('\0'))-{''}
def semver(text):
    if not re.fullmatch(r'(?:0|[1-9]\d*)\.(?:0|[1-9]\d*)\.(?:0|[1-9]\d*)',text,re.ASCII):
        raise ValueError('Expected a stable three-part version')
    return tuple(map(int,text.split('.')))
def release_jobs(paths,previous,version,head=None):
    before,after=semver(previous),semver(version)
    if after<=before:raise ValueError('Release versions must increase')
    jobs=classify(paths,True)
    if not jobs & NATIVE:raise ValueError('No application change since the last release')
    if after[0]!=before[0] and after[1]!=0:
        raise ValueError('A new major release must start at MAJOR.0.0')
    if after[:2]!=before[:2]:
        if after[2]:
            # A failed .0 tag is immutable. A corrected patch on that line still
            # builds everything against the last *published* version.
            base = f'{after[0]}.{after[1]}.0'
            tag = 'refs/tags/v'+base
            if not head or not git('tag','--list','v'+base):
                raise ValueError('A new release line must start at MAJOR.MINOR.0')
            git('merge-base','--is-ancestor',tag,head)
            if git('show',tag+':VERSION') != base:
                raise ValueError('Invalid release line tag')
        return ALL.copy()
    if jobs & NATIVE==NATIVE:return ALL.copy()
    return jobs

def plan(env,event):
    ref,head,kind=env['GITHUB_REF'],env['GITHUB_SHA'],env['GITHUB_EVENT_NAME']
    if git('rev-parse','HEAD')!=head:raise ValueError('Wrong source commit')
    if kind=='push' and ref.startswith('refs/tags/'):
        version=Path('VERSION').read_text().strip()
        if ref!='refs/tags/v'+version or event.get('deleted') or event.get('forced'):
            raise ValueError('Tag must be new and match VERSION')
        git('merge-base','--is-ancestor',head,'origin/main')
        prev=run('gh','api','repos/{owner}/{repo}/releases/latest','--jq','.tag_name')
        if not prev.startswith('v'):raise ValueError('Unexpected release tag')
        semver(prev.removeprefix('v'))
        if prev=='v'+version:
            if git('rev-parse',prev+'^{commit}')!=head:raise ValueError('Moved tag')
            return set(),'recover',prev
        git('merge-base','--is-ancestor',prev,head)
        return release_jobs(diff(prev,head),prev.removeprefix('v'),version,head),'release',prev
    fallback=(ALL.copy(),'validate','')
    if kind not in ('push','pull_request'):return fallback
    try:
        if kind=='pull_request':
            pr=event['pull_request']
            base,tip=pr['base']['sha'],pr['head']['sha']
            paths=diff(git('merge-base',base,tip),tip)|diff(base,head)
        elif event.get('deleted') or event.get('forced'):
            return fallback
        elif event.get('created'):
            # A first push has an all-zero "before". Compare the whole topic
            # branch to its fork point, including earlier unpushed commits.
            if not ref.startswith('refs/heads/') or ref in ('refs/heads/main','refs/heads/site-production'):
                return fallback
            bases=git('merge-base','--all','refs/remotes/origin/main',head).splitlines()
            if len(bases)!=1:return fallback
            paths=diff(bases[0],head)
        else:
            git('merge-base','--is-ancestor',event['before'],head)
            paths=diff(event['before'],head)
    except (ValueError,UnicodeError,KeyError,subprocess.SubprocessError):return fallback
    jobs=classify(paths)
    publish=(kind=='push' and ref=='refs/heads/main' and jobs=={'web'} and 'VERSION' not in paths)
    return jobs,'site' if publish else 'validate',''

if __name__=='__main__':
    jobs,mode,previous=plan(os.environ,json.loads(Path(os.environ['GITHUB_EVENT_PATH']).read_text()))
    result={key:str(key in jobs).lower() for key in sorted(ALL)}
    result.update(mode=mode,previous=previous,platforms=','.join(sorted(jobs & NATIVE)))
    with open(os.environ['GITHUB_OUTPUT'],'a') as out:
        for key,value in result.items():print(f'{key}={value}',file=out)
    with open(os.environ['GITHUB_STEP_SUMMARY'],'a') as out:
        print(f"## {mode.title()} · {os.environ['GITHUB_SHA']}\n",file=out)
        for name in sorted(ALL):
            print(f"- {name} — {'required' if name in jobs else 'skipped, no affected input'}",file=out)
        print('- Documentation and workflow policy — required',file=out)
    print(result)
