#include "webview/webview.h"
#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <ctime>
#include <sys/types.h>
#include <unistd.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <regex>
#include <set>
#include <vector>
#include <sstream>
namespace fs = std::filesystem;

static std::string HOME = getenv("WINEDECK_HOME") ? getenv("WINEDECK_HOME") : (getenv("HOME") ? getenv("HOME") : "");
static const std::string ROOT = HOME + "/WineDeck", PFX = ROOT + "/prefix", LOG = ROOT + "/log.txt";
static const std::string STEAMDIR = PFX + "/drive_c/Program Files (x86)/Steam";
static const std::string WINEDIR = ROOT + "/wine";  // Wine, установленный из WineDeck
static const std::string WINE_API = getenv("WINEDECK_WINE_API") ? getenv("WINEDECK_WINE_API") : "https://api.github.com/repos/Gcenx/macOS_Wine_builds/releases?per_page=6";
static const std::string WINE_URL_PREFIX = getenv("WINEDECK_WINE_URL_PREFIX") ? getenv("WINEDECK_WINE_URL_PREFIX") : "https://github.com/Gcenx/macOS_Wine_builds/releases/download/";

static std::string esc(const std::string& s) {
  std::string o;
  for (unsigned char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else if (c == '\r' || c == '\t') o += ' ';
    else if (c < 32) {}
    else o += c;
  }
  return o;
}
static const std::string CACHE = ROOT + "/cache";
static std::string b64(const std::string& in) {
  static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string o; int val = 0, valb = -6;
  for (unsigned char ch : in) { val = (val << 8) + ch; valb += 8; while (valb >= 0) { o.push_back(T[(val >> valb) & 0x3F]); valb -= 6; } }
  if (valb > -6) o.push_back(T[((val << 8) >> (valb + 8)) & 0x3F]);
  while (o.size() % 4) o.push_back('=');
  return o;
}
static std::string str(const std::string& s) { return "\"" + esc(s) + "\""; }

static std::string readFile(const std::string& p) {  // первая строка файла
  std::ifstream f(p); std::string s; std::getline(f, s); return s;
}
static std::string wineBinIn(const fs::path& dir) {  // Wine*.app внутри папки -> путь к бинарнику wine
  std::error_code ec;
  fs::directory_iterator it(dir, ec), end;
  for (; !ec && it != end; it.increment(ec)) {
    auto n = it->path().filename().string();
    if (n.size() > 4 && n.compare(n.size() - 4, 4, ".app") == 0)
      for (auto b : {"wine", "wine64"}) {
        fs::path p = it->path() / "Contents/Resources/wine/bin" / b;
        if (fs::exists(p, ec) && access(p.c_str(), X_OK) == 0) return p.string();
      }
  }
  return "";
}
static std::vector<std::string> installedIds() {  // версии Wine, установленные из WineDeck
  std::vector<std::string> v; std::error_code ec;
  fs::directory_iterator it(WINEDIR, ec), end;
  for (; !ec && it != end; it.increment(ec)) {
    auto n = it->path().filename().string();
    if (std::regex_match(n, std::regex("[A-Za-z0-9_]+")) && !wineBinIn(it->path()).empty()) v.push_back(n);
  }
  std::sort(v.rbegin(), v.rend());
  return v;
}
static std::string selectedId() {
  std::string s = readFile(ROOT + "/wine_selected");
  if (std::regex_match(s, std::regex("[A-Za-z0-9_]+")) && !wineBinIn(fs::path(WINEDIR) / s).empty()) return s;
  auto ids = installedIds();
  return ids.empty() ? "" : ids[0];
}
static std::string wineLabel(const std::string& id) {  // "11_23_staging" -> "Staging 11.23"
  auto us = id.rfind('_');
  if (us == std::string::npos) return id;
  std::string kind = id.substr(us + 1), ver = id.substr(0, us);
  std::replace(ver.begin(), ver.end(), '_', '.');
  if (!kind.empty()) kind[0] = (char)toupper(kind[0]);
  return kind + " " + ver;
}
static std::string findWine() {
  std::string p = readFile(ROOT + "/wine_path");  // ручной путь, напр. к GPTK-сборке Wine
  if (!p.empty() && fs::exists(p)) return p;
  std::string id = selectedId();
  if (!id.empty()) return wineBinIn(fs::path(WINEDIR) / id);
  for (auto c : {"/Applications/Wine Stable.app/Contents/Resources/wine/bin/wine",
                 "/Applications/Wine Staging.app/Contents/Resources/wine/bin/wine",
                 "/Applications/Wine Devel.app/Contents/Resources/wine/bin/wine",
                 "/Applications/Wine Stable.app/Contents/Resources/wine/bin/wine64",
                 "/Applications/Wine Crossover.app/Contents/Resources/wine/bin/wine64",
                 "/opt/homebrew/bin/wine", "/usr/local/bin/wine", "/opt/homebrew/bin/wine64", "/usr/local/bin/wine64"})
    if (fs::exists(c)) return c;
  return "";
}

static bool steamExeIn(const std::string& pfx) {  // установлен ли steam.exe в этом префиксе
  std::error_code ec;
  return fs::exists(fs::path(pfx) / "drive_c/Program Files (x86)/Steam/steam.exe", ec);
}

static std::vector<std::string> allPrefixes() {  // основной, ~/.wine, Whisky, CrossOver
  std::vector<std::string> v = {PFX, HOME + "/.wine"};
  std::error_code ec;
  for (auto base : {HOME + "/Library/Containers/com.isaacmarovitz.Whisky/Bottles", HOME + "/Library/Application Support/CrossOver/Bottles"}) {
    fs::directory_iterator it(base, ec), end;
    for (; !ec && it != end; it.increment(ec)) if (it->is_directory(ec)) v.push_back(it->path().string());
    ec.clear();
  }
  return v;
}

static std::map<std::string, std::string> readSettings();
static std::string A0;  // argv[0], чтобы найти файлы рядом с бинарником
static void logNote(const std::string& m) { std::ofstream(LOG, std::ios::app) << "\n=== WineDeck ===\n" << m << "\n"; }
static const char* WRAP_MARK = "WINEDECK_WEBHELPER_WRAPPER";
static std::string wrapperExe() {  // готовая обёртка steamwebhelper (собирается в CI и кладётся в .app)
  if (const char* e = getenv("WINEDECK_WRAPPER")) return e;
  fs::path d = fs::path(A0).parent_path(); std::error_code ec;
  for (auto p : {d / "steamwebhelper_wrapper.exe", d / "../Resources/steamwebhelper_wrapper.exe", fs::path("steamwebhelper_wrapper.exe")})
    if (fs::exists(p, ec)) return p.string();
  return "";
}
static bool hasMark(const fs::path& f) {
  std::ifstream in(f, std::ios::binary); std::string d(1 << 20, '\0');
  in.read(&d[0], (std::streamsize)d.size()); d.resize((size_t)in.gcount());
  return d.find(WRAP_MARK) != std::string::npos;
}
// Подменяет steamwebhelper.exe обёрткой (настоящий файл -> steamwebhelper_real.exe, размер дополняется нулями,
// чтобы проверка Steam не заметила). Возвращает пояснение для лога/UI, пустая строка = нечего делать.
static std::string wrapOne(const fs::path& web, const std::string& w) {  // подмена одного steamwebhelper.exe
  std::error_code ec;
  fs::path real = web.parent_path() / "steamwebhelper_real.exe";
  { auto st = readSettings();  // флаги для обёртки: свои из settings.txt (webflags), иначе по умолчанию
    std::ofstream(web.parent_path() / "steamwebhelper_flags.txt") << (st.count("webflags") ? st["webflags"] : "--disable-gpu --single-process") << "\n"; }
  bool wrapped = hasMark(web);
  if (wrapped && fs::exists(real, ec)) return "";  // уже подменено
  if (wrapped) return "steamwebhelper.exe уже подменён, но steamwebhelper_real.exe пропал: в Steam выбери «Проверить целостность файлов» или переустанови Steam";
  auto sz = fs::file_size(web, ec);  // это настоящий файл (новый или после обновления Steam)
  bool sizeOk = !ec; ec.clear();
  fs::remove(real, ec); fs::rename(web, real, ec);
  if (ec) return "не удалось переименовать steamwebhelper.exe: " + ec.message();
  fs::copy_file(w, web, ec);
  if (ec) { std::error_code e2; fs::rename(real, web, e2); return "не удалось положить обёртку: " + ec.message(); }
  auto nsz = fs::file_size(web, ec);
  if (sizeOk && !ec && nsz < sz) fs::resize_file(web, sz, ec);
  return "steamwebhelper подменён обёрткой (--disable-gpu --single-process): " + web.string();
}
// Подменяет все steamwebhelper.exe в Steam (cef.win64, cef.win7x64...) обёрткой: настоящий файл -> steamwebhelper_real.exe,
// размер дополняется нулями, чтобы проверка Steam не заметила. Возвращает пояснение для лога, пустая строка = нечего делать.
static std::string ensureWebhelper(const std::string& pfx) {
  auto st = readSettings();
  if (st.count("webhelper") && st["webhelper"] == "0") return "";
  std::error_code ec;
  fs::path bin = fs::path(pfx) / "drive_c/Program Files (x86)/Steam/bin";
  std::vector<fs::path> webs;
  for (fs::recursive_directory_iterator it(bin, ec), end; !ec && it != end; it.increment(ec))
    if (it->is_regular_file(ec) && it->path().filename() == "steamwebhelper.exe") webs.push_back(it->path());
  if (webs.empty()) return "steamwebhelper.exe ещё нет: Steam скачает его при первом запуске. Закрой Steam и запусти снова, тогда окно будет исправлено";
  std::string w = wrapperExe();
  if (w.empty()) return "обёртка steamwebhelper_wrapper.exe не найдена (её собирает CI, см. README); окно Steam может быть чёрным";
  std::string out;
  for (auto& web : webs) { std::string r = wrapOne(web, w); if (!r.empty()) out += (out.empty() ? "" : "\n") + r; }
  return out;
}

static std::string firstArg(const std::string& req) {  // ["action|arg|flags"]
  auto a = req.find('"');
  if (a == std::string::npos) return "";
  std::string o;
  for (size_t i = a + 1; i < req.size() && req[i] != '"'; i++) o += req[i];
  return o;
}

static void bg(const std::string& title, const std::string& cmd) {  // в фоне, вывод в лог
  fs::create_directories(ROOT);
  std::string full = "(echo '\n=== " + title + " ===' ; " + cmd + " ; echo '--- конец ---') >> '" + LOG + "' 2>&1 &";
  system(full.c_str());
}

static std::map<std::string, std::string> PFXOF;  // appid -> префикс ("" = нативный Steam на маке)

static fs::path mapPath(const std::string& p, const std::string& pfx) {  // "D:\\Games" -> путь на маке
  std::string s = std::regex_replace(p, std::regex("\\\\\\\\|\\\\"), "/");
  if (!pfx.empty() && s.size() > 1 && s[1] == ':') {
    std::string rest = s.substr(2);
    while (!rest.empty() && rest[0] == '/') rest.erase(0, 1);
    return fs::path(pfx) / "dosdevices" / (std::string(1, (char)tolower(s[0])) + ":") / rest;
  }
  return s;
}

static std::vector<std::pair<std::string, std::string>> roots() {  // все найденные Steam: {папка Steam, префикс}
  std::vector<std::pair<std::string, std::string>> r;
  std::error_code ec;
  auto add = [&](const fs::path& pfx) {
    fs::path s = pfx / "drive_c/Program Files (x86)/Steam";
    if (fs::exists(s / "steamapps", ec)) r.push_back({s.string(), pfx.string()});
  };
  add(PFX); add(fs::path(HOME) / ".wine");
  for (auto base : {HOME + "/Library/Containers/com.isaacmarovitz.Whisky/Bottles",
                    HOME + "/Library/Application Support/CrossOver/Bottles"}) {
    fs::directory_iterator it(base, ec), end;
    for (; !ec && it != end; it.increment(ec)) if (it->is_directory(ec)) add(it->path());
    ec.clear();
  }
  fs::path mac = fs::path(HOME) / "Library/Application Support/Steam";
  if (fs::exists(mac / "steamapps", ec)) r.push_back({mac.string(), ""});
  return r;
}

static std::string library() {
  std::string out = "[";
  std::set<std::string> seen;
  PFXOF.clear();
  std::error_code ec;
  std::regex rid("\"appid\"\\s+\"(\\d+)\""), rname("\"name\"\\s+\"([^\"]*)\""), rsize("\"SizeOnDisk\"\\s+\"(\\d+)\""), rpath("\"path\"\\s+\"([^\"]*)\"");
  for (auto& [root, pfx] : roots()) {
    std::vector<fs::path> dirs = {fs::path(root) / "steamapps"};
    std::ifstream lf(fs::path(root) / "steamapps/libraryfolders.vdf");  // доп. библиотеки на других дисках
    std::stringstream ls; ls << lf.rdbuf(); std::string lt = ls.str();
    for (std::sregex_iterator it(lt.begin(), lt.end(), rpath), e; it != e; ++it) {
      fs::path d = mapPath((*it)[1], pfx) / "steamapps";
      if (fs::exists(d, ec)) dirs.push_back(d);
    }
    for (auto& dir : dirs) {
      fs::directory_iterator it(dir, ec), end;
      for (; !ec && it != end; it.increment(ec)) {
        auto n = it->path().filename().string();
        if (n.rfind("appmanifest_", 0) != 0) continue;
        std::ifstream f(it->path());
        std::stringstream ss; ss << f.rdbuf();
        std::string t = ss.str();
        std::smatch a, b, c;
        if (!std::regex_search(t, a, rid) || !std::regex_search(t, b, rname) || seen.count(a[1].str())) continue;
        seen.insert(a[1].str());
        PFXOF[a[1].str()] = pfx;
        std::string sz = std::regex_search(t, c, rsize) ? c[1].str() : "0";
        if (out.size() > 1) out += ",";
        out += "{\"id\":" + a[1].str() + ",\"name\":" + str(b[1]) + ",\"size\":" + sz + ",\"src\":\"" + (pfx.empty() ? "mac" : "wine") + "\"}";
      }
      ec.clear();
    }
  }
  return out + "]";
}

// ---------- установка Wine из WineDeck (сборки Gcenx) ----------
struct Rel { std::string kind, ver, id, name, url, digest; long long size = 0; };

static bool rosettaOk() {
#if defined(__arm64__) || defined(__aarch64__)
  return fs::exists("/Library/Apple/usr/share/rosetta/rosetta");
#else
  return true;
#endif
}

static std::vector<Rel> releases() {  // список из кэша; если кэш старый, обновляем его в фоне
  std::string cache = ROOT + "/wine_releases.json";
  std::error_code ec;
  bool stale = !fs::exists(cache, ec);
  if (!stale) stale = (fs::file_time_type::clock::now() - fs::last_write_time(cache, ec)) > std::chrono::minutes(10);
  static time_t lastKick = 0;
  if (stale && time(nullptr) - lastKick > 20) {
    lastKick = time(nullptr);
    fs::create_directories(ROOT, ec);
    std::string cmd = "curl -fsL -m 30 -H 'Accept: application/vnd.github+json' -o '" + cache + ".tmp' '" + WINE_API + "' && mv '" + cache + ".tmp' '" + cache + "'; rm -f '" + cache + ".tmp'";
    system(("(" + cmd + ") >/dev/null 2>&1 &").c_str());
  }
  std::vector<Rel> out;
  std::ifstream f(cache);
  std::stringstream ss; ss << f.rdbuf();
  std::string t = ss.str();
  std::regex rn(R"re("name"\s*:\s*"(wine-(stable|staging|devel)-([0-9][^"]*?)-(?:osx64|macos-x64)\.tar\.xz)")re");
  std::regex rs(R"re("size"\s*:\s*(\d+))re"), rd(R"re("digest"\s*:\s*"sha256:([0-9a-f]{64})")re"), ru(R"re("browser_download_url"\s*:\s*"([^"]+)")re");
  std::vector<std::pair<size_t, std::array<std::string, 3>>> ms;
  for (std::sregex_iterator it(t.begin(), t.end(), rn), e; it != e; ++it)
    ms.push_back({(size_t)it->position(), {(*it)[1].str(), (*it)[2].str(), (*it)[3].str()}});
  for (size_t k = 0; k < ms.size(); k++) {
    size_t from = ms[k].first, to = k + 1 < ms.size() ? ms[k + 1].first : std::min(t.size(), from + 4000);
    std::string w = t.substr(from, to - from);
    std::smatch s, d, u;
    Rel r; r.name = ms[k].second[0]; r.kind = ms[k].second[1]; r.ver = ms[k].second[2];
    if (!std::regex_search(w, u, ru) || !std::regex_search(w, s, rs)) continue;
    r.url = u[1]; r.size = atoll(s[1].str().c_str());
    if (std::regex_search(w, d, rd)) r.digest = d[1];
    if (!std::regex_match(r.name, std::regex("[A-Za-z0-9._-]+")) || !std::regex_match(r.url, std::regex("[A-Za-z0-9:/._-]+"))) continue;
    if (r.url.rfind(WINE_URL_PREFIX, 0) != 0) continue;  // качаем только с репозитория Gcenx
    std::string id = r.ver + "_" + r.kind;
    for (auto& ch : id) if (!isalnum((unsigned char)ch)) ch = '_';
    r.id = id;
    out.push_back(r);
  }
  return out;
}

static bool busyState(const std::string& s) { return s == "downloading" || s == "verifying" || s == "extracting" || s == "waiting"; }

static bool installAlive() {
  long pid = atol(readFile(ROOT + "/wine_pid").c_str());
  return pid > 1 && (kill((pid_t)pid, 0) == 0 || errno == EPERM);
}

static std::string wineStatusJson() {
  std::string st = readFile(ROOT + "/wine_state"), msg;
  bool busy = busyState(st);
  if (busy && !installAlive()) { st = "error"; msg = "Установка прервана"; }
  if (st.rfind("error:", 0) == 0) { msg = st.substr(6); st = "error"; }
  if (st.empty()) st = "idle";
  if (st == "waiting") msg = "Нет сети, пробую снова";
  long long total = atoll(readFile(ROOT + "/wine_total").c_str()), got = total;
  if (st == "downloading" || st == "waiting") {
    std::error_code ec; auto sz = fs::file_size(readFile(ROOT + "/wine_part"), ec);
    got = ec ? 0 : (long long)sz;
  }
  return "{\"state\":" + str(st) + ",\"msg\":" + str(msg) + ",\"got\":" + std::to_string(got) + ",\"total\":" + std::to_string(total) +
         ",\"wine\":" + str(findWine()) + ",\"rosetta\":" + (rosettaOk() ? "true" : "false") + "}";
}

static void startInstall(const Rel& r) {  // скрипт в фоне: скачать с докачкой и повторами, проверить sha256 и размер, распаковать
  std::error_code ec; fs::create_directories(WINEDIR + "/.dl", ec);
  std::string file = WINEDIR + "/.dl/" + r.name, tmp = WINEDIR + "/" + r.id + ".tmp", dst = WINEDIR + "/" + r.id, S = ROOT + "/wine_state";
  std::ofstream(ROOT + "/wine_part") << file << ".part\n";
  std::ofstream(ROOT + "/wine_total") << r.size << "\n";
  std::ofstream(S) << "downloading\n";
  std::string t = R"SH(S='@S@'
echo $$ > '@ROOT@/wine_pid'
rm -f '@ROOT@/wine_retries' '@ROOT@/wine_cancel'
echo '=== Установка Wine @ID@ ==='
fail(){ echo "Ошибка: $1"; echo "error:$1" > "$S"; rm -rf '@TMP@'; exit 1; }
attempt=0
while :; do
  attempt=$((attempt+1)); tries=0
  while :; do
    SZ=$(wc -c < '@FILE@.part' 2>/dev/null | tr -d ' '); SZ=${SZ:-0}
    [ "$SZ" -ge @TOTAL@ ] && [ @TOTAL@ -gt 0 ] && break
    [ "$tries" = 0 ] && echo 'Скачиваю архив...'
    echo downloading > "$S"
    curl -fsL -C - --connect-timeout 15 --speed-limit 1024 --speed-time 30 -o '@FILE@.part' '@URL@' && break
    tries=$((tries+1)); echo "$tries" >> '@ROOT@/wine_retries'
    echo "Нет связи, пробую снова ($tries)..."
    [ "$tries" -ge 8 ] && fail 'Не удалось скачать (нет сети?)'
    echo waiting > "$S"; sleep @SLEEP@
  done
  mv '@FILE@.part' '@FILE@'
  echo verifying > "$S"; echo 'Проверка файлов...'
  A=$( (shasum -a 256 '@FILE@' 2>/dev/null || sha256sum '@FILE@') | cut -d' ' -f1 )
  SZ=$(wc -c < '@FILE@' | tr -d ' ')
  OK=1
  [ -n '@DIGEST@' ] && [ "$A" != '@DIGEST@' ] && OK=0
  [ @TOTAL@ -gt 0 ] && [ "$SZ" -ne @TOTAL@ ] && OK=0
  [ "$OK" = 1 ] && break
  rm -f '@FILE@'
  [ "$attempt" -ge 2 ] && fail 'Контрольная сумма не совпала'
done
echo extracting > "$S"; echo 'Распаковка...'
rm -rf '@TMP@'; mkdir -p '@TMP@'
tar -xJf '@FILE@' -C '@TMP@' || fail 'Не удалось распаковать'
set -- '@TMP@'/*.app/Contents/Resources/wine/bin/wine
[ -x "$1" ] || { set -- '@TMP@'/*.app/Contents/Resources/wine/bin/wine64; [ -x "$1" ] || fail 'В архиве нет Wine'; }
xattr -dr com.apple.quarantine '@TMP@' 2>/dev/null
rm -rf '@DST@'; mv '@TMP@' '@DST@' || fail 'Не удалось установить'
rm -f '@FILE@'
echo '@ID@' > '@ROOT@/wine_selected'
echo done > "$S"; echo 'Готово: Wine установлен'
)SH";
  const char* sl = getenv("WINEDECK_RETRY_SLEEP");
  std::vector<std::pair<std::string, std::string>> kv = {{"@S@", S}, {"@ROOT@", ROOT}, {"@TMP@", tmp}, {"@FILE@", file}, {"@URL@", r.url}, {"@DIGEST@", r.digest},
                                                         {"@TOTAL@", std::to_string(r.size)}, {"@DST@", dst}, {"@ID@", r.id}, {"@SLEEP@", sl ? sl : "5"}};
  for (auto& p : kv) for (size_t pos; (pos = t.find(p.first)) != std::string::npos;) t.replace(pos, p.first.size(), p.second);
  std::ofstream(ROOT + "/wine_install.sh") << t;
  system(("(sh '" + ROOT + "/wine_install.sh' >> '" + LOG + "' 2>&1 &)").c_str());
}

// ---------- настройки (тема, фильтр библиотеки, печать в терминале) ----------
static const std::string SETF = ROOT + "/settings.txt";
static bool settingOk(const std::string& k, const std::string& v) {
  if (k == "theme") return v == "wine" || v == "black" || v == "yellow" || v == "white" || v == "ocean" || v == "forest" || v == "violet" || v == "sunset";
  if (k == "color") return v == "auto" || std::regex_match(v, std::regex("[0-9a-f]{6}"));
  if (k == "radius") return v == "s" || v == "m" || v == "l";
  if (k == "glow") return v == "0" || v == "1";
  if (k == "accent" || k == "typing") return v == "0" || v == "1";
  if (k == "sort") return v == "name" || v == "size";
  if (k == "webflags") return v.size() <= 200 && std::regex_match(v, std::regex("[A-Za-z0-9 =,._:-]*"));  // доп. флаги для steamwebhelper (пишутся в steamwebhelper_flags.txt)
  if (k == "webhelper") return v == "0" || v == "1";  // 0 = не подменять steamwebhelper обёрткой
  if (k == "gpu") return v == "0" || v == "1";  // 1 = Steam рисует через видеокарту, 0/нет = программная отрисовка (по умолчанию)
  if (k == "src") return v == "all" || v == "wine" || v == "mac";
  return false;
}
static std::map<std::string, std::string> readSettings() {
  std::map<std::string, std::string> m = {{"theme", "wine"}, {"accent", "0"}, {"typing", "1"}, {"sort", "name"}, {"src", "all"}, {"color", "auto"}, {"radius", "m"}, {"glow", "1"}};
  std::ifstream f(SETF); std::string line;
  while (std::getline(f, line)) {
    auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    std::string k = line.substr(0, eq), v = line.substr(eq + 1);
    if (settingOk(k, v)) m[k] = v;
  }
  return m;
}

static std::string handle(const std::string& req) {
  std::string raw = firstArg(req), parts[3];
  for (int i = 0, p = 0; i < (int)raw.size(); i++) {
    if (raw[i] == '|' && p < 2) p++; else parts[p] += raw[i];
  }
  const std::string &act = parts[0], &arg = parts[1], &flags = parts[2];
  if (!std::regex_match(arg, std::regex("[A-Za-z0-9_]*")) || !std::regex_match(flags, std::regex("[a-z,]*")))
    return "{\"error\":\"bad args\"}";

  std::string wine = findWine();
  std::string pfx = PFX;
  if (act == "play") {  // игра может лежать в другом префиксе (Whisky, CrossOver, ~/.wine) или в нативном Steam
    if (PFXOF.empty()) library();
    auto it = PFXOF.find(arg);
    if (it != PFXOF.end()) pfx = it->second;
    if (pfx.empty()) { bg("Запуск игры " + arg, "open 'steam://rungameid/" + arg + "'"); return "\"ok\""; }
  }
  if (act == "steam_run" || act == "play" || act == "fix_webhelper") {  // steam.exe должен существовать; иначе ищем Steam в других префиксах
    if (!steamExeIn(pfx)) {
      std::string found;
      for (auto& q : allPrefixes()) if (q != PFX && steamExeIn(q)) { found = q; break; }
      std::error_code ec;
      if (!found.empty()) {
        fs::path src = fs::path(found) / "drive_c/Program Files (x86)/Steam";
        bool hasGames = fs::exists(src / "steamapps/common", ec) && !fs::is_empty(src / "steamapps/common", ec);
        if (hasGames || act == "play") pfx = found;  // с играми не копируем (много места), запускаем на месте
        else {  // чистый Steam: переносим копией в префикс WineDeck
          pfx = PFX;
          fs::create_directories(fs::path(PFX) / "drive_c/Program Files (x86)", ec);
          fs::copy(src, fs::path(PFX) / "drive_c/Program Files (x86)/Steam", fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
          if (ec) return "{\"error\":\"Не удалось скопировать Steam: " + esc(ec.message()) + "\"}";
          logNote("Steam скопирован из " + found);
        }
      } else if (fs::exists(fs::path(HOME) / "Library/Application Support/Steam/steamapps", ec)) {
        bg("Запуск Steam", act == "play" ? "open 'steam://rungameid/" + arg + "'" : "open -a Steam"); return "\"ok\"";
      } else return "{\"error\":\"Steam не найден (нет steam.exe ни в одном префиксе). Нажми «Установить Steam» и дойди до конца установщика\"}";
    }
  }
  if (act == "steam_run" || act == "play" || act == "fix_webhelper") {
    std::string note = ensureWebhelper(pfx);
    if (!note.empty()) logNote(note);
    if (act == "fix_webhelper") return str(note.empty() ? "уже исправлено" : note);
  }
  std::string env = "WINEPREFIX='" + pfx + "' WINEDEBUG=-all ";
  if (flags.find("msync") != std::string::npos) env += "WINEMSYNC=1 ";
  if (flags.find("esync") != std::string::npos) env += "WINEESYNC=1 ";
  if (flags.find("avx") != std::string::npos) env += "ROSETTA_ADVERTISE_AVX=1 ";
  if (flags.find("hud") != std::string::npos) env += "DXVK_HUD=fps MTL_HUD_ENABLED=1 ";
  std::string W = "'" + wine + "'";
  std::string steamExe = "'C:\\Program Files (x86)\\Steam\\steam.exe'";
  auto st = readSettings();
  bool gpu = st.count("gpu") && st["gpu"] == "1";  // по умолчанию программная отрисовка (против чёрного окна)
  std::string cef = gpu ? " -no-cef-sandbox" : " -no-cef-sandbox -cef-disable-gpu -cef-disable-gpu-compositing";  // gpu=1 в settings.txt включает отрисовку через видеокарту

  if (act == "status") {
    bool pfx = fs::exists(PFX + "/system.reg"), steam = !roots().empty(); for (auto& q : allPrefixes()) steam = steam || steamExeIn(q);
    bool tricks = fs::exists("/opt/homebrew/bin/winetricks") || fs::exists("/usr/local/bin/winetricks");
    return std::string("{\"wine\":") + str(wine) + ",\"prefix\":" + (pfx ? "true" : "false") +
           ",\"steam\":" + (steam ? "true" : "false") + ",\"winetricks\":" + (tricks ? "true" : "false") + ",\"rosetta\":" + (rosettaOk() ? "true" : "false") + "}";
  }
  if (act == "library") return library();
  if (act == "log") {
    std::ifstream f(LOG, std::ios::binary | std::ios::ate);
    if (!f) return "\"\"";
    std::streamoff sz = f.tellg(), from = sz > 20000 ? sz - 20000 : 0;
    f.seekg(from); std::stringstream ss; ss << f.rdbuf();
    return str(ss.str());
  }
  if (act == "settings_get") {
    std::string o = "{"; bool first = true;
    for (auto& kv : readSettings()) { o += std::string(first ? "" : ",") + "\"" + kv.first + "\":" + str(kv.second); first = false; }
    return o + "}";
  }
  if (act == "settings_set") {  // arg вида "theme_black"
    auto us = arg.find('_');
    std::string k = arg.substr(0, us), v = us == std::string::npos ? "" : arg.substr(us + 1);
    if (!settingOk(k, v)) return "{\"error\":\"Неверная настройка\"}";
    auto m = readSettings(); m[k] = v;
    std::ofstream f(SETF);
    for (auto& kv : m) f << kv.first << "=" << kv.second << "\n";
    return "\"ok\"";
  }
  if (act == "wine_list") {
    auto rs = releases(); std::string o = "[";
    for (size_t i = 0; i < rs.size() && i < 8; i++) {
      if (i) o += ",";
      o += "{\"i\":" + std::to_string(i) + ",\"kind\":" + str(rs[i].kind) + ",\"ver\":" + str(rs[i].ver) + ",\"id\":" + str(rs[i].id) + ",\"mb\":" + std::to_string(rs[i].size / 1048576) + "}";
    }
    return o + "]";
  }
  if (act == "wine_installed") {
    std::string o = "{\"items\":[";
    auto ids = installedIds();
    for (size_t i = 0; i < ids.size(); i++) o += std::string(i ? "," : "") + "{\"id\":" + str(ids[i]) + ",\"label\":" + str(wineLabel(ids[i])) + "}";
    return o + "],\"selected\":" + str(selectedId()) + "}";
  }
  if (act == "wine_status") return wineStatusJson();
  if (act == "wine_install") {
    std::string st = readFile(ROOT + "/wine_state");
    if (busyState(st) && installAlive()) return "{\"error\":\"Установка уже идёт\"}";
    auto rs = releases();
    if (!std::regex_match(arg, std::regex("[0-9]{1,2}")) || std::stoul(arg) >= rs.size() || std::stoul(arg) >= 8) return "{\"error\":\"Список версий ещё не загружен\"}";
    startInstall(rs[std::stoul(arg)]);
    return "\"ok\"";
  }
  if (act == "wine_cancel") {  // остановить установку и убрать недокачанное
    long pid = atol(readFile(ROOT + "/wine_pid").c_str());
    if (pid > 1) system(("pkill -P " + std::to_string(pid) + " 2>/dev/null; kill " + std::to_string(pid) + " 2>/dev/null").c_str());
    system(("rm -f '" + readFile(ROOT + "/wine_part") + "'; rm -rf '" + WINEDIR + "'/*.tmp").c_str());
    std::ofstream(ROOT + "/wine_state") << "idle\n";
    return "\"ok\"";
  }
  if (act == "wine_use" || act == "wine_remove") {
    if (!std::regex_match(arg, std::regex("[A-Za-z0-9_]+")) || wineBinIn(fs::path(WINEDIR) / arg).empty()) return "{\"error\":\"Такой версии нет\"}";
    if (act == "wine_use") std::ofstream(ROOT + "/wine_selected") << arg << "\n";
    else {
      system(("rm -rf '" + WINEDIR + "/" + arg + "'").c_str());
      if (readFile(ROOT + "/wine_selected") == arg) std::remove((ROOT + "/wine_selected").c_str());
    }
    return "\"ok\"";
  }
  if (act == "rosetta_install") {
    bg("Установка Rosetta", "osascript -e 'do shell script \"softwareupdate --install-rosetta --agree-to-license\" with administrator privileges'");
    return "\"ok\"";
  }
  if (act == "clearcache") { system(("rm -rf '" + CACHE + "'").c_str()); return "\"ok\""; }
  if (act == "img") {  // кэш картинок Steam на диске: отдаём из ~/WineDeck/cache, иначе качаем в фоне
    auto us = arg.find('_');
    std::string id = arg.substr(0, us), kind = us == std::string::npos ? "" : arg.substr(us + 1);
    if (!std::regex_match(id, std::regex("[0-9]+")) || (kind != "icon" && kind != "cover" && kind != "hero")) return "\"\"";
    std::string file = CACHE + "/" + id + "_" + kind + ".jpg";
    {
      std::ifstream f(file, std::ios::binary);
      if (f) {
        std::stringstream ss; ss << f.rdbuf(); std::string d = ss.str();
        if (d.size() > 500 && (unsigned char)d[0] == 0xFF && (unsigned char)d[1] == 0xD8) return "\"data:image/jpeg;base64," + b64(d) + "\"";
        f.close(); std::remove(file.c_str());  // битый файл: удалим и скачаем заново
      }
    }
    static std::set<std::string> inflight;
    if (inflight.insert(file).second) {
      std::string base = "https://cdn.cloudflare.steamstatic.com/steam/apps/" + id + "/";
      std::string main = kind == "hero" ? "library_hero.jpg" : "library_600x900.jpg", tmp = CACHE + "/" + id + "_" + kind + ".part.jpg";
      std::string cmd = "mkdir -p '" + CACHE + "' && ( curl -fsL -m 25 -o '" + tmp + "' '" + base + main + "' || curl -fsL -m 25 -o '" + tmp + "' '" + base + "header.jpg' )";
      if (kind != "hero") cmd += " && ( command -v sips >/dev/null && sips -Z 160 '" + tmp + "' >/dev/null 2>&1 || true )";  // иконки уменьшаем
      cmd += " && mv '" + tmp + "' '" + file + "'; rm -f '" + tmp + "'";
      system(("(" + cmd + ") >/dev/null 2>&1 &").c_str());
    }
    return "\"\"";
  }
  if (act == "kill") { bg("Остановить Wine", "'" + fs::path(wine).parent_path().string() + "/wineserver' -k"); return "\"ok\""; }
  if (act == "openlog") { system(("open '" + ROOT + "'").c_str()); return "\"ok\""; }
  if (wine.empty()) return "{\"error\":\"Wine не найден. Открой раздел Wine (бокал в инструментах) и установи нужную версию\"}";

  if (act == "init") bg("Создание окружения", env + W + " wineboot -u");
  else if (act == "cfg") bg("winecfg", env + W + " winecfg");
  else if (act == "steam_install")  // -f: не сохранять страницу ошибки как exe; /S: тихая установка в C:\\Program Files (x86)\\Steam
    bg("Установка Steam", "curl -fL -o '" + ROOT + "/SteamSetup.exe' https://cdn.cloudflare.steamstatic.com/client/installer/SteamSetup.exe && " + env + W + " '" + ROOT + "/SteamSetup.exe' /S ; " +
       "if [ -f '" + STEAMDIR + "/steam.exe' ]; then echo 'Steam установлен'; else echo 'ОШИБКА: steam.exe не появился, установка не удалась'; fi");
  else if (act == "steam_run") bg("Запуск Steam", env + W + " reg add 'HKCU\\Software\\Wine\\WineDbg' /v ShowCrashDialog /t REG_DWORD /d 0 /f >/dev/null 2>&1; " + "cd '" + pfx + "/drive_c/Program Files (x86)/Steam' && " + env + W + " " + steamExe + cef);  // env после cd, иначе переменные (WINEPREFIX) достаются только cd, а не wine
  else if (act == "play" && !arg.empty()) bg("Запуск игры " + arg, env + W + " reg add 'HKCU\\Software\\Wine\\WineDbg' /v ShowCrashDialog /t REG_DWORD /d 0 /f >/dev/null 2>&1; " + "cd '" + pfx + "/drive_c/Program Files (x86)/Steam' && " + env + W + " " + steamExe + cef + " -applaunch " + arg);
  else if (act == "tricks") {  // белый список, чтобы ничего лишнего не выполнилось
    std::string verbs = arg == "dx" ? "d3dx9 d3dx10 d3dx11_43 d3dcompiler_47" : arg == "vc" ? "vcrun2022" :
                        arg == "dxvk" ? "dxvk" : arg == "fonts" ? "corefonts" : "";
    if (verbs.empty()) return "{\"error\":\"unknown verb\"}";
    bg("winetricks " + verbs, env + "WINE=" + W + " winetricks -q " + verbs);
  } else return "{\"error\":\"unknown action\"}";
  return "\"ok\"";
}

static std::string loadUi(const char* a0) {  // рядом с бинарником, в .app (Resources) или в текущей папке
  fs::path d = fs::path(a0).parent_path();
  for (auto p : {d / "ui.html", d / "../Resources/ui.html", fs::path("ui.html")}) {
    std::ifstream f(p);
    if (f) { std::stringstream ss; ss << f.rdbuf(); return ss.str(); }
  }
  return "";
}

int main(int argc, char** argv) {
  A0 = argv[0];
  fs::create_directories(ROOT);
  std::string ui = loadUi(argv[0]);
  if (argc > 1 && std::string(argv[1]) == "--selftest") {  // для CI: без окна
    std::cout << "UI_BYTES " << ui.size() << "\nSTATUS " << handle("[\"status||\"]") << "\nLIBRARY " << handle("[\"library||\"]") << "\nIMG " << handle("[\"img|730_icon|\"]").substr(0, 40) << "\n";
    return ui.empty() ? 1 : 0;
  }
  if (argc > 2 && std::string(argv[1]) == "--call") {  // для тестов: один запрос к бэкенду без окна
    std::cout << handle(std::string("[\"") + argv[2] + "\"]") << "\n";
    return 0;
  }
  webview::webview w(false, nullptr);
  if (const char* sv = getenv("WINEDECK_START_VIEW"))  // для CI-скриншотов: открыть нужный экран
    if (std::regex_match(sv, std::regex("[a-z]+"))) w.init(std::string("window.__startView='") + sv + "';");
  w.set_title("WineDeck");
  w.set_size(1280, 800, WEBVIEW_HINT_NONE);
  w.bind("api", [](const std::string& req) { return handle(req); });
  w.set_html(ui);
  w.run();
  return 0;
}
