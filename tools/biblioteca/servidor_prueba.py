# servidor_prueba.py
# GitHub de mentira para probar la biblioteca compartida (con datos de git: renombrar y quitar carpetas) y lo que va
# entre los equipos de una misma cuenta (ramas sueltas «msrs/...»: el trabajo compartido y el registro de copias)
# Uso: python3 servidor_prueba.py [archivo.mid]   (escucha en 127.0.0.1:8766; token de prueba «tok» = usuario «pepe»)
# El programa lo usa con MSRS_BIBLIOTECA=http://127.0.0.1:8766 (en la web, ?biblioteca=...)
import json, base64, hashlib, re, sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, unquote
REPO = 'msrs-biblioteca'
store = {}   # owner -> {path: bytes}
mid = open(sys.argv[1], 'rb').read() if len(sys.argv) > 1 else b'MThd\0\0\0\x06\0\0\0\x01\0\x60MTrk\0\0\0\x04\0\xff\x2f\0'
store['ana'] = {'Clasica/Chopin.mid': mid, 'Ejercicios/escala.mid': mid, 'Ejercicios/Faciles/uno.mid': mid}
store['ana']['temas/Oscuros/Noche azul.tema'] = b'{"nombre": "Noche azul"}'
store['ana']['instrumentos/Pianos/piano.sonidofm'] = b'{}'
store['luis'] = {'Rock/riff.mid': mid, 'valoraciones.json': json.dumps({'ana/Clasica/Chopin.mid': 4}).encode()}
store['pepe'] = {'README.md': b'hola', 'Mias/una.mid': mid, 'Vacia/.carpeta': b'carpeta', 'temas/Claros/.carpeta': b'carpeta'}
blobs, trees, commits = {}, {}, {}
branches = {}   # owner -> {rama (sin «refs/heads/»): commit}; las que no son main
TOKENS = {'tok': 'pepe'}
def sha(b): return hashlib.sha1(b).hexdigest()
class H(BaseHTTPRequestHandler):
    def cors(self):
        self.send_header('Access-Control-Allow-Origin', '*')
        self.send_header('Access-Control-Allow-Headers', '*')
        self.send_header('Access-Control-Allow-Methods', 'GET,PUT,POST,DELETE,OPTIONS')
    def reply(self, code, obj=None, raw=None):
        body = raw if raw is not None else (json.dumps(obj).encode() if obj is not None else b'')
        self.send_response(code); self.cors()
        self.send_header('Content-Type', 'application/json' if raw is None else 'application/octet-stream')
        self.send_header('Content-Length', str(len(body))); self.end_headers(); self.wfile.write(body)
    def user(self):
        a = self.headers.get('Authorization', '')
        return TOKENS.get(a.replace('Bearer ', ''))
    def body(self):
        n = int(self.headers.get('Content-Length', 0) or 0)
        raw = self.rfile.read(n); sys.stderr.write("BODY " + repr(raw[:300]) + "\n"); return json.loads(raw or b"{}") if n else {}
    def do_OPTIONS(self): self.send_response(204); self.cors(); self.end_headers()
    def log_message(self, *a): sys.stderr.write(self.command + ' ' + self.path + '\n')
    def do_GET(self):
        p = urlparse(self.path); path = unquote(p.path)
        if path == '/api/user':
            u = self.user(); return self.reply(200, {'login': u}) if u else self.reply(401, {'message': 'Bad credentials'})
        if path == '/api/search/repositories':
            return self.reply(200, {'items': [{'name': REPO, 'owner': {'login': o}} for o in store]})
        m = re.match(r'^/api/repos/([^/]+)/' + REPO + r'(/.*)?$', path)
        if m:
            o, rest = m.group(1), m.group(2) or ''
            if o not in store: return self.reply(404, {'message': 'Not Found'})
            files = store[o]
            if rest == '': return self.reply(200, {'name': REPO, 'default_branch': 'main'})
            if rest == '/git/ref/heads/main': return self.reply(200, {'object': {'sha': 'head-' + o}})
            if rest.startswith('/git/matching-refs/heads/'):
                pre = rest[len('/git/matching-refs/heads/'):]
                return self.reply(200, [{'ref': 'refs/heads/' + n, 'object': {'sha': c}} for n, c in sorted(branches.get(o, {}).items()) if n.startswith(pre)])
            if rest.startswith('/git/trees/') and commits.get(rest.split('/')[-1], rest.split('/')[-1]) in trees:
                t = trees[commits.get(rest.split('/')[-1], rest.split('/')[-1])]  # (de un commit o de un árbol hechos aquí)
                return self.reply(200, {'tree': [{'path': p, 'type': 'blob', 'sha': h} for p, h in t]})
            if rest.startswith('/git/blobs/') and rest.split('/')[-1] in blobs:
                return self.reply(200, raw=blobs[rest.split('/')[-1]])
            if rest.startswith('/git/trees/'):
                tree, dirs = [], set()
                for f, b in files.items():
                    parts = f.split('/')
                    for i in range(1, len(parts)): dirs.add('/'.join(parts[:i]))
                    tree.append({'path': f, 'type': 'blob', 'sha': sha(b), 'size': len(b)})
                tree += [{'path': d, 'type': 'tree'} for d in dirs]
                return self.reply(200, {'tree': tree})
            if rest.startswith('/git/blobs/'):
                s = rest.split('/')[-1]
                for b in files.values():
                    if sha(b) == s: return self.reply(200, raw=b)
                return self.reply(404, {'message': 'Not Found'})
            if rest.startswith('/contents/'):
                f = rest[len('/contents/'):]
                if f not in files: return self.reply(404, {'message': 'Not Found'})
                return self.reply(200, {'content': base64.b64encode(files[f]).decode(), 'sha': sha(files[f])})
        if path.startswith('/avatars/'):
            import struct, zlib
            login = path.split('/')[-1]; h = int(hashlib.md5(login.encode()).hexdigest()[:6], 16)
            r, g, b = h >> 16, (h >> 8) & 255, h & 255
            raw = b''.join(b'\0' + bytes([r, g, b] * 16) for _ in range(16))
            def ch(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
            png = b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', 16, 16, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw)) + ch(b'IEND', b'')
            return self.reply(200, raw=png)
        m = re.match(r'^/raw/([^/]+)/' + REPO + r'/HEAD/(.*)$', path)
        if m:
            o, f = m.group(1), m.group(2)
            if o in store and f in store[o]: return self.reply(200, raw=store[o][f])
            return self.reply(404, raw=b'404')
        self.reply(404, {'message': 'Not Found'})
    def do_PATCH(self):
        u = self.user(); path = unquote(urlparse(self.path).path)
        if u and path == '/api/repos/' + u + '/' + REPO + '/git/refs/heads/main':
            c = self.body().get('sha'); entries = trees[commits[c]]
            store[u] = {p: blobs[h] for p, h in entries}
            return self.reply(200, {'object': {'sha': c}})
        m = re.match('^/api/repos/' + re.escape(u or '-') + '/' + REPO + '/git/refs/heads/(.+)$', path)
        if u and m and m.group(1) in branches.get(u, {}):
            branches[u][m.group(1)] = self.body().get('sha')
            return self.reply(200, {'object': {'sha': branches[u][m.group(1)]}})
        self.reply(404, {'message': 'Not Found'})
    def do_POST(self):
        u = self.user()
        if not u: return self.reply(401, {'message': 'Bad credentials'})
        path = unquote(urlparse(self.path).path)
        if path == '/api/repos/' + u + '/' + REPO + '/git/trees':
            for b in store.get(u, {}).values(): blobs[sha(b)] = b
            entries = [(e['path'], e['sha']) for e in self.body().get('tree', [])]
            tid = 'tree%d' % len(trees); trees[tid] = entries
            return self.reply(201, {'sha': tid})
        if path == '/api/repos/' + u + '/' + REPO + '/git/commits':
            d = self.body(); cid = 'commit%d' % len(commits); commits[cid] = d['tree']
            return self.reply(201, {'sha': cid})
        if path == '/api/repos/' + u + '/' + REPO + '/git/blobs':
            b = base64.b64decode(self.body().get('content', '')); blobs[sha(b)] = b
            return self.reply(201, {'sha': sha(b)})
        if path == '/api/repos/' + u + '/' + REPO + '/git/refs':
            d = self.body(); branches.setdefault(u, {})[d['ref'][len('refs/heads/'):]] = d['sha']
            return self.reply(201, {'ref': d['ref'], 'object': {'sha': d['sha']}})
        if self.path == '/api/user/repos':
            self.body()
            store.setdefault(u, {'README.md': b'hola'}); return self.reply(201, {'name': REPO})
        self.reply(404, {})
    def do_PUT(self):
        u = self.user()
        if not u: return self.reply(401, {'message': 'Bad credentials'})
        path = unquote(urlparse(self.path).path)
        if path.endswith('/topics'): self.body(); return self.reply(200, {'names': [REPO]})
        m = re.match(r'^/api/repos/([^/]+)/' + REPO + r'/contents/(.*)$', path)
        if m and m.group(1) == u:
            d = self.body(); f = m.group(2); files = store.setdefault(u, {})
            if f in files and d.get('sha') != sha(files[f]): return self.reply(409, {'message': 'sha does not match'})
            files[f] = base64.b64decode(d.get('content', ''))
            return self.reply(200, {'content': {'sha': sha(files[f]), 'path': f}})
        self.reply(403, {'message': 'Forbidden'})
    def do_DELETE(self):
        u = self.user(); path = unquote(urlparse(self.path).path)
        m = re.match(r'^/api/repos/([^/]+)/' + REPO + r'/contents/(.*)$', path)
        if u and m and m.group(1) == u and m.group(2) in store.get(u, {}):
            self.body(); del store[u][m.group(2)]; return self.reply(200, {})
        m = re.match('^/api/repos/' + re.escape(u or '-') + '/' + REPO + '/git/refs/heads/(.+)$', path)
        if u and m and m.group(1) in branches.get(u, {}):
            del branches[u][m.group(1)]; return self.reply(204)
        self.reply(404, {'message': 'Not Found'})
ThreadingHTTPServer(('127.0.0.1', 8766), H).serve_forever()
