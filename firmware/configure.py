from pathlib import Path
import secrets
path = Path(__file__).resolve().parent/'MobilKamera'/'Secrets.h'
with path.open('x') as f:
    for key in ('AP_PASSWORD','OTA_PASSWORD'):
        f.write(f'constexpr char {key}[]="{secrets.token_urlsafe(15)}";\n')
print('Private credentials saved to',path)
