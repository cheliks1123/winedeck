#include "webview/webview.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <regex>
#include <set>
#include <vector>
#include <sstream>
namespace fs = std::filesystem;

static std::string HOME = getenv("HOME") ? getenv("HOME") : "";
static const std::string ROOT = HOME + "/WineDeck", PFX = ROOT + "/prefix", LOG = ROOT + "/log.txt";
static const std::string STEAMDIR = PFX + "/drive_c/Program Files (x86)/Steam";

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

static std::string findWine() {
  std::ifstream f(ROOT + "/wine_path");  // ручной путь, напр. к GPTK-сборке Wine
  std::string p;
  if (f && std::getline(f, p) && fs::exists(p)) return p;
  for (auto c : {"/Applications/Wine Stable.app/Contents/Resources/wine/bin/wine",
                 "/Applications/Wine Staging.app/Contents/Resources/wine/bin/wine",
                 "/Applications/Wine Devel.app/Contents/Resources/wine/bin/wine",
                 "/Applications/Wine Stable.app/Contents/Resources/wine/bin/wine64",
                 "/Applications/Wine Crossover.app/Contents/Resources/wine/bin/wine64",
                 "/opt/homebrew/bin/wine", "/usr/local/bin/wine", "/opt/homebrew/bin/wine64", "/usr/local/bin/wine64"})
    if (fs::exists(c)) return c;
  return "";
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
  std::string env = "WINEPREFIX='" + pfx + "' WINEDEBUG=-all ";
  if (flags.find("msync") != std::string::npos) env += "WINEMSYNC=1 ";
  if (flags.find("esync") != std::string::npos) env += "WINEESYNC=1 ";
  if (flags.find("avx") != std::string::npos) env += "ROSETTA_ADVERTISE_AVX=1 ";
  if (flags.find("hud") != std::string::npos) env += "DXVK_HUD=fps MTL_HUD_ENABLED=1 ";
  std::string W = "'" + wine + "'";
  std::string steamExe = "'C:\\Program Files (x86)\\Steam\\steam.exe'";
  std::string cef = " -no-cef-sandbox -cef-disable-gpu";  // лечит чёрное окно/падение Steam на маке

  if (act == "status") {
    bool pfx = fs::exists(PFX + "/system.reg"), steam = !roots().empty();
    bool tricks = fs::exists("/opt/homebrew/bin/winetricks") || fs::exists("/usr/local/bin/winetricks");
    return std::string("{\"wine\":") + str(wine) + ",\"prefix\":" + (pfx ? "true" : "false") +
           ",\"steam\":" + (steam ? "true" : "false") + ",\"winetricks\":" + (tricks ? "true" : "false") + "}";
  }
  if (act == "library") return library();
  if (act == "log") {
    std::ifstream f(LOG, std::ios::binary | std::ios::ate);
    if (!f) return "\"\"";
    std::streamoff sz = f.tellg(), from = sz > 20000 ? sz - 20000 : 0;
    f.seekg(from); std::stringstream ss; ss << f.rdbuf();
    return str(ss.str());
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
  if (wine.empty()) return "{\"error\":\"Wine не найден. Скачай Wine Stable с github.com/Gcenx/macOS_Wine_builds/releases и перенеси Wine Stable.app в /Applications\"}";

  if (act == "init") bg("Создание окружения", env + W + " wineboot -u");
  else if (act == "cfg") bg("winecfg", env + W + " winecfg");
  else if (act == "steam_install")
    bg("Установка Steam", "curl -L -o '" + ROOT + "/SteamSetup.exe' https://cdn.cloudflare.steamstatic.com/client/installer/SteamSetup.exe && " + env + W + " '" + ROOT + "/SteamSetup.exe'");
  else if (act == "steam_run") bg("Запуск Steam", env + "cd '" + STEAMDIR + "' && " + W + " " + steamExe + cef);
  else if (act == "play" && !arg.empty()) bg("Запуск игры " + arg, env + "cd '" + pfx + "/drive_c/Program Files (x86)/Steam' && " + W + " " + steamExe + cef + " -applaunch " + arg);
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
  fs::create_directories(ROOT);
  std::string ui = loadUi(argv[0]);
  if (argc > 1 && std::string(argv[1]) == "--selftest") {  // для CI: без окна
    std::cout << "UI_BYTES " << ui.size() << "\nSTATUS " << handle("[\"status||\"]") << "\nLIBRARY " << handle("[\"library||\"]") << "\nIMG " << handle("[\"img|730_icon|\"]").substr(0, 40) << "\n";
    return ui.empty() ? 1 : 0;
  }
  webview::webview w(false, nullptr);
  w.set_title("WineDeck");
  w.set_size(1280, 800, WEBVIEW_HINT_NONE);
  w.bind("api", [](const std::string& req) { return handle(req); });
  w.set_html(ui);
  w.run();
  return 0;
}
