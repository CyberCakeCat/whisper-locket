import json, subprocess, sys, pathlib
from playwright.sync_api import sync_playwright

OUT = pathlib.Path('./png'); OUT.mkdir(exist_ok=True)
HTML = pathlib.Path('./html'); HTML.mkdir(exist_ok=True)

jobs = json.loads(sys.argv[1])  # [[outname, component, props, wait_ms], ...]
with sync_playwright() as p:
    b = p.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--allow-file-access-from-files'])
    pg = b.new_page(device_scale_factor=2)
    for out, comp, props, wait in jobs:
        html = subprocess.run(['node', 'dc_render.js', comp, json.dumps(props)], capture_output=True, text=True, check=True).stdout
        f = HTML / f'{out}.html'; f.write_text(html)
        pg.goto(f.as_uri())
        pg.wait_for_timeout(wait)
        pg.locator('#root').screenshot(path=str(OUT / f'{out}.png'), omit_background=True)
        print('ok', out)
    b.close()
