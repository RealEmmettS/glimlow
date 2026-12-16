"""Exercise the notarization command with local stubs, no signing keys or network."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class NotaryCommand(unittest.TestCase):
    def run_client(self, *outcomes):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            calls = path/'calls'
            artifact = path/'test.pkg'
            artifact.write_bytes(b'qualified')
            client = path/'xcrun'
            client.write_text('''#!/bin/bash
set -eu
[[ "$1 $2" == 'notarytool submit' && $(cat "$3") == qualified ]]
echo "$*" >> "$CALLS"
n=$(wc -l < "$CALLS" | tr -d " ")
case $(echo "$OUTCOMES" | cut -d ' ' -f "$n") in
  crash) exit 133;;
  partial) echo '{"id":"submitted"}'; exit 133;;
  auth) exit 1;;
  reject) echo '{"status":"Invalid"}';;
  accept) echo '{"status":"Accepted"}';;
  *) echo 'bad response';;
esac
''')
            parser = path/'plutil'
            parser.write_text('''#!/usr/bin/env python3
import json, sys
assert sys.argv[1:4]==['-extract','status','raw']
with open(sys.argv[4]) as f: print(json.load(f)['status'])
''')
            for tool in [client, parser]:
                tool.chmod(0o700)
            env = {'PATH':directory+os.pathsep+os.environ['PATH'], 'CALLS':str(calls),
                   'OUTCOMES':' '.join(outcomes), 'TMPDIR':directory}
            result = subprocess.run(['script/notarize.sh',artifact,'file','id','issuer'],
                                    env=env,capture_output=True,timeout=8)
            if outcomes[-1] == "accept":
                self.assertEqual(result.returncode, 0, result.stderr)
            lines = calls.read_text().splitlines()
            self.assertEqual(len(lines),len(outcomes))
            self.assertTrue(lines[0].endswith('--wait --output-format json'))
            if len(lines)==2:
                self.assertEqual(lines[1],lines[0]+' --no-s3-acceleration')
            self.assertFalse(list(path.glob('*/result.json')))
            return result.returncode

    def test_retry_crash_only(self):
        self.assertEqual(self.run_client('accept'),0)
        self.assertEqual(self.run_client('crash','accept'),0)
        for case in [('auth',), ('partial',), ('malformed',), ('reject',),
                     ('crash','crash'), ('crash','reject')]:
            with self.subTest(case=case):
                self.assertNotEqual(self.run_client(*case),0)
