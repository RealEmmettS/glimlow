"""Cross-browser checks against a static build, with all published installer combinations."""
from http.server import ThreadingHTTPServer,SimpleHTTPRequestHandler
from functools import partial
from pathlib import Path
import threading,sys,json,re
from playwright.sync_api import sync_playwright
from visual import compare

def check_ember_camera(page):
    # Sample the real shader at all four corners, including simultaneous
    # extremes of the two independent waves controlling zoom and vertical pan.
    source=Path('public/field.frag').read_text().split('void main()')[0]+"""
    void main() {
        vec2 corner=step(vec2(.5),coord);
        float y=emberCamera(plane(corner)).y;
        frag=vec4(y < -.001 ? 1. : 0.,0.,0.,1.);
    }
    """
    page.route('**/field.frag',lambda r:r.fulfill(body=source),times=1)
    page.evaluate("""async () => {
        const canvas=document.createElement('canvas');
        canvas.width=canvas.height=2;
        const {renderer}=await import('./demo.js');
        await renderer(canvas);
        const gl=canvas.getContext('webgl2');
        const uniform=name=>gl.getUniformLocation(gl.getParameter(gl.CURRENT_PROGRAM),name);
        const view=uniform('view'), flow=uniform('flow'), waves=uniform('waves');
        const pixels=new Uint8Array(16);
        for (const aspect of [1/8,9/16,1,16/9,1308/562,32/9,8])
        for (const angle of [.21,.36,.51])
        for (const zoom of [-1,1]) for (const pan of [-1,1]) {
            gl.uniform4f(view,aspect,1,0,0);
            gl.uniform4f(flow,Math.cos(angle),Math.sin(angle),0,0);
            gl.uniform4f(waves,0,0,zoom,pan);
            gl.drawArrays(gl.TRIANGLES,0,3);
            gl.readPixels(0,0,2,2,gl.RGBA,gl.UNSIGNED_BYTE,pixels);
            if (![0,4,8,12].every(i=>pixels[i]===255))
                throw Error(`Ember boundary visible at ${aspect}, ${angle}, ${zoom}, ${pan}`);
        }
    }""")

server=ThreadingHTTPServer(('127.0.0.1',0),partial(SimpleHTTPRequestHandler,directory='public'))
threading.Thread(target=server.serve_forever,daemon=True).start()
base=f'http://127.0.0.1:{server.server_port}/'
Path('build').mkdir(exist_ok=True)
presets=re.findall(r'PRESET\((\w+)\)',Path('src/presets.def').read_text())
history='https://github.com/RealEmmettS/glimlow/releases'
files={'windows':['Glimlow-x64.msi','Glimlow.exe'],'mac':['Glimlow-macOS-universal.pkg'],
       'linux':[f'Glimlow-linux-{cpu}.{ext}' for cpu in ('x64','arm64') for ext in ('AppImage','deb','rpm')]}
catalog={'tag':'v2.0.1','platforms':{key:{'files':items,'version':'2.0.1' if key=='mac' else '2.0.0'} for key,items in files.items()}}
downloads=history+'/download/'+catalog['tag']+'/'
with sync_playwright() as p:
    for engine in sys.argv[1:] or ['chromium','webkit','firefox']:
        browser=getattr(p,engine).launch()
        for platform,width,height,expected in [
                ('MacIntel',1440,900,'Glimlow-macOS-universal.pkg'),
                ('Win32',1280,720,'Glimlow-x64.msi'),
                ('Linux x86_64',1170,780,'Glimlow-linux-x64.AppImage'),
                ('Linux aarch64',1024,760,'Glimlow-linux-arm64.AppImage'),
                ('iPhone',390,844,None),('MacIntel',320,620,None)]:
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
            if width==1440:
                assert page.evaluate("""async () => {
                    for (const [rel, size] of [['icon', 48], ['apple-touch-icon', 180]]) {
                        const icon = new Image();
                        icon.src = document.querySelector('link[rel="'+rel+'"]').href;
                        await icon.decode();
                        if (icon.naturalWidth !== size || icon.naturalHeight !== size) return false;
                    }
                    const mark = document.querySelector('.hero-copy img');
                    await mark.decode();
                    return mark.naturalWidth === 128 && mark.naturalHeight === 128;
                }""")
            primary=page.locator('[data-download]').first
            assert primary.is_visible() and 'Glimlow' in page.title()
            if expected: assert primary.get_attribute('href')==downloads+expected,primary.get_attribute('href')
            else: assert 'Choose' in primary.inner_text()
            if width in (1440,390):page.screenshot(path=f'build/{engine}-{width}.png')
            if expected: page.get_by_text('Other downloads',exact=True).first.click()
            else: primary.click()
            assert page.locator('#downloads').is_visible()
            assert page.locator('#downloads a.text-action').get_attribute('href')==history
            for os,items in files.items():
                page.select_option('#os',os)
                for file in items:
                    if os=='linux':page.select_option('#arch',file.split('-')[-1].split('.')[0])
                    if os!='mac':page.select_option('#format',file.split('.')[-1])
                    # A platform patch changes the overall tag while other files keep their version.
                    assert page.locator('#chosen').get_attribute('href')==downloads+file
                    assert page.locator('#choice').inner_text()==file+' · '+catalog['platforms'][os]['version']
                    instructions=page.locator('#instructions').text_content()
                    if file.endswith('.exe'):
                        assert 'MSI' in instructions
                    else:
                        actions=['Activate Glimlow','Configure Timer']
                        actions+=['Save Timer','Disable Autostart'] if os=='linux' else ['Selected','Choose Saver','Restore Previous Saver']
                        assert all(label in instructions for label in actions),instructions
            if width in (1440,390):page.screenshot(path=f'build/chooser-{engine}-{width}.png')
            page.keyboard.press('Escape')
            assert primary.get_attribute('href').endswith('arm64.rpm')
            page.locator('[data-dialog="install"]').click()
            assert 'package' in page.locator('#instructions').inner_text()
            assert all(text in page.locator('#install').inner_text() for text in
                       ['Preferred style','Automatic','Color Preferences','Chaos','steps of 5','this session only',
                        'Sequential','Shuffle','15 styles','Ambient','Visualizer','microphone',
                        'trackpad','Preview','Escape','Edit rotation'])
            assert page.locator('#install').evaluate('d => d.scrollWidth <= d.clientWidth')
            assert page.locator('.styles [aria-pressed=true]').inner_text()=='Abyss'
            page.keyboard.press('Escape')
            # Safari can leave focus on the document until the next scroll frame.
            # Exercise the shortcut in the same turn as a click for both controls.
            assert page.evaluate('''() => {
                const styles = document.querySelectorAll('[data-mode]');
                const next = document.querySelector('#next-preset');
                for (const control of [styles[0], next]) {
                    document.activeElement.blur();
                    control.click();
                    if (document.activeElement !== control) return false;
                    const mode = Number(document.querySelector('[data-mode][aria-pressed=true]').dataset.mode);
                    control.dispatchEvent(new KeyboardEvent('keydown', {key:'f', bubbles:true}));
                    const pressed = document.querySelector('[data-mode][aria-pressed=true]');
                    if (Number(pressed.dataset.mode) !== (mode+1)%styles.length) return false;
                }
                return true;
            }''')
            page.locator('[data-mode="0"]').click()
            if width==390 and engine=='chromium':
                # Horizontal browsing should never pick another style.
                page.locator('.styles').hover()
                page.mouse.wheel(300,0)
                page.wait_for_function("document.querySelector('.styles').scrollLeft > 120")
                assert page.locator('.styles [aria-pressed=true]').inner_text()==presets[0]
            for next_name in presets[1:]+presets[:1]:
                page.keyboard.press('f')
                assert page.locator('.styles [aria-pressed=true]').inner_text()==next_name
            page.locator('#next-preset').click()
            assert page.locator('.styles [aria-pressed=true]').inner_text()==presets[1]
            page.locator('[data-mode="1"]').focus()
            page.keyboard.press('ArrowLeft')
            page.keyboard.press('ArrowLeft')
            assert page.locator('[data-mode]:focus').inner_text()==presets[-1]
            for key in ('7','8','9'):
                page.keyboard.press(key)
                assert page.locator('.styles [aria-pressed=true]').inner_text()==presets[int(key)-1]
            assert page.locator('[data-mode]').all_inner_texts()==presets and len(presets)==15
            if page.locator('#live').is_visible():
                page.get_by_label('Color Preferences').select_option(label='Teal')
                page.locator('#chaos').focus()
                for key,value in [('End','100'),('ArrowLeft','95'),('Home','0')]:
                    page.keyboard.press(key)
                    assert page.locator('#level').inner_text()==value
                assert page.locator('.dimmer output').inner_text()=='20 min'
            page.screenshot(path=f'build/demo-{engine}-{width}.png')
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
                    for index in range(len(presets)):
                        pixels=page.evaluate("""async ([index,count])=>{
                          const container=document.createElement('div');
                          container.style.cssText='width:192px;height:108px;position:absolute';
                          document.body.append(container);
                          const canvas=container.appendChild(document.createElement('canvas'));
                          const {renderer}=await import('./demo.js');
                          const draw=await renderer(canvas);
                          draw(40,Array.from({length:count},(_,i)=>Number(i===index)));
                          const gl=canvas.getContext('webgl2');
                          const data=new Uint8Array(192*108*4);
                          gl.readPixels(0,0,192,108,gl.RGBA,gl.UNSIGNED_BYTE,data);
                          container.remove();
                          return [...data];
                        }""",[index,len(presets)])
                        raw=bytes(pixels)
                        compare(index+1,b''.join(raw[r*768:(r+1)*768] for r in reversed(range(108))))
                    check_ember_camera(page)
            assert not errors,errors
            page.close()
        page=browser.new_page(reduced_motion='reduce',viewport=dict(width=390,height=844))
        page.add_init_script("""const get=HTMLCanvasElement.prototype.getContext;
            HTMLCanvasElement.prototype.getContext=function(type,...args){
                return type==='webgl2' ? null : get.call(this,type,...args);
            };""")
        page.goto(base)
        page.locator('[data-mode="0"]').click()
        page.wait_for_selector('#fallback[src]')
        for index,name in enumerate(presets):
            page.locator(f'[data-mode="{index}"]').click()
            assert page.locator('#fallback').get_attribute('src')==f'assets/{name.lower()}.mp4'
            assert page.locator('#fallback').get_attribute('poster')==f'assets/{name.lower()}.webp'
            assert page.locator('#fallback').evaluate('v=>v.paused')
        assert page.locator('#tuning').is_hidden()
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
