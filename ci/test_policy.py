import io,json,re,shutil,tempfile,unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch
from scope import classify,release_jobs,ALL,semver,plan
from release import assemble,PRODUCTS,ASSETS,CATALOG,sha,upload_files,verify_live,publish
from prepare import bump,main as prepare
from test_website import WebsiteDelivery
from test_notarize import NotaryCommand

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

    @patch('scope.git')
    @patch('scope.diff')
    def test_first_branch_push(self,diff,git):
        env={'GITHUB_EVENT_NAME':'push','GITHUB_SHA':'abc','GITHUB_REF':'refs/heads/feature'}
        event={'created':True,'before':'0'*40}
        for paths,expected in [({'public/app.js','tests/web.py'},{'web'}),
                               ({'macos/Saver.mm'},{'mac'}),
                               ({'src/main.cpp','linux/main.cpp'},{'windows','linux'}),
                               ({'ci/scope.py'},ALL),(set(),ALL)]:
            git.side_effect=['abc','base']
            diff.return_value=paths
            self.assertEqual(plan(env,event),(expected,'validate',''))
            git.assert_called_with('merge-base','--all','refs/remotes/origin/main','abc')
            diff.assert_called_with('base','abc')
        diff.reset_mock()
        for base in ('','base1\nbase2'):
            git.side_effect=['abc',base]
            self.assertEqual(plan(env,event),(ALL,'validate',''))
        for ref in ('refs/heads/main','refs/heads/site-production'):
            git.side_effect=['abc']
            self.assertEqual(plan(dict(env,GITHUB_REF=ref),event),(ALL,'validate',''))
        diff.assert_not_called()

    def test_automation_is_not_an_installer_change(self):
        policy={'ci/test_policy.py','ci/scope.py','ci/release.py'}
        self.assertEqual(classify(policy),ALL)
        with self.assertRaisesRegex(ValueError,'No application change'):
            release_jobs(policy|{'VERSION'},'2.0.2','2.0.3')
        self.assertEqual(release_jobs(policy|{'VERSION','macos/App.mm'},'2.0.2','2.0.3'),{'mac'})
        self.assertEqual(release_jobs(policy|{'unknown'},'2.0.2','2.0.3'),ALL)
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
        with patch('scope.run',return_value='v2.0.1'):
            self.assertEqual(plan(env,{}),(set(),'recover','v2.0.1'))
            with patch('scope.git',side_effect=['abc','','moved']):
                with self.assertRaisesRegex(ValueError,'Moved tag'):plan(env,{})

    def test_bumps(self):
        self.assertEqual(bump('2.4.9','major'),'3.0.0')
        self.assertEqual(bump('2.4.9','minor'),'2.5.0')
        self.assertEqual(bump('2.4.9','patch'),'2.4.10')
        for bad in ('3.1.0','3.0.1','2.5.1'):
            with self.assertRaises(ValueError):release_jobs(['macos/App.mm'],'2.4.9',bad)
        self.assertEqual(release_jobs(['macos/App.mm'],'2.4.9','3.0.0'),ALL)
        self.assertEqual(release_jobs(['src/scene.h'],'2.4.9','2.4.10'),ALL)

    @patch('prepare.gh',return_value='v2.4.9')
    @patch('prepare.git',return_value='')
    @patch('prepare.diff',return_value={'macos/Saver.mm'})
    def test_prepare(self,diff,git,gh):
        with tempfile.TemporaryDirectory() as directory, redirect_stdout(io.StringIO()) as output:
            version=Path(directory)/'VERSION'
            version.write_text('2.4.9\n')
            with patch('prepare.Path',return_value=version):
                for command in ('tag','ls-remote'):
                    git.side_effect=lambda op,*args: 'v2.4.10' if op==command else ''
                    with self.assertRaisesRegex(SystemExit,'already exists'):
                        prepare(['--bump','patch'])
                    self.assertEqual(version.read_text(),'2.4.9\n')
                git.side_effect=None
                diff.return_value={'public/index.html'}
                for level in ('patch','minor','major'):
                    with self.assertRaisesRegex(SystemExit,'No application change'):
                        prepare(['--bump',level])
                self.assertEqual(version.read_text(),'2.4.9\n')
                diff.return_value={'macos/Saver.mm'}
                prepare(['--bump','patch'])
                self.assertIn('Carry forward: linux, windows',output.getvalue())
                prepare([])
                with self.assertRaisesRegex(SystemExit,'already'):
                    prepare(['--bump','patch'])
                self.assertEqual(version.read_text(),'2.4.10\n')
                for call in git.call_args_list:
                    self.assertIn(call.args[0],('merge-base','tag','ls-remote'))
                    if call.args[0]=='tag':self.assertEqual(call.args[1],'--list')
                for call in gh.call_args_list:self.assertEqual(call.args[:2],('release','view'))

    def test_unpublished_line(self):
        def retry():
            return release_jobs(['macos/App.mm','VERSION'],'1.1.0','2.0.1','HEAD')
        with patch('scope.git',side_effect=['v2.0.0','','2.0.0']) as git:
            self.assertEqual(retry(),ALL)
            self.assertEqual(git.call_args_list[1].args,('merge-base','--is-ancestor','refs/tags/v2.0.0','HEAD'))
        for answers in ([''],['v2.0.0','','1.1.0']):
            with patch('scope.git',side_effect=answers), self.assertRaises(ValueError):retry()

    def test_versions(self):
        self.assertEqual(release_jobs(['macos/Saver.mm','VERSION'],'2.0.9','2.0.10'),{'mac'})
        self.assertEqual(release_jobs(['linux/update.cpp','VERSION'],'2.0.2','2.1.0'),ALL)
        with self.assertRaises(ValueError):release_jobs(['VERSION'],'2.0.1','2.0.2')
        with self.assertRaises(ValueError):release_jobs(['linux/main.cpp'],'2.0.1','2.0.0')
        for bad in ['v1.1.1','2.0.03','../1.2.3','1.2.3-beta','1.2.3０']:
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
            win=assemble('2.0.2','c'*40,{'windows'},new,folder)
            self.assertEqual({k:v['version'] for k,v in win['platforms'].items()},
                             {'mac':'2.0.1','windows':'2.0.2','linux':'2.0.0'})
            shared=assemble('2.1.0','d'*40,PRODUCTS,None,folder)
            self.assertEqual({v['version'] for v in shared['platforms'].values()},{'2.1.0'})
            (folder/PRODUCTS['linux'][0]).write_bytes(b'C'*1024)
            with self.assertRaises(ValueError):assemble('2.0.2','c'*40,{'mac'},old,folder)
            (folder/PRODUCTS['mac'][0]).unlink()
            with self.assertRaises(ValueError):assemble('2.0.2','c'*40,PRODUCTS,None,folder)

    @patch.dict('os.environ',GITHUB_SHA='a'*40,GITHUB_REF_NAME='v2.0.2',PREVIOUS='v1.1.0')
    @patch('release.metadata',return_value={'tag_name':'v1.1.0'})
    @patch('release.gh')
    def test_notes_from_last_public_release(self,gh,metadata):
        with tempfile.TemporaryDirectory() as directory:
            folder=Path(directory)
            for names in PRODUCTS.values():
                for name in names:(folder/name).write_bytes(b'A'*1024)
            assemble('2.0.2','a'*40,PRODUCTS,None,folder)
            assets=[{'name':p.name,'digest':'sha256:'+sha(p)} for p in upload_files(folder)]
            gh.side_effect=['a'*40,'[]','','',json.dumps({'assets':assets}),'']
            with patch('release.OUTPUT',folder), patch('release.CATALOG',folder/'releases.json'):
                publish()
            create=gh.call_args_list[2].args
            self.assertEqual(create[:3],('release','create','v2.0.2'))
            self.assertIn('--generate-notes',create)
            self.assertEqual(create[create.index('--notes-start-tag')+1],'v1.1.0')
            self.assertEqual(gh.call_args.args[:3],('release','edit','v2.0.2'))

    @patch('release.git',return_value='a'*40)
    @patch('release.gh')
    @patch('release.metadata')
    @patch('release.urlopen')
    def test_live_verification(self,request,metadata,gh,git):
        bootstrap=CATALOG.read_bytes()
        with tempfile.TemporaryDirectory() as directory, redirect_stdout(io.StringIO()):
            public=Path(directory)
            for names in PRODUCTS.values():
                for name in names:(public/name).write_bytes(b'A'*1024)
            assemble('2.1.0','a'*40,PRODUCTS,None,public)
            self.assertEqual({path.name for path in upload_files(public)},ASSETS)
            (public/'unexpected').touch()
            with self.assertRaisesRegex(ValueError,'public assets'):upload_files(public)
            (public/'unexpected').unlink()

            def download(*args):
                if args[0]=='api':return 'a'*40
                self.assertEqual(args[:2],('release','download'))
                name=args[args.index('--pattern')+1]
                shutil.copyfile(public/name,Path(args[-1])/name)
            gh.side_effect=download
            def snapshot(_):
                return {'tag_name':'v2.1.0','assets':[
                    {'name':name,'digest':'sha256:'+sha(public/name)} for name in ASSETS]}
            metadata.side_effect=snapshot
            catalog=(public/'releases.json').read_bytes()
            html=Path('public/index.html').read_bytes()
            marker=json.dumps({'source':'a'*40, 'release':'v2.1.0'}).encode()
            request.side_effect=[io.BytesIO(catalog),io.BytesIO(html),io.BytesIO(marker)]
            verify_live('v2.1.0')
            with self.assertRaisesRegex(ValueError,'expected tag'):verify_live('v2.0.9')
            request.side_effect=[io.BytesIO(catalog),io.BytesIO(html),io.BytesIO(b'{}')]
            with self.assertRaisesRegex(ValueError,'Production marker'):verify_live()
            request.side_effect=[io.BytesIO(catalog),io.BytesIO(b'stale')]
            with self.assertRaisesRegex(ValueError,'Production'):verify_live()
            # Even a correctly hashed upload must agree with the website's catalog.
            feed=public/'updates.txt'
            sums=public/'SHA256SUMS.txt'
            before=sha(feed)
            feed.write_bytes(feed.read_bytes().replace(b'2.1.0',b'2.1.1'))
            sums.write_text(sums.read_text().replace(before,sha(feed)))
            with self.assertRaisesRegex(ValueError,'updates.txt'):verify_live()
            (public/PRODUCTS['mac'][0]).write_bytes(b'B'*1024)
            with self.assertRaisesRegex(ValueError,'Bad public asset'):verify_live()
        self.assertEqual(CATALOG.read_bytes(),bootstrap)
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
            if file.name == 'ci.yml':
                continue
            source = file.read_text()
            self.assertNotRegex(source, r'(?:^|[ {(])secrets[.\[]')
            self.assertNotIn('secrets: inherit', source)
            self.assertNotIn('pull_request_target', source)
        ci = (workflows/'ci.yml').read_text()
        self.assertIn("needs.gate.result == 'success'", ci)
        self.assertIn('ci/check-secrets.sh', ci)
        before, signing = ci.split('\n  sign:')
        sign, publish = signing.split('\n  delivery:')
        site = (workflows/'delivery.yml').read_text()
        self.assertNotIn('secrets.', before.replace('check-secrets.sh',''))
        self.assertNotIn('secrets:', publish)
        self.assertNotIn('secrets.', publish)
        self.assertNotIn('secrets: inherit', ci)
        self.assertNotIn('pull_request_target', ci)
        self.assertIn("needs.gate.result == 'success'", sign)
        self.assertIn("needs.sign.result == 'success'", publish)
        self.assertIn("needs.scope.outputs.mode == 'release'", sign)
        self.assertIn("contains(needs.scope.outputs.platforms,'mac')", sign)
        self.assertEqual(sign.count('secrets.APPLE_'), 7)
        self.assertNotIn('secrets.', sign.split('Sign and notarize')[0])
        self.assertNotIn('secrets.', sign.split('script/package-macos.sh --release')[1])
        self.assertIn("github.event_name == 'push'", sign)
        self.assertIn("startsWith(github.ref,'refs/tags/v')", sign)
        self.assertIn('environment: apple-signing', sign)
        self.assertIn('script/package-macos.sh --release', sign)
        self.assertIn('path: dist/Glimlow-macOS-universal.pkg', sign)
        self.assertNotIn('secrets.APPLE_', site)
        self.assertNotRegex(site, r'(?:^|[ {(])secrets[.\[]')
        self.assertNotIn('VERCEL_', sign+site)
        self.assertIn('environment: production', site)
        self.assertIn('fetch-depth: 0', site)
        self.assertLess(site.index('ci/release.py verify'), site.index('ci/website.py'))
        self.assertNotIn('VERCEL_TOKEN', Path('script/release-setup.py').read_text())
        config = json.loads(Path('vercel.json').read_text())
        self.assertFalse(config['git']['deploymentEnabled']['main'])
        self.assertTrue(config['git']['deploymentEnabled'].get('site-production', True))

    def test_docs(self):
        self.assertEqual(Path('AGENTS.md').read_bytes(),Path('CLAUDE.md').read_bytes())
        for name in ('AGENTS.md','README.md','docs/releasing.md'):
            text=Path(name).read_text().lower()
            for word in ('automatically','patch','version','tag','website','vmajor.minor.patch','site-production'):
                self.assertIn(word,text)
            for level in ('major','minor','patch'):
                self.assertIn('python3 ci/prepare.py --bump '+level,text)
            if name!='docs/releasing.md':self.assertIn('parity',text)
            if name!='README.md':
                for command in ('git tag -a "v$version"','git push origin "refs/tags/v$version"',
                                'python3 script/release-setup.py','gh run watch "$run_id" --exit-status',
                                'python3 ci/release.py verify-live --expect-tag','gh run rerun "$run_id"'):
                    self.assertIn(command,text)
if __name__=='__main__':unittest.main()
