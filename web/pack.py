"""Inlines styles, fonts, scripts and the wasm build into dist/index.html and dist-mobile/index.html, and copies the installable-app files next to each."""
import base64, pathlib, shutil
root = pathlib.Path(__file__).resolve().parent.parent; web = root / "web"; mob = web / "mobile"
b64 = lambda p: base64.b64encode(p.read_bytes()).decode()
fonts = "".join(f"@font-face{{font-family:{n};src:url(data:font/woff2;base64,{b64(web/'fonts'/f)}) format('woff2');font-weight:{w};font-display:block}}" for n, f, w in [("Dela", "dela.woff2", "400"), ("Mart", "mm.woff2", "400 800")])
safe = lambda s: s.replace("</script", "<\\/script")
def pack(dist, page, css, game, js, manifest):
    dist.mkdir(exist_ok=True); app = "\n".join(p.read_text().replace("export ", "") if p.name == "rules.js" else p.read_text() for p in js)
    html = page.read_text().replace("/*FONTS*/", fonts).replace("/*CSS*/", "\n".join(p.read_text() for p in css)).replace("/*GAME*/", safe(game.read_text())).replace("/*APP*/", safe(app))
    (dist / "index.html").write_text(html); shutil.copy(manifest, dist / "manifest.webmanifest")
    for f in ("sw.js", "icon-192.png", "icon-512.png"): shutil.copy(web / f, dist / f)
base = [web / "rules.js", web / "versus.js", web / "app.js"]
pack(root / "dist", web / "index.html", [web / "style.css"], root / "build/game.js", base, web / "manifest.webmanifest")
# The phone version is the same app with web/mobile/ layered on top: its own page, extra styles, and overrides that load last.
pack(root / "dist-mobile", mob / "index.html", [web / "style.css", mob / "mobile.css"], root / "build/game-mobile.js", base + [mob / "jokes.js", mob / "mobile.js"], mob / "manifest.webmanifest")
