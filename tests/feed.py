"""Run the native updater against the publishing code without installing anything."""
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'ci'))
from release import PRODUCTS, assemble

with tempfile.TemporaryDirectory() as directory:
    folder = Path(directory)
    for files in PRODUCTS.values():
        for name in files:
            # Compatibility aliases must have identical contents.
            (folder / name).write_bytes(name.replace('ScreenFractal','Glimlow').encode() * 128)
    manifest = assemble('2.0.0','1'*40,PRODUCTS,None,folder)
    for key in ('windows','mac','linux'):
        patch = assemble('2.0.1','2'*40,{key},manifest,folder)
        for platform,item in patch['platforms'].items():
            for name in item['files']:
                subprocess.run([sys.argv[1],folder/'updates.txt',name,item['sha256'][name],
                                'update' if key == platform else 'current'],check=True)
