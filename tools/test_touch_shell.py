#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Browser regression test; runs the patched index.html with a mock WASM loader.
Install: python -m pip install playwright; python -m playwright install chromium
Run: python test_touch_shell.py --repo /path/to/WebBlueMSX-Plus
Optional --browser /path/to/chromium for a system-installed Chromium.
"""
import argparse, json
from pathlib import Path
from playwright.sync_api import sync_playwright

parser = argparse.ArgumentParser()
parser.add_argument('--repo', type=Path, default=Path.cwd())
parser.add_argument('--browser', default=None)
args = parser.parse_args()
html = (args.repo / 'web/index.html').read_text(encoding='utf-8')

def check(page, mask):
    page.wait_for_function('(m) => window.Module.webTouchMask === m', arg=mask, timeout=2500)
    assert page.evaluate('Module.webTouchMask') == mask

def center(page, selector):
    b = page.locator(selector).bounding_box()
    assert b, selector
    return {'x': b['x'] + b['width']/2, 'y': b['y'] + b['height']/2}

def setup(browser, mobile, query=''):
    context = browser.new_context(viewport={'width':390,'height':844} if mobile else {'width':1100,'height':780},
                                  device_scale_factor=3 if mobile else 1.25,
                                  is_mobile=mobile, has_touch=mobile)
    page = context.new_page()
    errors = []
    page.on('pageerror', lambda err: errors.append(str(err)))
    # Inject only a mock loader and query string; no HTTP server or actual ROM.
    # The page's own initialization and all touch handlers still execute.
    mock = """<script>
    const testQuery = %s;
    const NativeParams = window.URLSearchParams;
    window.URLSearchParams = class extends NativeParams {
      constructor(init) { super(init === location.search ? testQuery : init); }
    };
    const append = Node.prototype.appendChild;
    Node.prototype.appendChild = function(node) {
      if (node instanceof HTMLScriptElement && node.getAttribute('src') === 'bluemsx.js') {
        node.removeAttribute('src');
        node.textContent = 'window.Module.onRuntimeInitialized();';
      }
      return append.call(this,node);
    };
    </script>""" % json.dumps(query)
    page.set_content(html.replace('<head>', '<head>' + mock, 1))
    assert not page.locator('#touchDpad').is_visible(), 'must stay hidden before boot'
    page.locator('#startButton').click()
    page.wait_for_function('window.Module && Module.webTouchMask === 0')
    return context, page, errors

def geometry(page, landscape=False, touch=True):
    r = page.evaluate('''() => {const box = id => {const e = document.getElementById(id); const b=e.getBoundingClientRect(); return {x:b.x,y:b.y,w:b.width,h:b.height,right:b.right,bottom:b.bottom,cw:e.clientWidth,ch:e.clientHeight};}; const c=document.getElementById('canvas'); return {stage:box('stage'),screen:box('screen'),canvas:box('canvas'),dpad:box('touchDpad'),actions:box('touchActions'),dpr:devicePixelRatio,render:getComputedStyle(c).imageRendering,backing:[c.width,c.height],css:[parseFloat(c.style.width),parseFloat(c.style.height)]};}''')
    c,s,d,a = r['canvas'],r['screen'],r['dpad'],r['actions']
    assert c['w']>0 and c['h']>0 and c['w']<=s['w']+1 and c['h']<=s['h']+1, r
    assert abs(c['w']/c['h']-r['backing'][0]/r['backing'][1]) < .03, r
    assert r['render']=='pixelated',r
    for dimension in r['css']:
        assert abs(dimension*r['dpr']-round(dimension*r['dpr']))<.005, r
    if touch and landscape:
        assert d['right']<=s['x']+.1 and s['right']<=a['x']+.1, r
    elif touch:
        assert s['bottom']<=d['y']+.1 and s['bottom']<=a['y']+.1, r
    else:
        assert abs(s['w']-r['stage']['w'])<1 and abs(s['h']-r['stage']['h'])<1,r
    return r

def dispatch(page, target, event, pid, xy=None):
    # Deterministic lifecycle test: synthetic pointer IDs exercise the same
    # handlers, including the fallback when pointer capture is unavailable.
    page.evaluate('''([target,type,id,p])=>document.querySelector(target).dispatchEvent(new PointerEvent(type,{bubbles:true,cancelable:true,pointerId:id,pointerType:'touch',button:0,buttons:type==='pointerup'||type==='pointercancel'?0:1,clientX:p.x,clientY:p.y}))''',
                  [target,event,pid,xy or {'x':0,'y':0}])

with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=args.browser,headless=True,args=['--no-sandbox'])
    context,page,errors = setup(browser,True)
    page.locator('#touchDpad').wait_for(state='visible')
    geometry(page)
    print('PASS mobile automatic enable, portrait fit, DPR, pixelated')
    # Real multi-touch via Chromium DevTools Protocol, no synthetic key events.
    cdp=context.new_cdp_session(page)
    up_right=center(page,'#touchDpad [data-touch-mask="9"]')
    a=center(page,'#touchA'); b=center(page,'#touchB')
    def real(kind, points):
        cdp.send('Input.dispatchTouchEvent',{'type':kind,'touchPoints':[dict(xy,id=i) for i,xy in points]})
    real('touchStart',[(1,up_right),(2,a),(3,b)])
    check(page,57)
    assert page.locator('#touchA').evaluate("e=>e.classList.contains('is-pressed')")
    assert page.locator('#touchB').evaluate("e=>e.classList.contains('is-pressed')")
    real('touchEnd',[]); check(page,0)
    print('PASS real three-finger diagonal+A+B and release')
    # Per-pointer release, slide, same-button reference semantics.
    dispatch(page,'#touchDpad','pointerdown',101,up_right)
    dispatch(page,'#touchA','pointerdown',102,a)
    dispatch(page,'#touchB','pointerdown',103,b); check(page,57)
    dispatch(page,'#touchA','pointerup',102,a); check(page,41)
    dispatch(page,'#touchB','pointerdown',104,b); check(page,41)
    dispatch(page,'#touchB','pointerup',103,b); check(page,41)
    left=center(page,'#touchDpad [data-touch-mask="4"]')
    dispatch(page,'#touchDpad','pointermove',101,left); check(page,36)
    dispatch(page,'#screen','pointermove',101,{'x':0,'y':0}); check(page,32)
    dispatch(page,'#touchDpad','pointermove',101,up_right); check(page,41)
    dispatch(page,'#touchDpad','pointercancel',101); check(page,32)
    dispatch(page,'#touchB','pointerup',104); check(page,0)
    print('PASS partial release, shared button ownership, slide/outside/reentry, cancel')
    # Real touch movement while captured; release one finger via synthetic
    # pointer lifecycle was tested above (CDP touchEnd clears all points).
    real('touchStart',[(5,up_right)])
    check(page,9)
    real('touchMove',[(5,left)]); check(page,4)
    real('touchMove',[(5,{'x':10,'y':10})]); check(page,0)
    real('touchEnd',[]); check(page,0)
    print('PASS real pointer capture and drag outside')
    for ev,target in [('blur','window'),('pagehide','window'),('orientationchange','window'),('fullscreenchange','document')]:
        dispatch(page,'#touchA','pointerdown',201,a); check(page,16)
        page.evaluate(f'{target}.dispatchEvent(new Event("{ev}"))'); check(page,0)
    dispatch(page,'#touchA','pointerdown',201,a); check(page,16)
    page.evaluate('''() => {Object.defineProperty(document,'hidden',{configurable:true,value:true}); document.dispatchEvent(new Event('visibilitychange')); delete document.hidden;}'''); check(page,0)
    print('PASS blur, pagehide, orientationchange, fullscreenchange, hidden')
    dispatch(page,'#touchA','pointerdown',202,a); check(page,16)
    page.set_viewport_size({'width':844,'height':390}); check(page,0)
    page.wait_for_function("matchMedia('(orientation:landscape)').matches")
    page.wait_for_timeout(150)
    geometry(page,landscape=True)
    a2=center(page,'#touchA'); dispatch(page,'#touchA','pointerdown',203,a2); check(page,16)
    dispatch(page,'#touchA','pointerup',203,a2); check(page,0)
    page.evaluate("document.getElementById('canvas').width=272; document.getElementById('canvas').height=240")
    page.wait_for_timeout(100); assert geometry(page,landscape=True)['backing']==[272,240]
    page.set_viewport_size({'width':390,'height':844}); page.wait_for_timeout(150); geometry(page)
    print('PASS landscape, portrait return, backing-store resize')
    assert not errors,errors
    context.close()
    for mobile,query,visible in [(False,'',False),(False,'?touch=1',True),(True,'?touch=0',False)]:
        ctx,p,err=setup(browser,mobile,query)
        p.wait_for_timeout(100)
        assert p.locator('#touchDpad').is_visible()==visible
        geometry(p,landscape=not mobile,touch=visible)
        if not mobile and not visible:
            assert p.evaluate("document.activeElement.id")=='canvas'
            p.keyboard.down('ArrowLeft'); check(p,0); p.keyboard.up('ArrowLeft')
        assert not err,err
        ctx.close()
    print('PASS PC defaults, forced touch=1, disabled touch=0, PC focus')
    browser.close()
