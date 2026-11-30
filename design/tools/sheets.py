import pathlib
from playwright.sync_api import sync_playwright

D = pathlib.Path('.')
P = (D / 'png').as_uri()
F = (D / 'package/files').as_uri()
OUT = D / 'sheets'; OUT.mkdir(exist_ok=True)

HEAD = f"""<!doctype html><html><head><meta charset="utf-8"><style>
@font-face{{font-family:'Doto';font-weight:800;src:url('{F}/doto-latin-800-normal.woff2')}}
@font-face{{font-family:'Doto';font-weight:900;src:url('{F}/doto-latin-900-normal.woff2')}}
body{{margin:0;background:#FBF6EA;font-family:'DM Sans',sans-serif;color:#2B2A26}}
.sheet{{padding:44px 48px 40px;display:inline-block}}
h1{{font-family:'Doto';font-weight:900;font-size:40px;margin:0 0 6px;color:#3B1115;letter-spacing:.5px}}
.sub{{font-size:21px;color:#6A6458;margin:0 0 30px}}
.t{{font-weight:700;font-size:23px;margin:14px 0 4px}}
.d{{font-size:19px;line-height:1.35;color:#4A463E}}
.check{{background-color:#2F3B34;background-image:linear-gradient(45deg,#3A4840 25%,transparent 25%),linear-gradient(-45deg,#3A4840 25%,transparent 25%),linear-gradient(45deg,transparent 75%,#3A4840 75%),linear-gradient(-45deg,transparent 75%,#3A4840 75%);background-size:24px 24px;background-position:0 0,0 12px,12px -12px,-12px 0}}
</style></head><body><div class="sheet" id="root">"""

screens = [
    ('idle', 'Waiting, by day', 'A little horse walks around. The sun means daytime.'),
    ('recording', 'Recording', "The hare's ears rise with your voice. Loud words become stars."),
    ('saved', 'Saved', 'The fox leaps to catch the new star.'),
    ('sending', 'Sending', 'A swallow carries the thought away. The rim fills up as it goes.'),
    ('today', 'Your day', 'Orbits around the sun: a star is a thought, a sun is a task, a moon is an idea.'),
    ('night', 'Waiting, at night', 'After dark the sky turns burgundy and the moon comes out.'),
]
cells = ''.join(f"""<div style="width:420px"><img src="{P}/{n}.png" style="width:412px;height:412px;display:block;margin:0 auto">
<div class="t">{t}</div><div class="d">{d}</div></div>""" for n, t, d in screens)
s1 = HEAD + f"""<h1>BRASS SKY: SIX SCREENS</h1><div class="sub">Every state of the pendant has its own scene and its own animal. Round screen, 412 × 412 px.</div>
<div style="display:grid;grid-template-columns:repeat(3,420px);gap:38px 44px">{cells}</div></div></body></html>"""

cast = [
    ('c_fox', 240, 'Fox', 'Saved. Leaps after the new star.'),
    ('c_hare', 170, 'Hare', 'Recording. Ears go up when you talk.'),
    ('c_swallow', 240, 'Swallow', 'Sending. Flies off with the thought.'),
    ('c_horse', 200, 'Horse', 'Waiting. Walks while nothing happens.'),
    ('c_sun', 150, 'Sun', 'Daytime, and a task in your day.'),
    ('c_moon', 150, 'Moon', 'Night time, and an idea in your day.'),
]
cc = ''.join(f"""<div style="width:400px"><div style="height:250px;border-radius:22px;background:{'#3B1115' if n=='c_moon' else '#415A4B'};display:flex;align-items:center;justify-content:center">
<img src="{P}/{n}.png" style="width:{w}px"></div><div class="t">{t}</div><div class="d">{d}</div></div>""" for n, w, t, d in cast)
sw = [('#5F7B68', '#415A4B', 'Day sky'), ('#6B262D', '#3B1115', 'Night sky'), ('#FFF4C8', '#B4852F', 'Brass (a gradient)'), ('#6E4E14', '#6E4E14', 'Brass outline'), ('#F3D57E', '#F3D57E', 'Gold text'), ('#FBF1D6', '#FBF1D6', 'Cream text')]
sws = ''.join(f"""<div style="width:200px"><div style="height:64px;border-radius:12px;background:linear-gradient(135deg,{a},{b});border:1px solid #D8D0BF"></div>
<div class="d" style="margin-top:8px;font-size:17px"><b>{t}</b><br>{a if a==b else a+' → '+b}</div></div>""" for a, b, t in sw)
s2 = HEAD + f"""<h1>THE CAST</h1><div class="sub">Folk brass animals. Every one is a separate drawing, so the code can move it on its own.</div>
<div style="display:grid;grid-template-columns:repeat(3,400px);gap:30px 40px">{cc}</div>
<div class="t" style="margin-top:40px;font-size:25px">Palette: two skies and one metal</div>
<div style="display:flex;gap:22px;margin-top:12px">{sws}</div></div></body></html>"""

def panel(inner, label, desc, check=False, round_=False):
    st = 'border-radius:50%;overflow:hidden;' if round_ else 'border-radius:18px;overflow:hidden;'
    return f"""<div style="width:300px"><div class="{'check' if check else ''}" style="width:300px;height:300px;{st}position:relative;border:1px solid #D8D0BF">{inner}</div>
<div class="t">{label}</div><div class="d">{desc}</div></div>"""
op = lambda c: f'<div style="font-family:Doto;font-weight:900;font-size:64px;color:#B4852F;padding-top:110px">{c}</div>'
s3 = HEAD + f"""<h1>ONE SCREEN, FOUR LAYERS</h1><div class="sub">The "saved" screen, taken apart. The checkered parts are see-through. Only the small layers move.</div>
<div style="display:flex;gap:22px;align-items:flex-start">
{panel(f'<img src="{P}/l_sky.png" style="width:300px;height:300px">', '1. Background', 'One full picture per sky. Stored in 256 colours, about 170 KB.', round_=True)}
{op('+')}
{panel(f'<img src="{P}/l_const.png" style="position:absolute;left:11px;top:11px;width:277px">', '2. Stars', 'Small pictures with see-through edges. One appears for each loud word.', check=True)}
{op('+')}
{panel(f'<img src="{P}/l_fox.png" style="position:absolute;left:52px;top:80px;width:204px">', '3. Fox', 'A sprite. The code moves it a little every 80 ms.', check=True)}
{op('+')}
{panel(f'<img src="{P}/l_text.png" style="width:300px;height:300px">', '4. Words', 'Not a picture. Drawn live with the Doto font.', check=True)}
{op('=')}
{panel(f'<img src="{P}/saved.png" style="width:300px;height:300px">', 'The screen', 'What you see on the pendant.', round_=True)}
</div></div></body></html>"""

R = 412; sq = 291; o = (R - sq) / 2
s4 = HEAD + f"""<h1>DESIGNING FOR A ROUND SCREEN</h1><div class="sub">The display is 412 × 412 px, but only the circle is visible.</div>
<div style="display:flex;gap:44px;align-items:center">
<div style="position:relative;width:{2*R}px;height:{2*R}px">
<img src="{P}/idle.png" style="width:{2*R}px;height:{2*R}px">
<svg width="{2*R}" height="{2*R}" viewBox="0 0 {R} {R}" style="position:absolute;left:0;top:0">
<rect x="0.5" y="0.5" width="{R-1}" height="{R-1}" fill="none" stroke="#C8324A" stroke-width="1.2" stroke-dasharray="5 4"/>
<rect x="{o}" y="{o}" width="{sq}" height="{sq}" fill="rgba(255,255,255,0.10)" stroke="#FFFFFF" stroke-width="1.6" stroke-dasharray="6 4"/>
<circle cx="206" cy="206" r="196" fill="none" stroke="#F3D57E" stroke-width="1.2" stroke-dasharray="2 3"/>
</svg></div>
<div style="width:560px">
<div class="t" style="color:#C8324A">Red square: the full 412 × 412 picture</div><div class="d">The corners are never seen. Leave them plain.</div>
<div class="t">White square: the text zone, about 290 × 290</div><div class="d">Keep words and numbers inside it, or they get cut by the edge.</div>
<div class="t" style="color:#9A7520">Gold ring: the rim</div><div class="d">Decoration can run all the way round. Here it's a bead border and a progress arc.</div>
<div class="t">Sizes that read well</div><div class="d">Clock 72 px. Main line 21 px. Small lines 15 to 19 px. Nothing in my screens is smaller than 15 px: the screen is only 1.46 inches across.</div>
</div></div></div></body></html>"""

with sync_playwright() as p:
    b = p.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--allow-file-access-from-files'])
    pg = b.new_page(device_scale_factor=1, viewport={'width': 2200, 'height': 1600})
    for name, html in [('screens', s1), ('cast', s2), ('layers', s3), ('round', s4)]:
        f = OUT / f'{name}.html'; f.write_text(html)
        pg.goto(f.as_uri()); pg.wait_for_timeout(700)
        pg.locator('#root').screenshot(path=str(OUT / f'{name}.png'))
        print('ok', name)
    b.close()
