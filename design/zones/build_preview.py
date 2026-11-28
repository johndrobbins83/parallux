import base64, json, re
def b64(p): return base64.b64encode(open(p,'rb').read()).decode()
tpl = open('zones-preview.html').read()
chars = {n: b64(f'char_{n}_x1.png') for n in ('underground','underwater','land','sky','sky2','space','heaven')}
tiles = {n: b64(f'zone_{n}_x1.png') for n in
         ('heaven','space','sky','land','underground','underwater')}
tpl = re.sub(r'const CH = \{.*?\};', 'const CH = ' + json.dumps(chars) + ';', tpl, flags=re.S)
tpl = re.sub(r'const T = \{.*?\};', 'const T = ' + json.dumps(tiles) + ';', tpl, flags=re.S)
tpl = re.sub(r'(id="colEarth" src="data:image/png;base64,)[^"]*', r'\g<1>' + b64('column_earth_x1.png'), tpl)
tpl = re.sub(r'(id="colWater" src="data:image/png;base64,)[^"]*', r'\g<1>' + b64('column_water_x1.png'), tpl)
open('zones-preview.html','w').write(tpl)
print('rebuilt', len(tpl))
