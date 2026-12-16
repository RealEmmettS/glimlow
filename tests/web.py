"""Cross-browser checks against a static build, with all published installer combinations."""
from http.server import ThreadingHTTPServer,SimpleHTTPRequestHandler
from functools import partial
from pathlib import Path
import threading,sys,json
from playwright.sync_api import sync_playwright
from visual import compare

server=ThreadingHTTPServer(('127.0.0.1',0),partial(SimpleHTTPRequestHandler,directory='public'))
threading.Thread(target=server.serve_forever,daemon=True).start()
base=f'http://127.0.0.1:{server.server_port}/'
Path('build').mkdir(exist_ok=True)
files={'windows':['Glimlow-x64.msi','Glimlow.exe'],'mac':['Glimlow-macOS-universal.pkg'],
       'linux':[f'Glimlow-linux-{cpu}.{ext}' for cpu in ('x64','arm64') for ext in ('AppImage','deb','rpm')]}
catalog={'tag':'v2.0.1','platforms':{key:{'files':items,'version':'2.0.1' if key=='mac' else '2.0.0'} for key,items in files.items()}}
with sync_playwright() as p:
    for engine in sys.argv[1:] or ['chromium','webkit','firefox']:
        browser=getattr(p,engine).launch()
        for platform,width,height,expected in [('MacIntel',1440,900,'.pkg'),('Win32',1280,720,'.msi'),('Linux aarch64',1024,760,'arm64.AppImage'),('iPhone',390,844,None),('MacIntel',320,620,None)]:
            page=browser.new_page(viewport=dict(width=width,height=height),reduced_motion='reduce')
            page.set_default_timeout(6000)
            errors=[]
            page.on('pageerror',lambda error:errors.append(str(error)))
            page.on('console',lambda m: errors.append(m.text) if m.type in ('error','warning') and 'shader' in m.text.lower() else None)
            page.add_init_script(f'''Object.defineProperties(navigator, {{
                platform: {{value:{json.dumps(platform)}}}, userAgentData: {{value:undefined}},
                maxTouchPoints: {{value:{5 if width<=390 else 0}}}, userAgent: {{value:{json.dumps(platform)}}}
            }});''')
            page.route('**/releases.json',lambda r:r.fulfill(json=catalog))
            page.goto(base)
            page.wait_for_function('document.querySelector("#chosen").hasAttribute("href")')
            primary=page.locator('[data-download]').first
            assert primary.is_visible() and 'Glimlow' in page.title()
            if expected: assert primary.get_attribute('href').endswith(expected),primary.get_attribute('href')
            else: assert 'Choose' in primary.inner_text()
            if width in (1440,390):page.screenshot(path=f'build/{engine}-{width}.png')
            if expected: page.get_by_text('Other downloads',exact=True).first.click()
            else: primary.click()
            assert page.locator('#downloads').is_visible()
            for os,items in files.items():
                page.select_option('#os',os)
                for file in items:
                    if os=='linux':page.select_option('#arch',file.split('-')[-1].split('.')[0])
                    if os!='mac':page.select_option('#format',file.split('.')[-1])
                    assert page.locator('#chosen').get_attribute('href').endswith('/'+file)
            if width in (1440,390):page.screenshot(path=f'build/chooser-{engine}-{width}.png')
            page.keyboard.press('Escape')
            assert primary.get_attribute('href').endswith('arm64.rpm')
            page.locator('[data-dialog="install"]').click()
            assert 'package' in page.locator('#instructions').inner_text()
            page.keyboard.press('Escape')
            # Safari can leave focus on the document until the next scroll frame.
            # Exercise the shortcut in the same turn as a click for both controls.
            assert page.evaluate('''() => {
                const silk = document.querySelector('[data-mode="0"]');
                const next = document.querySelector('#next-preset');
                for (const control of [silk, next]) {
                    document.activeElement.blur();
                    control.click();
                    if (document.activeElement !== control) return false;
                    const mode = Number(document.querySelector('[data-mode][aria-pressed=true]').dataset.mode);
                    control.dispatchEvent(new KeyboardEvent('keydown', {key:'f', bubbles:true}));
                    const pressed = document.querySelector('[data-mode][aria-pressed=true]');
                    if (Number(pressed.dataset.mode) !== (mode+1)%6) return false;
                }
                return true;
            }''')
            page.locator('[data-mode="0"]').click()
            for next_name in ('Prism','Abyss','Bloom','Ember','Echo','Silk'):
                page.keyboard.press('f')
                assert page.locator('.styles [aria-pressed=true]').inner_text()==next_name
            page.locator('#next-preset').click()
            assert page.locator('.styles [aria-pressed=true]').inner_text()=='Prism'
            page.locator('#expand-demo').click()
            page.keyboard.press('Escape')
            assert page.locator('#expand-demo').is_visible()
            assert page.evaluate('document.documentElement.scrollWidth<=innerWidth')
            if width==1440:
                page.wait_for_function('!document.querySelector("#live").hidden || document.querySelector("#fallback").hasAttribute("src")')
                live=page.locator('#live').is_visible()
                print(engine,'WebGL' if live else 'video fallback',errors,flush=True)
                if engine=='chromium':
                    assert live,errors
                    for index in range(6):
                        pixels=page.evaluate("""async index=>{
                          const container=document.createElement('div');
                          container.style.cssText='width:192px;height:108px;position:absolute';
                          document.body.append(container);
                          const canvas=container.appendChild(document.createElement('canvas'));
                          const {renderer}=await import('./demo.js');
                          const draw=await renderer(canvas);
                          draw(40,Array.from({length:6},(_,i)=>Number(i===index)));
                          const gl=canvas.getContext('webgl2');
                          const data=new Uint8Array(192*108*4);
                          gl.readPixels(0,0,192,108,gl.RGBA,gl.UNSIGNED_BYTE,data);
                          container.remove();
                          return [...data];
                        }""",index)
                        raw=bytes(pixels)
                        compare(index+1,b''.join(raw[r*768:(r+1)*768] for r in reversed(range(108))))
            assert not errors,errors
            page.close()
        page=browser.new_page(reduced_motion='reduce')
        page.add_init_script("""Object.defineProperty(navigator,'userAgentData',{value:{
            mobile:false,platform:'Linux',getHighEntropyValues:async()=>({architecture:'arm',bitness:'64'})
        }});""")
        page.route('**/releases.json',lambda r:r.fulfill(json=catalog))
        page.goto(base)
        page.wait_for_function("document.querySelector('[data-download]').href.endsWith('arm64.AppImage')")
        page.unroute('**/releases.json')
        page.route('**/releases.json',lambda r:r.fulfill(status=503,body='offline'))
        page.reload()
        page.locator('[data-download]').first.click()
        assert page.locator('#downloads').is_visible() and page.locator('#chosen').is_hidden()
        assert page.locator('#downloads a.text-action').get_attribute('href').endswith('/releases')
        page.close()
        page=browser.new_page()
        page.goto(base+'?screenshot=1&p=0.25')
        page.wait_for_selector('#screenshot-ready')
        page.screenshot(path='build/story-'+engine+'.png')
        browser.close()
        print(engine,'PASS',flush=True)
