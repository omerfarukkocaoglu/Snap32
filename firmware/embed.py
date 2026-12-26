from pathlib import Path
import gzip
page=Path('app.html').read_text().replace('TASK_TABLE',Path('tasks.json').read_text())
Path('app.js').write_text(page.split('<script>')[1].split('</script>')[0])
Path('index.html').write_text(page)
gz=gzip.compress(page.encode(),compresslevel=9,mtime=0)
Path('MobilKamera/KameraSayfasi.h').write_text('#pragma once\n// Gömülü çevrimdışı sayfa, gzip\nconst unsigned char html[] PROGMEM={\n'+''.join(','.join(map(str,gz[i:i+40]))+',\n' for i in range(0,len(gz),40))+'};\n')
print('UI',len(page),'compressed',len(gz))
demo=Path('demo.js')
if demo.exists():
 Path('demo.html').write_text(page.replace('/*DEMO*/',demo.read_text()).replace('<title>Snap32','<title>Önizleme · MobilKamera'))
