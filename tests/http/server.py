"""An https site on this computer, for run.cmake: python3 server.py FOLDER.

Writes FOLDER/ports with the ports of two sites and of one without https.
"""
import http.server
import ssl
import subprocess
import sys
import threading

folder = sys.argv[1]
subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", "/CN=localhost",
                "-addext", "subjectAltName=DNS:localhost,IP:127.0.0.1", "-keyout", folder + "/key.pem", "-out", folder + "/ca.pem"],
               check=True, stderr=subprocess.DEVNULL)


class Site(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *args):
        pass

    def reply(self, status, text, headers=()):
        body = text.encode()
        self.send_response(status)
        for name, value in headers:
            self.send_header(name, value)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def answer(self):
        size = int(self.headers.get("Content-Length") or 0)
        body = self.rfile.read(size).decode()
        if self.path == "/404":
            return self.reply(404, "nada")
        if self.path == "/loop":
            return self.reply(302, "", [("Location", "/loop")])
        if self.path == "/plain":
            return self.reply(302, "", [("Location", f"http://localhost:{ports[2]}/")])
        if self.path == "/other":
            return self.reply(302, "", [("Location", f"https://127.0.0.1:{ports[1]}/x")])
        said = [self.headers.get(name, "-") for name in ("User-Agent", "Authorization", "X-Key", "Content-Type")]
        self.reply(200, " ".join([self.command, self.path, *said, body]), [("X-Site", "sim")])

    do_GET = do_POST = do_PUT = do_PATCH = do_DELETE = do_HEAD = answer


context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
context.load_cert_chain(folder + "/ca.pem", folder + "/key.pem")
ports = []
for secure in (True, True, False):
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Site)
    if secure:
        server.socket = context.wrap_socket(server.socket, server_side=True, do_handshake_on_connect=False)
    ports.append(server.server_port)
    threading.Thread(target=server.serve_forever, daemon=True).start()
with open(folder + "/ports.tmp", "w") as f:
    f.write(" ".join(map(str, ports)))
import os
os.rename(folder + "/ports.tmp", folder + "/ports")
threading.Event().wait(60)
