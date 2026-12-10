"""Поддельный сервер: поддерживает докачку (Range), первый скачанный файл обрывает на половине, файлы с 'stable' в имени отдаёт медленно."""
import http.server, os, re, sys, time
root, port = sys.argv[1], int(sys.argv[2])
state = {"dropped": False}
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        path = os.path.join(root, self.path.lstrip("/").split("?")[0])
        if not os.path.isfile(path): return self.send_error(404)
        data = open(path, "rb").read(); n = len(data)
        rng = self.headers.get("Range"); start = int(re.match(r"bytes=(\d+)-", rng).group(1)) if rng else 0
        if start >= n:
            self.send_response(416); self.send_header("Content-Range", f"bytes */{n}"); self.send_header("Content-Length", "0"); return self.end_headers()
        body = data[start:]
        self.send_response(206 if rng else 200); self.send_header("Accept-Ranges", "bytes"); self.send_header("Content-Length", str(len(body)))
        if rng: self.send_header("Content-Range", f"bytes {start}-{n-1}/{n}")
        self.end_headers()
        try:
            if not rng and not state["dropped"] and n > 2000:   # первый раз рвём соединение на середине
                state["dropped"] = True; self.wfile.write(body[: len(body) // 2]); self.wfile.flush(); self.close_connection = True; return
            if "stable" in path:                                  # медленная отдача для проверки отмены
                for i in range(0, len(body), 16384): self.wfile.write(body[i:i + 16384]); self.wfile.flush(); time.sleep(0.4)
            else: self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError): pass
http.server.ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
