"""Preview a release or update VERSION. Never create a tag, publish or deploy."""
import argparse
from pathlib import Path

from release import REPO, gh
from scope import NATIVE, diff, git, release_jobs, semver


def bump(version, level):
    major, minor, patch = semver(version)
    if level == 'major':
        return f'{major+1}.0.0'
    if level == 'minor':
        return f'{major}.{minor+1}.0'
    if level == 'patch':
        return f'{major}.{minor}.{patch+1}'
    raise ValueError('Choose major, minor or patch')


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bump', choices=['major', 'minor', 'patch'],
                        help='Write VERSION once, starting at the latest public release')
    args = parser.parse_args(argv)
    file = Path('VERSION')
    current = file.read_text().strip()
    latest = gh('release', 'view', '--repo', REPO, '--json', 'tagName', '--jq', '.tagName')
    previous = latest.removeprefix('v')
    if latest != 'v'+previous:
        raise SystemExit('Unexpected release tag')
    try:
        semver(previous)
        git('merge-base', '--is-ancestor', latest, 'HEAD')
        version = current
        if args.bump:
            if current != previous:
                raise ValueError(f'VERSION is already {current}, latest published is {previous}. '
                                 'Review the pending version before changing it.')
            version = bump(previous, args.bump)
        jobs = release_jobs(diff(latest, 'HEAD') | {'VERSION'}, previous, version, 'HEAD')
    except ValueError as error:
        raise SystemExit(str(error)) from None
    tag = 'v'+version
    if git('tag', '--list', tag) or git('ls-remote', '--tags', 'origin', 'refs/tags/'+tag):
        raise SystemExit(f'{tag} already exists. Inspect its run before retrying.')
    print(f'Latest public release {latest}, candidate {tag}')
    print('Required checks (committed changes):', ', '.join(sorted(jobs)))
    print('Carry forward:', ', '.join(sorted(NATIVE-jobs)) or 'none')
    if args.bump:
        file.write_text(version+'\n')
        print('Updated VERSION. Commit it with the release changes.')
    print('No tag created. Nothing published.')


if __name__ == '__main__':
    main()
