"""UI-тесты на Playwright: ui.html + подставной бэкенд. Запуск: python tests/ui_test.py"""
import pathlib, sys
from playwright.sync_api import sync_playwright

UI = "file://" + str(pathlib.Path(__file__).resolve().parent.parent / "ui.html")
MOCK = """window.__calls=[];let ws={state:'idle',got:0,total:100},inst=[];const G=[["Portal 2",620,12],["Counter-Strike 2",730,33],["ELDEN RING",1245620,50]];
window.api=async s=>{window.__calls.push(s);const a=s.split('|')[0];
if(a==='status')return{wine:"/x/wine",prefix:true,steam:true,winetricks:true};
if(a==='library')return G.map(g=>({name:g[0],id:g[1],size:g[2]*1073741824,src:typeof g[1]==='string'?'custom':g[0]==="Counter-Strike 2"?"mac":"wine"}));
if(a==='custom_add'){if(window.__adderr)return{error:'Путь не найден'};G.push(['Cool Game','c1',0]);return{id:'c1'}}
if(a==='custom_drop'){G.push(['Dropped','c2',0]);return{id:'c2'}}
if(a==='custom_remove'){const i=G.findIndex(g=>g[1]===s.split('|')[1]);if(i>=0)G.splice(i,1);return'ok'}
if(a==='custom_pick')return'ok';
if(a==='custom_pick_result')return window.__pick?{path:'/Users/x/Games/pick.exe'}:{pending:true};
if(a==='img')return s.includes('620_icon')?"data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7":"";
if(window.__fail&&a==='steam_install')return{error:'Wine не найден. Открой раздел Wine (бокал в инструментах) и установи нужную версию'};
if(a==='settings_get')return{theme:'wine',accent:'0',typing:'1',sort:'name',src:'all',color:'auto',radius:'m',glow:'1',font:'system'};
if(a==='settings_set')return'ok';
if(window.__live&&a==='wine_status')return{state:'downloading',msg:'',got:41,total:100,wine:'',rosetta:true};
if(window.__waiting&&a==='wine_status')return{state:'waiting',msg:'',got:10,total:100,wine:'/x/Wine Staging.app/Contents/Resources/wine/bin/wine',rosetta:true};
if(a==='wine_cancel'){ws={state:'idle',got:0,total:100};return'ok'}
if(a==='wine_list')return[{i:0,kind:'staging',ver:'11.99',id:'11_99_staging',mb:250},{i:1,kind:'devel',ver:'11.98',id:'11_98_devel',mb:249}];
if(a==='wine_installed')return{items:inst,selected:inst.length?inst[0].id:''};
if(a==='wine_status'){if(ws.state==='downloading'){ws.got+=50;if(ws.got>=ws.total){ws.state='done';inst=[{id:'11_99_staging',label:'Staging 11.99'}]}}return{state:ws.state,msg:'',got:ws.got,total:ws.total,wine:'/x/Wine Staging.app/Contents/Resources/wine/bin/wine',rosetta:true}}
if(a==='wine_install'){ws={state:'downloading',got:0,total:100};return'ok'}
if(a==='wine_remove'){inst=[];return'ok'}
if(a==='wine_use')return'ok';
if(a==='log')return window.__logtext||"";return"ok"}"""
fails = []
def to_set(pg):
    pg.click(".rb[data-v=tools]"); pg.click(".tool[data-a=viewset]"); pg.wait_for_selector("#sn [data-th]")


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

    pg, errs = open_page(); pg.wait_for_selector(".hero h1"); pg.click("#st"); pg.wait_for_selector("#wn [data-i]")
    pg.click("#wn [data-i='0']"); pg.wait_for_selector("#wn [data-c]")
    check("во время установки есть кнопка отмены", pg.is_visible("#wn [data-c]"))
    pg.click("#wn [data-c]"); pg.wait_for_selector("#wn .pbar", state="detached")
    check("отмена шлёт wine_cancel и убирает прогресс", any(x.startswith("wine_cancel|") for x in calls(pg)))
    pg, errs = open_page(); pg.evaluate("window.__waiting=true"); pg.click("#st"); pg.wait_for_selector("#wn .pg")
    check("при потере сети написано «Нет сети»", "Нет сети" in pg.inner_text("#wn .pg"))
    pg, errs = open_page(); pg.evaluate("window.__fail=true"); pg.click(".rb[data-v=tools]"); pg.click(".tool[data-a=steam_install]")
    pg.wait_for_selector("#toast.show")
    check("ошибка «Wine не найден» видна в приложении (не alert)", "Wine не найден" in pg.inner_text("#toast"))
    pg.wait_for_selector("#wn [data-i]")
    check("при отсутствии Wine сразу открывается раздел Wine", pg.is_visible("#wine"))
    check("нет JS-ошибок (нет Wine)", not errs)

    # --- настройки: темы, цвет под игру ---
    pg, errs = open_page(); pg.wait_for_selector(".hero h1"); to_set(pg); pg.wait_for_selector("#sn [data-th]")
    check("плитка «Вид» в инструментах открывает настройки", pg.is_visible("#set"))
    check("в настройках 8 тем", pg.locator("#sn [data-th]").count() == 8)
    pg.click("#sn [data-th=ocean]"); pg.wait_for_timeout(150)
    check("тема Океан: акцент синий", pg.evaluate("getComputedStyle(document.documentElement).getPropertyValue('--ac').trim()") == "#5b9dff")
    pg.click("#sn [data-th=yellow]"); pg.wait_for_timeout(200)
    check("тема переключается на чёрно-жёлтую", pg.evaluate("document.documentElement.dataset.theme") == "yellow")
    check("акцент жёлтой темы #ffd400", pg.evaluate("getComputedStyle(document.documentElement).getPropertyValue('--ac').trim()") == "#ffd400")
    pg.click("#sn [data-th=white]"); pg.wait_for_timeout(200)
    check("у белой темы тёмный текст", pg.evaluate("getComputedStyle(document.body).color") == "rgb(27, 27, 27)")
    check("тема сохраняется через бэкенд", any(x.startswith("settings_set|theme_yellow|") for x in calls(pg)) and any(x.startswith("settings_set|theme_white|") for x in calls(pg)))
    pg.click("#sn [data-tg=accent]"); pg.click(".rb[data-v=lib]"); pg.wait_for_selector(".hero h1")
    check("цвет под игру включён: акцент берётся от игры", pg.evaluate("document.documentElement.style.getPropertyValue('--ac')").startswith("hsl"))
    to_set(pg); pg.click("#sn [data-tg=accent]"); pg.wait_for_timeout(200)
    check("цвет под игру выключен: свой акцент темы", pg.evaluate("document.documentElement.style.getPropertyValue('--ac')") == "")
    pg.click("#sn [data-ac=ffd400]"); pg.wait_for_timeout(150)
    check("свой акцент: жёлтый поверх любой темы", pg.evaluate("document.documentElement.style.getPropertyValue('--ac')") == "#ffd400")
    check("на жёлтом акценте тёмный текст кнопки", pg.evaluate("document.documentElement.style.getPropertyValue('--onac')") == "#111")
    pg.fill("#cc", "#ff5d5d"); pg.wait_for_timeout(150)
    check("палитра «свой цвет» работает", pg.evaluate("document.documentElement.style.getPropertyValue('--ac')") == "#ff5d5d" and any(x.startswith("settings_set|color_ff5d5d|") for x in calls(pg)))
    pg.click("#sn [data-ac=auto]"); pg.wait_for_timeout(150)
    check("«по теме» убирает свой акцент", pg.evaluate("document.documentElement.style.getPropertyValue('--ac')") == "")
    pg.click("#sn [data-rad=l]"); pg.wait_for_timeout(150)
    check("форма «Круглые» меняет масштаб скруглений", pg.evaluate("document.documentElement.style.getPropertyValue('--rs')") == "1.6")
    pg.click("#sn [data-rad=s]"); pg.wait_for_timeout(150)
    check("форма «Острые» делает углы острее", pg.evaluate("document.documentElement.style.getPropertyValue('--rs')") == "0.25")
    pg.click("#sn [data-tg=glow]"); pg.wait_for_timeout(150)
    check("свечение фона выключается", pg.evaluate("document.documentElement.dataset.glow") == "0")
    check("нет JS-ошибок (темы)", not errs)

    # --- фильтр библиотеки ---
    pg, errs = open_page(); pg.wait_for_selector(".hero h1")
    pg.click("aside [data-fk=src][data-fv=mac]"); pg.wait_for_timeout(200)
    check("фильтр Mac: одна игра", pg.locator("#sl .sr").count() == 1 and "Counter-Strike 2" in pg.inner_text("#sl"))
    pg.click("aside [data-fk=src][data-fv=wine]"); pg.wait_for_timeout(200)
    check("фильтр Wine: две игры", pg.locator("#sl .sr").count() == 2)
    pg.click("aside [data-fk=src][data-fv=all]"); pg.click("aside [data-fk=sort][data-fv=size]"); pg.wait_for_timeout(200)
    check("сортировка по размеру: первая самая большая", pg.inner_text("#sl .sr >> nth=0").strip().endswith("ELDEN RING"))
    check("фильтр сохраняется через бэкенд", any(x.startswith("settings_set|src_mac|") for x in calls(pg)) and any(x.startswith("settings_set|sort_size|") for x in calls(pg)))
    check("нет JS-ошибок (фильтр)", not errs)

    # --- терминал: печать по символам, курсор, живая полоса ---
    FULL = 420
    pg, errs = open_page(); pg.click(".rb[data-v=log]"); pg.wait_for_timeout(1000)
    pg.evaluate("window.__logtext = 'строка\\n'.repeat(60)"); pg.wait_for_timeout(1100)
    n = pg.evaluate("document.querySelector('#lt').textContent.length")
    check("текст печатается постепенно (не сразу весь)", 0 < n < FULL)
    check("белый квадрат-курсор виден", pg.is_visible("#pre .cur"))
    pg.wait_for_function("document.querySelector('#lt').textContent.length >= %d" % FULL, timeout=20000)
    check("в итоге напечатан весь текст", pg.evaluate("document.querySelector('#lt').textContent.length") == FULL)
    pg, errs = open_page(); pg.evaluate("window.__live = true"); pg.click(".rb[data-v=log]"); pg.wait_for_timeout(1500)
    lt = pg.inner_text("#lt")
    check("в терминале живая полоса загрузки", "Скачиваю" in lt and "41%" in lt and "█" in lt)
    pg, errs = open_page(); to_set(pg); pg.click("#sn [data-tg=typing]"); pg.click(".rb[data-v=log]"); pg.wait_for_timeout(1000)
    pg.evaluate("window.__logtext = 'строка\\n'.repeat(60)"); pg.wait_for_timeout(1300)
    check("печать выключена в настройках: текст сразу целиком", pg.evaluate("document.querySelector('#lt').textContent.length") == FULL)
    check("нет JS-ошибок (терминал)", not errs)

    pg, errs = open_page(390, 780, "#games .sr")
    check("на телефоне сайдбар скрыт", not pg.is_visible("aside"))
    check("на телефоне список игр в основной области", pg.locator("#games .sr").count() == 3)
    pg.click("#games .sr:has-text('ELDEN RING')"); pg.wait_for_selector(".hero h1")
    check("на телефоне игра открывается", pg.inner_text(".hero h1") == "ELDEN RING")
    check("нет JS-ошибок (телефон)", not errs)
    # ---- свои программы, шрифты ----
    pg, errs = open_page(); pg.wait_for_selector("#fab")
    check("кнопка + видна в библиотеке", pg.is_visible("#fab"))
    box = pg.eval_on_selector("#fab", "e=>{const r=e.getBoundingClientRect();return [innerWidth-r.right,innerHeight-r.bottom]}")
    check("кнопка + в правом нижнем углу", box[0] < 60 and box[1] < 60)
    pg.click("#fab"); check("окно добавления открылось", pg.is_visible("#md"))
    pg.click("#ma"); pg.wait_for_timeout(100)
    check("пустой путь не уходит в бэкенд", not [x for x in calls(pg) if x.startswith("custom_add")])
    pg.fill("#mp", "C:\\Games\\cool.exe"); pg.fill("#mn", "Cool Game"); pg.click("#ma"); pg.wait_for_selector(".hero h1:text('Cool Game')")
    ca = [x for x in calls(pg) if x.startswith("custom_add")]
    hx = lambda t: t.encode().hex()
    check("путь и имя уходят в hex", ca and ca[0].startswith("custom_add|" + hx("C:\\Games\\cool.exe") + "_" + hx("Cool Game") + "|"))
    check("окно закрылось после добавления", not pg.is_visible("#md"))
    check("игра со строковым id открылась", pg.inner_text(".hero h1") == "Cool Game")
    check("у своей игры нет картинок Steam", pg.locator(".hero img").count() == 0 and pg.locator("#sl .sr:has-text('Cool Game') img").count() == 0)
    pg.click(".play"); pg.wait_for_timeout(200)
    check("Играть шлёт play|c1", any(x.startswith("play|c1|") for x in calls(pg)))
    pg.click(".rb[data-v=lib]"); pg.wait_for_selector("#sl .sr:has-text('Cool Game')")
    pg.click("#sl .sr:has-text('Cool Game')"); pg.wait_for_selector("#del")
    pg.click("#del"); check("первое нажатие удаления только просит подтвердить", not [x for x in calls(pg) if x.startswith("custom_remove")])
    pg.click("#del"); pg.wait_for_timeout(300)
    check("второе нажатие удаляет запись", any(x.startswith("custom_remove|c1|") for x in calls(pg)))
    check("после удаления в списке 3 игры", pg.locator("#sl .sr").count() == 3)
    pg.click("#sl .sr:has-text('Portal 2')"); pg.wait_for_selector(".hero h1:text('Portal 2')")
    check("у Steam-игры нет кнопки удаления", pg.locator("#del").count() == 0)
    pg.click("#fab"); pg.evaluate("window.__adderr = true"); pg.fill("#mp", "/nope"); pg.click("#ma"); pg.wait_for_timeout(200)
    check("ошибка бэкенда показана, окно осталось", pg.is_visible("#md") and "Путь не найден" in pg.inner_text("#toast"))
    pg.evaluate("window.__adderr = false; window.__pick = true"); pg.click("#pf"); pg.wait_for_timeout(1300)
    check("выбор файла: custom_pick и добавление выбранного пути", any(x.startswith("custom_pick|file|") for x in calls(pg)) and any(x.startswith("custom_add|" + hx("/Users/x/Games/pick.exe")) for x in calls(pg)))
    check("фильтр «Свои» есть", pg.locator("[data-fk=src][data-fv=custom]").count() >= 1)
    pg.click("aside [data-fk=src][data-fv=custom]"); pg.wait_for_timeout(200)
    check("фильтр «Свои» показывает только свои", pg.locator("#sl .sr").count() == 1)
    pg.evaluate("window.__calls.length = 0")
    pg.evaluate("""()=>{const dt=new DataTransfer();dt.items.add(new File(['abc'],'a.exe'));window.dispatchEvent(new DragEvent('dragenter',{dataTransfer:dt,bubbles:true,cancelable:true}));window.__dz=document.querySelector('#dz').classList.contains('on');window.dispatchEvent(new DragEvent('drop',{dataTransfer:dt,bubbles:true,cancelable:true}))}""")
    pg.wait_for_timeout(500)
    check("при перетаскивании показывается подсказка", pg.evaluate("window.__dz") is True and not pg.is_visible("#dz"))
    check("дроп .exe шлёт custom_drop|hex(имя)_размер_0", any(x.startswith("custom_drop|" + hx("a.exe") + "_3_0|") for x in calls(pg)))
    pg.evaluate("window.__calls.length = 0")
    pg.evaluate("""()=>{const dt=new DataTransfer();dt.items.add(new File(['abc'],'notes.txt'));window.dispatchEvent(new DragEvent('drop',{dataTransfer:dt,bubbles:true,cancelable:true}))}""")
    pg.wait_for_timeout(300)
    check("дроп .txt отклонён без запроса", not [x for x in calls(pg) if x.startswith("custom_drop")] and ".exe" in pg.inner_text("#toast"))
    check("нет JS-ошибок (свои программы)", not errs)

    pg, errs = open_page(); to_set(pg)
    check("в настройках есть выбор шрифта (20+)", pg.locator("#sn [data-fo]").count() >= 20)
    pg.click("#sn [data-fo=inter]"); pg.wait_for_timeout(200)
    check("шрифт сохраняется", any(x.startswith("settings_set|font_inter|") for x in calls(pg)))
    check("шрифт применяется ко всему приложению", "Inter" in pg.evaluate("getComputedStyle(document.body).fontFamily"))
    pg.click("#sn [data-fo=mono]"); check("моно-шрифт попадает и в терминал", "mono" in pg.evaluate("getComputedStyle(document.querySelector('#pre')).fontFamily").lower() or "SF Mono" in pg.evaluate("getComputedStyle(document.querySelector('#pre')).fontFamily"))
    check("карточка шрифта показана самим шрифтом", "Press Start" in pg.get_attribute("#sn [data-fo=pressstart]", "style"))
    check("нет JS-ошибок (шрифты)", not errs)
    b.close()

print("\nПровалено:", len(fails)); sys.exit(1 if fails else 0)
