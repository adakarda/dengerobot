# PlatformIO on-derleme betigi: tools/kontrol_paneli.html -> src/panel_html.h (robot sayfayi 192.168.4.1'de sunar).
# Panel tek yerde duzenlenir; bu dosya her derlemede yeniden uretilir.
from pathlib import Path

Import("env")  # noqa: F821

kok = Path(env["PROJECT_DIR"])  # noqa: F821
html = (kok / "../../tools/kontrol_paneli.html").resolve().read_text(encoding="utf-8")
hedef = kok / "src" / "panel_html.h"
icerik = (
    "// OTOMATIK URETILDI (panel_gomu.py). Elle duzenlemeyin: tools/kontrol_paneli.html'i duzenleyin.\n"
    "#pragma once\n"
    f'static const char PANEL_HTML[] PROGMEM = R"PANEL({html})PANEL";\n'
)
if not hedef.exists() or hedef.read_text(encoding="utf-8") != icerik:
    hedef.write_text(icerik, encoding="utf-8")
