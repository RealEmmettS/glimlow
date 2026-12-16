import json,re,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
from scope import classify,release_jobs,ALL,semver,plan
from release import assemble,PRODUCTS,validate

class Policy(unittest.TestCase):
    def test_history(self):
        self.assertEqual(classify(['public/index.html','public/styles.css','public/assets/glimlow-display.woff2',
                                   'public/assets/share.jpg','tools/build_wordmark.py']),{'web'})
    def test_impact(self):
        self.assertEqual(classify(['README.md','docs/engineering.md','AGENTS.md']),set())
        self.assertEqual(classify(['macos/App.mm','docs/engineering.md']),{'mac'})
        self.assertEqual(classify(['linux/main.cpp','src/app.rc']),{'linux','windows'})
        self.assertEqual(classify(['public/app.js','windows/update.h']),{'web','windows'})
        for paths in [[],['unknown'],['src/art.hlsl'],['ci/scope.py'],['src/presets.def'],['VERSION']]:
            self.assertEqual(classify(paths),ALL)
    @patch('scope.git',return_value='abc')
    @patch('scope.diff')
    def test_automatic_deployment(self,diff,git):
        event={'before':'old'}
        env={'GITHUB_EVENT_NAME':'push','GITHUB_SHA':'abc','GITHUB_REF':'refs/heads/main'}
        diff.return_value={'public/styles.css','README.md'}
        self.assertEqual(plan(env,event),({'web'},'site',''))
        self.assertEqual(plan(dict(env,GITHUB_REF='refs/heads/topic'),event),({'web'},'validate',''))
        self.assertEqual(plan(dict(env,GITHUB_EVENT_NAME='pull_request'),
                              {'pull_request':{'base':{'sha':'base'},'head':{'sha':'abc'}}}),({'web'},'validate',''))
        self.assertEqual(plan(env,dict(event,forced=True)),(ALL,'validate',''))
        diff.return_value={'public/styles.css','linux/update.cpp'}
        self.assertEqual(plan(env,event),({'web','linux'},'validate',''))
        diff.return_value={'docs/engineering.md'}
        self.assertEqual(plan(env,event),(set(),'validate',''))
        self.assertEqual(plan(dict(env,GITHUB_EVENT_NAME='schedule'),{}),(ALL,'validate',''))

    @patch('scope.git',return_value='abc')
    @patch('scope.diff',return_value={'VERSION','macos/App.mm'})
    @patch('scope.run',return_value='v2.0.0')
    @patch('scope.Path.read_text',return_value='2.0.1')
    def test_tag_scope(self,*mocks):
        env={'GITHUB_EVENT_NAME':'push','GITHUB_SHA':'abc','GITHUB_REF':'refs/tags/v2.0.1'}
        self.assertEqual(plan(env,{}),({'mac'},'release','v2.0.0'))
        for event in [{'forced':True},{'deleted':True}]:
            with self.assertRaises(ValueError):plan(env,event)
        with self.assertRaises(ValueError):plan(dict(env,GITHUB_REF='refs/tags/v2.1.0'),{})

    def test_versions(self):
        self.assertEqual(release_jobs(['macos/Saver.mm','VERSION'],'2.0.9','2.0.10'),{'mac'})
        self.assertEqual(release_jobs(['linux/update.cpp','VERSION'],'2.0.2','2.1.0'),ALL)
        with self.assertRaises(ValueError):release_jobs(['VERSION'],'2.0.1','2.0.2')
        with self.assertRaises(ValueError):release_jobs(['linux/main.cpp'],'2.0.1','2.0.0')
        for bad in ['v1.1.1','2.0.03','../1.2.3','1.2.3-beta']:
            with self.assertRaises(ValueError):semver(bad)
    def test_reuse(self):
        with tempfile.TemporaryDirectory() as d:
            folder=Path(d)
            for names in PRODUCTS.values():
                for name in names:(folder/name).write_bytes(b'A'*1024)
            old=assemble('2.0.0','a'*40,PRODUCTS,None,folder)
            (folder/PRODUCTS['mac'][0]).write_bytes(b'B'*1024)
            new=assemble('2.0.1','b'*40,{'mac'},old,folder)
            self.assertEqual(new['platforms']['windows'],old['platforms']['windows'])
            self.assertIn('2.0.1 Glimlow-x64.msi 2.0.0 ',(folder/'updates.txt').read_text())
            self.assertIn('2.0.1 Glimlow-macOS-universal.pkg 2.0.1 ',(folder/'updates.txt').read_text())
            (folder/PRODUCTS['linux'][0]).write_bytes(b'C'*1024)
            with self.assertRaises(ValueError):assemble('2.0.2','c'*40,{'mac'},old,folder)
            (folder/PRODUCTS['mac'][0]).unlink()
            with self.assertRaises(ValueError):assemble('2.0.2','c'*40,PRODUCTS,None,folder)
    def test_preset_assets(self):
        names=re.findall(r'PRESET\((\w+)\)',Path('src/presets.def').read_text())
        buttons=re.findall(r'data-mode="(\d+)"[^>]*>(\w+)</button>',Path('public/index.html').read_text())
        self.assertEqual(buttons, [(str(i),name) for i,name in enumerate(names)])
        for name in names:
            for ext in ('mp4','webp'):
                self.assertGreater((Path('public/assets')/(name.lower()+'.'+ext)).stat().st_size,1024)
    def test_signing_boundary(self):
        workflows = Path('.github/workflows')
        for file in workflows.glob('*.yml'):
            if file.name == 'delivery.yml':
                continue
            source = file.read_text()
            self.assertNotRegex(source, r'(?:^|[ {(])secrets[.\[]')
            self.assertNotIn('secrets: inherit', source)
            self.assertNotIn('pull_request_target', source)
        ci = (workflows/'ci.yml').read_text()
        self.assertIn("needs.gate.result == 'success'", ci)
        self.assertIn('ci/check-secrets.sh', ci)
        sign, site = (workflows/'delivery.yml').read_text().split('\n  deploy:')
        self.assertIn("github.event_name == 'push'", sign)
        self.assertIn("startsWith(github.ref,'refs/tags/v')", sign)
        self.assertIn('environment: apple-signing', sign)
        self.assertIn('script/package-macos.sh --release', sign)
        self.assertIn('path: dist/Glimlow-macOS-universal.pkg', sign)
        self.assertNotIn('secrets.APPLE_', site)
        self.assertNotIn('secrets.VERCEL_', sign)

    def test_docs(self):
        self.assertEqual(Path('AGENTS.md').read_bytes(),Path('CLAUDE.md').read_bytes())
        for name in ('AGENTS.md','README.md'):
            text=Path(name).read_text().lower()
            for word in ('automatically','patch','version','tag','parity','website'):
                self.assertIn(word,text)
if __name__=='__main__':unittest.main()
