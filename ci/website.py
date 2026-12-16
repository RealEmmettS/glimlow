"""Deliver the tested static site through Vercel's GitHub integration."""
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import time
from http.client import HTTPException
from urllib.request import urlopen

from scope import git, semver

BRANCH = 'site-production'
REF = 'refs/heads/' + BRANCH
MARKER = 'public/glimlow-deployment.json'
CATALOG = 'public/releases.json'
BOT = ['-c', 'user.name=github-actions[bot]', '-c',
       'user.email=41898282+github-actions[bot]@users.noreply.github.com']


def blob(ref, path):
    return subprocess.check_output(['git', 'show', f'{ref}:{path}'])


def static_tree(source, catalog, marker):
    # A separate index excludes untracked files, local credentials and other build outputs.
    with tempfile.TemporaryDirectory() as directory:
        env = dict(os.environ, GIT_INDEX_FILE=str(Path(directory)/'index'))
        def index(*args, data=None):
            return subprocess.check_output(['git', *args], input=data, env=env)

        entries = index('ls-tree', '-rz', source, '--', 'public', 'vercel.json')
        for entry in entries.rstrip(b'\0').split(b'\0'):
            if not entry.startswith((b'100644 blob ', b'100755 blob ')):
                raise ValueError('Static files must be regular files')
        index('read-tree', '--empty')
        index('update-index', '-z', '--index-info', data=entries)
        for path, content in [(CATALOG, catalog), (MARKER, marker)]:
            digest = index('hash-object', '-w', '--stdin', data=content).decode().strip()
            index('update-index', '--add', '--cacheinfo', '100644', digest, path)
        tree = index('write-tree').decode().strip()
        for path in ('public/index.html', 'vercel.json'):
            git('cat-file', '-e', f'{tree}:{path}')
        return tree


def select_source(current, previous, tag):
    if not git('ls-tree', previous, '--', MARKER):
        return current  # Initial snapshot of the original site
    prior = json.loads(blob(previous, MARKER))
    if semver(tag.removeprefix('v')) < semver(prior['release'].removeprefix('v')):
        raise ValueError('Refusing to deploy an older catalog')
    source = prior['source']
    if not re.fullmatch('[0-9a-f]{40}', source):
        raise ValueError('Invalid prior website commit')
    common = git('merge-base', current, source)
    if common == current:
        # A newer website-only delivery can finish before a tag or recovery.
        return source
    if common != source:
        raise ValueError('Website history has diverged from main')
    return current


def push(tree, parent, message):
    commit = git(*BOT, 'commit-tree', tree, '-p', parent, '-m', message)
    # A normal fast-forward push also prevents rollback over a concurrent delivery.
    git('-c', 'credential.helper=', '-c', 'credential.helper=!gh auth git-credential',
        'push', 'origin', f'{commit}:{REF}')
    print(f'Pushed {BRANCH} at {commit}', flush=True)
    return commit


def wait_for_site(commit, timeout=180):
    routes = {'': blob(commit, 'public/index.html')}
    for path in (MARKER, CATALOG):
        if git('ls-tree', commit, '--', path):
            routes[path.removeprefix('public/')] = blob(commit, path)
    deadline = time.monotonic() + timeout
    attempt = 0
    while time.monotonic() < deadline:
        attempt += 1
        try:
            for route, expected in reversed(routes.items()):
                url = f'https://glimlow.vercel.app/{route}?deployment={commit}&attempt={attempt}'
                with urlopen(url, timeout=10) as response:
                    if response.read(len(expected)+1) != expected:
                        break
            else:
                print('Production matches', commit)
                return True
        except (OSError, HTTPException):
            pass  # The previous deployment may still be serving traffic.
        time.sleep(5)
    return False


def deploy():
    current = git('rev-parse', 'HEAD')
    catalog = Path(CATALOG).read_bytes()
    tag = json.loads(catalog)['tag']
    ref = os.environ['GITHUB_REF']
    mode = os.environ['MODE']
    if (os.environ['GITHUB_EVENT_NAME'] != 'push' or
            os.environ['GITHUB_REPOSITORY'] != 'RealEmmettS/glimlow' or
            os.environ['GITHUB_SHA'] != current or
            not ((mode == 'site' and ref == 'refs/heads/main') or
                 (mode in ('release', 'recover') and ref == 'refs/tags/'+tag))):
        raise ValueError('Unexpected deployment source')
    git('merge-base', '--is-ancestor', current, 'origin/main')
    previous = git('rev-parse', 'refs/remotes/origin/'+BRANCH)
    source = select_source(current, previous, tag)
    marker = {'source': source, 'release': tag, 'run': os.environ['GITHUB_RUN_ID'],
              'attempt': os.environ['GITHUB_RUN_ATTEMPT']}
    tree = static_tree(source, catalog, (json.dumps(marker)+'\n').encode())
    commit = push(tree, previous, f'Deploy website from {source} with {tag} downloads')
    if not wait_for_site(commit):
        rollback = push(git('rev-parse', previous+'^{tree}'), commit, f'Restore site from {previous}')
        if not wait_for_site(rollback):
            raise SystemExit('Could not confirm the restored site. Inspect Vercel deployments.')
        raise SystemExit('Production verification failed. Previous site restored.')


if __name__ == '__main__':
    deploy()
