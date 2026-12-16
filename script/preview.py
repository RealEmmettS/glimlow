#!/usr/bin/env python3
"""Preview the selector with real, unpublished installers from a staged build."""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import shutil
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/'ci'))
from release import sha, validate

def prepare(site, packages):
    catalog = json.loads((packages/'releases.json').read_text())
    validate(catalog, catalog['tag'])
    shutil.copytree(root/'public',site)
    shutil.copyfile(packages/'releases.json', site/'releases.json')
    folder = site/'download'/catalog['tag']
    folder.mkdir(parents=True)
    for platform in catalog['platforms'].values():
        for name in platform['files']:
            file = packages/name
            if sha(file) != platform['sha256'][name]:
                raise ValueError(f'Unexpected contents of {name}')
            shutil.copyfile(file,folder/name)
    js = site/'downloads.js'
    js.write_text(js.read_text().replace("repo + '/download/'", "location.origin + '/download/'"))
    html = site/'index.html'
    html.write_text(html.read_text().replace('https://github.com/RealEmmettS/glimlow/releases/latest/download/SHA256SUMS.txt','/SHA256SUMS.txt')
                    .replace('<title>Glimlow', '<title>Local test build · Glimlow'))
    shutil.copyfile(packages/'SHA256SUMS.txt',site/'SHA256SUMS.txt')

if __name__=='__main__':
    with TemporaryDirectory() as directory:
        path = Path(directory)/'site'
        prepare(path, root/'dist')
        handler = partial(SimpleHTTPRequestHandler,directory=str(path))
        with ThreadingHTTPServer(('127.0.0.1',8124),handler) as http:
            print('Local test installers at http://127.0.0.1:8124/ . Press Control-C to stop.',flush=True)
            try: http.serve_forever()
            except KeyboardInterrupt: pass
