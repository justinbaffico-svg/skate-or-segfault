"""Inlines styles, fonts, scripts and the wasm build into dist/index.html, and copies the installable-app files next to it."""
import base64, pathlib, shutil
root = pathlib.Path(__file__).resolve().parent.parent; web = root / "web"; dist = root / "dist"; dist.mkdir(exist_ok=True)
b64 = lambda p: base64.b64encode(p.read_bytes()).decode()
fonts = "".join(f"@font-face{{font-family:{n};src:url(data:font/woff2;base64,{b64(web/'fonts'/f)}) format('woff2');font-weight:{w};font-display:block}}" for n, f, w in [("Dela", "dela.woff2", "400"), ("Mart", "mm.woff2", "400 800")])
safe = lambda s: s.replace("</script", "<\\/script")
html = (web / "index.html").read_text()
html = html.replace("/*FONTS*/", fonts).replace("/*CSS*/", (web / "style.css").read_text()).replace("/*GAME*/", safe((root / "build/game.js").read_text())).replace("/*APP*/", safe((web / "rules.js").read_text().replace("export ", "") + "\n" + (web / "versus.js").read_text() + "\n" + (web / "app.js").read_text()))
(dist / "index.html").write_text(html)
for f in ("sw.js", "manifest.webmanifest", "icon-192.png", "icon-512.png"):
    if (web / f).exists(): shutil.copy(web / f, dist / f)
