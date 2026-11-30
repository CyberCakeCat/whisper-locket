# Renders the "Brass sky" pictures from the canvas components to PNG with Chrome,
# so the pendant shows exactly what the mock-ups show.
import re, json, sys, os
from playwright.sync_api import sync_playwright

PROJ = 'design/components'   # the .dc.html drawings (see design/ in this repo)
OUT = 'png'
os.makedirs(OUT, exist_ok=True)

def comp(name):
    s = open(f'{PROJ}/{name}.dc.html').read()
    tpl = s.split('</helmet>', 1)[1].split('</x-dc>', 1)[0]
    tpl = re.sub(r'<sc-for.*?</sc-for>', '', tpl, flags=re.S)
    code = s.split('data-dc-script', 1)[1]
    code = code.split('>', 1)[1].rsplit('</script>', 1)[0]
    return tpl, code

GOLD = '<linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#FFF4C8"></stop><stop offset="0.38" stop-color="#E9C66A"></stop><stop offset="0.68" stop-color="#B0812C"></stop><stop offset="1" stop-color="#F3D98A"></stop></linearGradient>'
FOUR = 'M0 -20C1.6 -6 3 -3 13 0C3 3 1.6 6 0 20C-1.6 6 -3 3 -13 0C-3 -3 -1.6 -6 0 -20Z'
def eight():
    import math
    d = ''
    for k in range(16):
        a = k * math.pi / 8 - math.pi / 2
        r = 6 if k % 2 else (20 if k % 4 == 0 else 13)
        d += ('L' if k else 'M') + f'{r*math.cos(a):.1f} {r*math.sin(a):.1f}'
    return d + 'Z'

def star_svg(px, d):
    return (f'<svg width="{px}" height="{px}" viewBox="-20 -20 40 40" style="display:block;overflow:visible;'
            f'filter:drop-shadow(0 1px 0.8px rgba(20,30,24,0.6))"><defs>{GOLD}</defs>'
            f'<path d="{d}" fill="url(#g)" stroke="#6E4E14" stroke-width="0.7" stroke-linejoin="round"></path></svg>')

def sym_svg(kind, px):
    import math
    if kind == 'sun':
        r = 9; d = f'M{-r*0.55:.1f} 0a{r*0.55:.1f} {r*0.55:.1f} 0 1 0 {r*1.1:.1f} 0a{r*0.55:.1f} {r*0.55:.1f} 0 1 0 {-r*1.1:.1f} 0'
        for k in range(8):
            a = k * math.pi / 4; c, s = math.cos(a), math.sin(a)
            P = lambda u, v: f'{u*c - v*s:.1f} {u*s + v*c:.1f}'
            d += 'M' + P(r*0.62, r*0.18) + 'L' + P(r*1.05, 0) + 'L' + P(r*0.62, -r*0.18) + 'Z'
        vb = '-10 -10 20 20'
    else:
        d = 'M0 -7.5A7.5 7.5 0 1 0 0 7.5A10.1 10.1 0 0 1 0 -7.5Z'; vb = '-8 -8 16 16'
    return (f'<svg width="{px}" height="{px}" viewBox="{vb}" style="display:block;overflow:visible;'
            f'filter:drop-shadow(0 1px 0.8px rgba(20,30,24,0.6))"><defs>{GOLD}</defs>'
            f'<path d="{d}" fill="url(#g)" stroke="#6E4E14" stroke-width="0.6" stroke-linejoin="round"></path></svg>')

CARD = ('<svg width="78" height="96" viewBox="0 0 52 64" style="display:block;filter:drop-shadow(0 2px 1.5px rgba(20,30,24,0.6))">'
        '<path d="M12 3H36V9L41 14V24L39 26V61H5V3Z" fill="none" stroke="#F3D57E" stroke-width="2.4" stroke-linejoin="round" stroke-dasharray="5 4"></path>'
        '<path d="M14 8V16M20 8V16M26 8V16M32 8V16" stroke="#F3D57E" stroke-width="2.2" stroke-linecap="round"></path></svg>')
STREAK = '<div style="width:80px;height:3px;border-radius:2px;background:linear-gradient(90deg,#FFF6D2 0%,rgba(255,246,210,0) 100%)"></div>'

BLINK = '.blink{transform-box:fill-box;transform-origin:center;transform:scaleY(0.08)}'
# name, component or raw html, props, extra css, kind
ASSETS = [
    ('bg_sage', 'Sky', {'tone': 'sage', 'count': 0}, '', 'bg'),
    ('bg_burg', 'Sky', {'tone': 'burgundy', 'count': 0}, '', 'bg'),
    ('sun_calm', 'Sun', {'size': 104, 'mood': 'calm', 'level': 0.3}, '', 'a'),
    ('sun_calm_blink', 'Sun', {'size': 104, 'mood': 'calm', 'level': 0.3}, BLINK, 'a'),
    ('sun_happy', 'Sun', {'size': 112, 'mood': 'happy', 'level': 0.45}, '', 'a'),
    ('moon_calm', 'Moon', {'size': 116, 'mood': 'calm'}, '', 'a'),
    ('moon_calm_blink', 'Moon', {'size': 116, 'mood': 'calm'}, BLINK, 'a'),
    ('moon_sleepy', 'Moon', {'size': 160, 'mood': 'sleepy'}, '', 'a'),
    ('hare_body', 'Hare', {'size': 160, 'level': 0.5}, 'svg > g[transform]{display:none}', 'a'),
    ('hare_ears0', 'Hare', {'size': 160, 'level': 0.0}, 'svg > *:not(defs):not(g[transform]){display:none}', 'a'),
    ('hare_ears1', 'Hare', {'size': 160, 'level': 0.5}, 'svg > *:not(defs):not(g[transform]){display:none}', 'a'),
    ('hare_ears2', 'Hare', {'size': 160, 'level': 1.0}, 'svg > *:not(defs):not(g[transform]){display:none}', 'a'),
    ('fox', 'Fox', {'width': 204}, '', 'a'),
    ('swallow_a', 'Swallow', {'width': 196}, '.wingU{transform-box:fill-box;transform-origin:100% 100%;transform:scaleY(1)}.wingD{transform-box:fill-box;transform-origin:100% 0;transform:scaleY(0.55)}', 'a'),
    ('swallow_b', 'Swallow', {'width': 196}, '.wingU{transform-box:fill-box;transform-origin:100% 100%;transform:scaleY(0.42)}.wingD{transform-box:fill-box;transform-origin:100% 0;transform:scaleY(1.05)}', 'a'),
    ('horse_a', 'Horse', {'width': 92}, '.legA{transform-box:fill-box;transform-origin:50% 0;transform:rotate(14deg)}.legB{transform-box:fill-box;transform-origin:50% 0;transform:rotate(-14deg)}', 'a'),
    ('horse_b', 'Horse', {'width': 92}, '.legA{transform-box:fill-box;transform-origin:50% 0;transform:rotate(-14deg)}.legB{transform-box:fill-box;transform-origin:50% 0;transform:rotate(14deg)}', 'a'),
    ('star4_s', star_svg(14, FOUR), None, '', 'a'),
    ('star4_m', star_svg(20, FOUR), None, '', 'a'),
    ('star4_l', star_svg(28, FOUR), None, '', 'a'),
    ('star8_m', star_svg(22, eight()), None, '', 'a'),
    ('star8_l', star_svg(30, eight()), None, '', 'a'),
    ('sym_sun', sym_svg('sun', 20), None, '', 'a'),
    ('sym_moon', sym_svg('moon', 16), None, '', 'a'),
    ('card', CARD, None, '', 'a'),
    ('streak', STREAK, None, '', 'a'),
]

HARNESS = r'''
<script>
class DCLogic { constructor(p){ this.props = p || {}; this.state = {}; } setState(){} }
function fill(tpl, vals){
  return tpl.replace(/\{\{\s*([^}]+?)\s*\}\}/g, function(m, p){
    p = p.trim();
    if (p === 'true' || p === 'false' || /^-?\d/.test(p)) return p;
    var v = p.split('.').reduce(function(o,k){ return o == null ? o : o[k]; }, vals);
    return v == null ? '' : String(v);
  });
}
</script>'''

def page(asset):
    name, src, props, css, kind = asset
    if props is None:
        body = f'<div id="a" style="display:inline-block;padding:6px">{src}</div>'
        return f'<html><head><style>body{{margin:0;background:transparent}}{css}</style></head><body>{body}</body></html>'
    tpl, code = comp(src)
    code = code.replace('class Component extends DCLogic', 'var C = class extends DCLogic')
    return (f'<html><head><style>body{{margin:0;background:transparent}}{css}</style>{HARNESS}</head><body>'
            f'<div id="a" style="display:inline-block;padding:6px"></div><script>{code}\n'
            f'var c = new C({json.dumps(props)}); if (c.constructor && c.state === undefined) c.state = {{}};\n'
            f'document.getElementById("a").innerHTML = fill({json.dumps(tpl)}, c.renderVals());</script></body></html>')

with sync_playwright() as p:
    b = p.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--no-sandbox'])
    pg = b.new_page(viewport={'width': 600, 'height': 600}, device_scale_factor=1)
    for a in ASSETS:
        pg.set_content(page(a))
        pg.wait_for_timeout(150)
        el = pg.query_selector('#a')
        el.screenshot(path=f'{OUT}/{a[0]}.png', omit_background=True)
        print(a[0], el.bounding_box())
    b.close()
