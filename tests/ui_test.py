"""UI-тесты на Playwright: ui.html + подставной бэкенд. Запуск: python tests/ui_test.py"""
import pathlib, sys
from playwright.sync_api import sync_playwright

UI = "file://" + str(pathlib.Path(__file__).resolve().parent.parent / "ui.html")
MOCK = """window.__calls=[];let ws={state:'idle',got:0,total:100},inst=[];const G=[["Portal 2",620,12],["Counter-Strike 2",730,33],["ELDEN RING",1245620,50]];
window.api=async s=>{window.__calls.push(s);const a=s.split('|')[0];
if(a==='status')return{wine:"/x/wine",prefix:true,steam:true,winetricks:true};
if(a==='library')return G.map(g=>({name:g[0],id:g[1],size:g[2]*1073741824,src:"wine"}));
if(a==='img')return s.includes('620_icon')?"data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7":"";
if(a==='wine_list')return[{i:0,kind:'staging',ver:'11.99',id:'11_99_staging',mb:250},{i:1,kind:'devel',ver:'11.98',id:'11_98_devel',mb:249}];
if(a==='wine_installed')return{items:inst,selected:inst.length?inst[0].id:''};
if(a==='wine_status'){if(ws.state==='downloading'){ws.got+=50;if(ws.got>=ws.total){ws.state='done';inst=[{id:'11_99_staging',label:'Staging 11.99'}]}}return{state:ws.state,msg:'',got:ws.got,total:ws.total,wine:'/x/Wine Staging.app/Contents/Resources/wine/bin/wine',rosetta:true}}
if(a==='wine_install'){ws={state:'downloading',got:0,total:100};return'ok'}
if(a==='wine_remove'){inst=[];return'ok'}
if(a==='wine_use')return'ok';
if(a==='log')return"";return"ok"}"""
fails = []

def check(name, cond):
    print(("PASS " if cond else "FAIL ") + name)
    if not cond: fails.append(name)

with sync_playwright() as p:
    b = p.chromium.launch()
    def open_page(w=1100, h=700, sel="#sl .sr"):
        pg = b.new_page(viewport={"width": w, "height": h}); errs = []
        pg.on("pageerror", lambda e: errs.append(str(e)))
        pg.route("https://**", lambda r: r.abort())  # без сети: проверяем и запасной вариант без картинок
        pg.add_init_script(MOCK); pg.goto(UI); pg.wait_for_selector(sel); return pg, errs
    calls = lambda pg: pg.evaluate("window.__calls")

    pg, errs = open_page()
    pg.wait_for_selector(".hero h1")
    check("в сайдбаре 3 игры", pg.locator("#sl .sr").count() == 3)
    check("первая игра по алфавиту открыта сама", pg.inner_text(".hero h1") == "Counter-Strike 2")
    check("сетки обложек нет", pg.locator(".tile").count() == 0)
    pg.fill("#sq", "elden"); check("поиск фильтрует", pg.locator("#sl .sr").count() == 1)
    pg.fill("#sq", ""); pg.click("#sl .sr:has-text('Portal 2')"); pg.wait_for_selector(".hero h1:text('Portal 2')")
    check("клик по игре открывает её страницу", pg.inner_text(".hero h1") == "Portal 2")
    pg.click(".play"); pg.wait_for_timeout(200)
    check("Играть шлёт play|620|msync", "play|620|msync" in calls(pg))
    check("после запуска открывается журнал", pg.is_visible("#log"))
    check("на кнопке написано «Играть»", pg.inner_text(".play").strip() == "Играть")
    src = pg.get_attribute("#sl .sr:has-text('Portal 2') img", "src") or ""
    check("иконка берётся из кэша WineDeck (data URL)", src.startswith("data:"))
    pg.click(".rb[data-v=lib]"); pg.wait_for_selector("#sq")
    pg.fill("#sq", "p"); pg.fill("#sq", ""); pg.wait_for_timeout(300)
    check("кэш в памяти: бэкенд спрошен про иконку 1 раз", len([x for x in calls(pg) if x.startswith("img|620_icon|")]) == 1)
    check("нет JS-ошибок (десктоп)", not errs)

    pg, errs = open_page(); pg.wait_for_selector(".hero h1")
    pg.click("[data-f=hud]"); pg.click(".play"); pg.wait_for_timeout(200)
    check("флаги FPS передаются", any(c.startswith("play|") and c.endswith("|msync,hud") for c in calls(pg)))

    pg, errs = open_page(); pg.click(".rb[data-v=tools]")
    pg.click(".tool[data-a=init]"); pg.click(".rb[data-v=tools]"); pg.click(".tool[data-a='tricks:dx']"); pg.wait_for_timeout(200)
    c = calls(pg)
    check("плитка «Окружение» шлёт init", any(x.startswith("init|") for x in c))
    check("плитка DirectX шлёт tricks|dx", any(x.startswith("tricks|dx|") for x in c))

    pg, errs = open_page(); pg.wait_for_selector(".hero h1"); pg.click("#st")
    pg.wait_for_selector("#wn [data-i]")
    check("кнопка статуса открывает раздел Wine", pg.is_visible("#wine"))
    check("в разделе Wine видны 2 доступные версии", pg.locator("#wn [data-i]").count() == 2)
    check("текущий Wine показан по имени .app", "Wine Staging" in pg.inner_text(".wh"))
    pg.click("#wn [data-i='0']"); pg.wait_for_selector("#wn .pbar")
    check("после нажатия показывается прогресс", pg.is_visible("#wn .pbar"))
    pg.wait_for_selector("#wn [data-r='11_99_staging']", timeout=8000)
    check("версия появилась в списке установленных", pg.locator("#wn [data-r='11_99_staging']").count() == 1)
    check("установленная версия не предлагается повторно", pg.locator("#wn [data-i='0']").count() == 0)
    pg.click("#wn [data-r='11_99_staging']"); pg.wait_for_timeout(300)
    c = calls(pg)
    check("установка шлёт wine_install|0", any(x.startswith("wine_install|0|") for x in c))
    check("удаление шлёт wine_remove", any(x.startswith("wine_remove|11_99_staging|") for x in c))
    check("нет JS-ошибок (Wine)", not errs)

    pg, errs = open_page(); pg.click(".rb[data-v=tools]"); pg.click(".tool[data-a=wineview]")
    check("плитка Wine в инструментах открывает раздел", pg.is_visible("#wine"))

    pg, errs = open_page(390, 780, "#games .sr")
    check("на телефоне сайдбар скрыт", not pg.is_visible("aside"))
    check("на телефоне список игр в основной области", pg.locator("#games .sr").count() == 3)
    pg.click("#games .sr:has-text('ELDEN RING')"); pg.wait_for_selector(".hero h1")
    check("на телефоне игра открывается", pg.inner_text(".hero h1") == "ELDEN RING")
    check("нет JS-ошибок (телефон)", not errs)
    b.close()

print("\nПровалено:", len(fails)); sys.exit(1 if fails else 0)
