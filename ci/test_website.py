"""Exercise the actual Git handoff against an isolated local remote."""
import io
import json
import os
from pathlib import Path
import tempfile
from unittest import TestCase
from unittest.mock import patch

import website
from scope import git


class WebsiteDelivery(TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.addCleanup(os.chdir, os.getcwd())
        os.chdir(folder.name)
        git('init', '--quiet', '-b', 'main')
        git('init', '--bare', '--quiet', 'remote.git')
        git('remote', 'add', 'origin', str(Path('remote.git').resolve()))
        Path('public').mkdir()
        Path('public/index.html').write_text('initial')
        Path('vercel.json').write_text('{}')
        git('add', 'public', 'vercel.json')
        self.original = self.commit('Original files')
        git('push', '-q', 'origin', 'HEAD:'+website.REF)
        Path('public/index.html').write_text('new site')
        Path('public/releases.json').write_text('bootstrap')
        Path('native.cpp').write_text('excluded')
        git('add', 'public', 'native.cpp')
        self.current = self.commit('Add website and app')
        git('update-ref', 'refs/remotes/origin/main', self.current)
        Path('public/releases.json').write_text('{"tag":"v2.1.0"}')
        Path('public/local.txt').write_text('excluded')
        env = patch.dict(os.environ, GITHUB_REF='refs/heads/main', MODE='site',
                         GITHUB_SHA=self.current, GITHUB_REPOSITORY='RealEmmettS/glimlow',
                         GITHUB_EVENT_NAME='push', GITHUB_RUN_ID='123', GITHUB_RUN_ATTEMPT='1')
        env.start()
        self.addCleanup(env.stop)

    def commit(self, message):
        git(*website.BOT, '-c', 'commit.gpgsign=false', 'commit', '-qm', message)
        return git('rev-parse', 'HEAD')

    def deployed(self):
        return git('rev-parse', 'origin/'+website.BRANCH)

    @patch('website.wait_for_site', return_value=True)
    def test_site_push(self, wait):
        website.deploy()
        site = self.deployed()
        wait.assert_called_once_with(site)
        files = git('ls-tree', '-r', '--name-only', site).splitlines()
        self.assertEqual(set(files), {'public/index.html', 'vercel.json', website.MARKER, website.CATALOG})
        self.assertEqual(website.blob(site, website.CATALOG), Path(website.CATALOG).read_bytes())
        self.assertEqual(git('rev-parse', site+'^'), self.original)
        self.assertEqual(git('rev-parse', 'HEAD'), self.current)
        self.assertEqual(git('show', ':public/releases.json'), 'bootstrap')
        self.assertEqual(website.select_source(self.original, site, 'v2.1.1'), self.current)
        with self.assertRaisesRegex(ValueError, 'older catalog'):
            website.select_source(self.current, site, 'v2.0.0')

    @patch('website.wait_for_site', side_effect=[False, True])
    def test_tag_rollback(self, wait):
        with patch.dict(os.environ, GITHUB_REF='refs/tags/v2.1.0', MODE='release'):
            with self.assertRaisesRegex(SystemExit, 'Previous site restored'):
                website.deploy()
        self.assertEqual(wait.call_count, 2)
        self.assertEqual(git('rev-parse', self.deployed()+'^^'), self.original)
        self.assertEqual(git('diff', '--name-only', self.original, self.deployed()), '')

    def test_deployment_boundary(self):
        for changes in [dict(GITHUB_EVENT_NAME='pull_request'), dict(GITHUB_REF='refs/heads/topic'),
                        dict(GITHUB_REPOSITORY='fork/glimlow'), dict(GITHUB_SHA=self.original),
                        dict(GITHUB_REF='refs/tags/v2.1.1', MODE='release')]:
            with patch.dict(os.environ, **changes):
                with self.assertRaisesRegex(ValueError, 'deployment source'):
                    website.deploy()
        self.assertEqual(self.deployed(), self.original)

    def test_production_poll(self):
        marker = b'{"source":"tested"}'
        tree = website.static_tree(self.current, b'catalog', marker)
        # Replace only this module's clock. Git subprocess waits also use time.sleep.
        with patch('website.time') as clock, patch('website.urlopen', side_effect=[
                OSError('unavailable'), io.BytesIO(b'catalog'), io.BytesIO(b'stale'),
                io.BytesIO(b'catalog'), io.BytesIO(marker), io.BytesIO(b'new site')]):
            clock.monotonic.side_effect = [0, 1, 2, 3, 181]
            self.assertTrue(website.wait_for_site(tree))
            self.assertEqual(clock.sleep.call_count, 2)

    def test_link_rejected(self):
        # Create a link entry in the index without needing OS symlink privileges.
        blob = git('hash-object', '-w', 'native.cpp')
        git('update-index', '--add', '--cacheinfo', '120000', blob, 'public/link')
        source = self.commit('Symlink fixture')
        with self.assertRaisesRegex(ValueError, 'regular files'):
            website.static_tree(source, b'catalog', b'marker')
