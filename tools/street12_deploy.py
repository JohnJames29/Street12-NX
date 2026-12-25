#!/usr/bin/env python3
"""street12-nx (2026-11-29): the console install over sys-autopilot (the sysmodule's MCP server and its raw file API),
into the player's folder, sdmc:/switch/street12-nx/, which the HOME Menu forwarder starts. The rebased build replaced
the last release there on 2026-11-29 (docs/street12-console-session-2.md); GameData/ beside the NRO is the player's and
is never written, and the profiles in street12-nx/ are read where the release kept them (renut_app.h OnFinalizePaths).

  python tools/street12_deploy.py status
  python tools/street12_deploy.py backup OUT_DIR             the installed NRO, toml, shader cache and profiles to the PC
  python tools/street12_deploy.py deploy --nro app/out/switch/renut.nro [--toml F] [--cache F] [--yes]
  python tools/street12_deploy.py put LOCAL SD_PATH          one file, SHA-256 checked on the console after the upload
  python tools/street12_deploy.py get SD_PATH LOCAL
  python tools/street12_deploy.py hash SD_PATH

deploy uploads street12-nx.nro (and the toml / deko3d_shaders.bin when given) under temporary names, checks each one's
SHA-256 on the console, and only then replaces the installed file: a failed upload leaves the install as it was. Run
backup first (rollback: put the backed-up NRO back with put). Only paths under /switch/street12-nx/ and
/switch/street12-nx-ultimate/ are written; GameData/ never.

The server and its bearer token come from the MCP client configuration that already holds them: the JSON file named by
SYS_AUTOPILOT_MCP_CONFIG (an "mcpServers" entry named by SYS_AUTOPILOT_SERVER, default "switch", with "url" and
"headers"), or SYS_AUTOPILOT_URL plus SYS_AUTOPILOT_TOKEN. The token is sent only to that server and never printed.
"""
import argparse
import hashlib
import json
import os
import sys
import urllib.error
import urllib.parse
import urllib.request

INSTALL = '/switch/street12-nx'
WRITABLE = ('/switch/street12-nx/', '/switch/street12-nx-ultimate/')
NEVER = ('/switch/street12-nx/GameData',)


def server():
    cfg = os.environ.get('SYS_AUTOPILOT_MCP_CONFIG')
    if cfg:
        name = os.environ.get('SYS_AUTOPILOT_SERVER', 'switch')
        data = json.load(open(cfg, encoding='utf-8'))

        def walk(o):
            if isinstance(o, dict):
                for k, v in o.items():
                    if k == 'mcpServers' and isinstance(v, dict) and name in v:
                        return v[name]
                    r = walk(v)
                    if r:
                        return r
            elif isinstance(o, list):
                for v in o:
                    r = walk(v)
                    if r:
                        return r
            return None

        s = walk(data)
        if not s:
            sys.exit('no mcpServers.%s in %s' % (name, cfg))
        return s['url'].rsplit('/mcp', 1)[0], dict(s.get('headers', {}))
    url, token = os.environ.get('SYS_AUTOPILOT_URL'), os.environ.get('SYS_AUTOPILOT_TOKEN')
    if not url or not token:
        sys.exit('set SYS_AUTOPILOT_MCP_CONFIG, or SYS_AUTOPILOT_URL and SYS_AUTOPILOT_TOKEN')
    return url.rstrip('/').rsplit('/mcp', 1)[0], {'Authorization': 'Bearer ' + token}


BASE, HEADERS = None, None
SESSION = None


def mcp(tool, args):
    """One tools/call on the server's MCP endpoint; the tool's text. A dropped connection (the server closes idle
    sessions) gets a new session and one more try."""
    global SESSION
    try:
        return mcp_once(tool, args)
    except (ConnectionError, urllib.error.URLError):
        SESSION = None
        return mcp_once(tool, args)


def mcp_once(tool, args):
    global SESSION

    def rpc(method, params, rid):
        global SESSION
        h = dict(HEADERS, **{'Content-Type': 'application/json', 'Accept': 'application/json, text/event-stream'})
        if SESSION:
            h['Mcp-Session-Id'] = SESSION
        body = {'jsonrpc': '2.0', 'method': method, 'params': params}
        if rid is not None:
            body['id'] = rid
        req = urllib.request.Request(BASE + '/mcp', data=json.dumps(body).encode(), headers=h, method='POST')
        with urllib.request.urlopen(req, timeout=600) as r:
            SESSION = r.headers.get('Mcp-Session-Id') or SESSION
            t = r.read().decode('utf-8', 'replace')
        if not t.strip():
            return None
        if t.lstrip().startswith(('data:', 'event:')):
            t = [l[5:] for l in t.splitlines() if l.startswith('data:')][-1]
        return json.loads(t)

    if SESSION is None:
        rpc('initialize', {'protocolVersion': '2025-03-26', 'capabilities': {},
                           'clientInfo': {'name': 'street12_deploy', 'version': '1'}}, 1)
        try:
            rpc('notifications/initialized', {}, None)
        except urllib.error.URLError:
            pass
    r = rpc('tools/call', {'name': tool, 'arguments': args}, 2)
    res = r.get('result', r)
    text = '\n'.join(c.get('text', '') for c in res.get('content', []) if c.get('type') == 'text')
    if res.get('isError'):
        raise RuntimeError('%s: %s' % (tool, text))
    return text


def check_writable(path):
    if not path.startswith(WRITABLE) or any(path.startswith(n) for n in NEVER) or '..' in path:
        sys.exit('refused: %s is not in the port\'s folders (or is GameData)' % path)


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def remote_hash(path):
    try:
        return json.loads(mcp('hash_file', {'path': path}))
    except RuntimeError:
        return None


def put(local, path):
    check_writable(path)
    data = open(local, 'rb').read()
    want = hashlib.sha256(data).hexdigest()
    url = BASE + '/files?' + urllib.parse.urlencode({'path': path})
    req = urllib.request.Request(url, data=data, method='PUT',
                                 headers=dict(HEADERS, **{'Content-Type': 'application/octet-stream'}))
    with urllib.request.urlopen(req, timeout=1800) as r:
        r.read()
    got = remote_hash(path)
    if not got or got.get('hash', '').lower() != want or got.get('size') != len(data):
        sys.exit('upload of %s to %s did not verify (local %s, console %s)' % (local, path, want, got))
    print('put %s -> %s: %d bytes, SHA-256 %s verified on the console' % (local, path, len(data), want))
    return want


def get(path, local):
    url = BASE + '/files?' + urllib.parse.urlencode({'path': path})
    h = hashlib.sha256()
    os.makedirs(os.path.dirname(os.path.abspath(local)), exist_ok=True)
    with urllib.request.urlopen(urllib.request.Request(url, headers=HEADERS), timeout=1800) as r, \
            open(local, 'wb') as f:
        for b in iter(lambda: r.read(1 << 20), b''):
            h.update(b)
            f.write(b)
    want = remote_hash(path)
    ok = want and want.get('hash', '').lower() == h.hexdigest()
    print('get %s -> %s: SHA-256 %s %s' % (path, local, h.hexdigest(), 'verified' if ok else 'NOT VERIFIED'))
    if not ok:
        sys.exit(1)
    return h.hexdigest()


def listing(path):
    try:
        return json.loads(mcp('list_directory', {'path': path}))['entries']
    except RuntimeError:
        return None


def cmd_status(a):
    for e in listing(INSTALL) or []:
        print('%-28s %-4s %12s' % (e['name'], e['type'], e.get('size', '')))
    h = remote_hash(INSTALL + '/street12-nx.nro')
    print('street12-nx.nro SHA-256', h and h['hash'])


def cmd_backup(a):
    os.makedirs(a.out, exist_ok=True)
    manifest = {}
    names = [e['name'] for e in listing(INSTALL) or [] if e['type'] == 'file']
    for n in names:
        if n.endswith(('.nro', '.toml', '.png', '.bin', '.idx')):
            manifest[n] = get(INSTALL + '/' + n, os.path.join(a.out, n))

    def walk(path, rel):
        for e in listing(path) or []:
            p, r = path + '/' + e['name'], rel + '/' + e['name']
            if e['type'] == 'dir':
                walk(p, r)
            else:
                manifest[r.lstrip('/')] = get(p, os.path.join(a.out, *r.lstrip('/').split('/')))

    walk(INSTALL + '/street12-nx', 'street12-nx')
    with open(os.path.join(a.out, 'sha256.json'), 'w', encoding='utf-8') as f:
        json.dump(manifest, f, indent=1)
    print('backup: %d files in %s' % (len(manifest), a.out))


def cmd_deploy(a):
    plan = [(a.nro, INSTALL + '/street12-nx.nro')]
    if a.toml:
        plan.append((a.toml, INSTALL + '/street12-nx.toml'))
    if a.cache:
        plan.append((a.cache, INSTALL + '/deko3d_shaders.bin'))
    for local, path in plan:
        cur = remote_hash(path)
        print('%s: installed %s; new %s' % (path, cur and cur['hash'], sha256_file(local)))
    if not a.yes:
        sys.exit('dry run: add --yes to install (run backup first)')
    for local, path in plan:
        put(local, path + '.new')  # verified before the installed file is touched
    for local, path in plan:
        put(local, path)
        mcp('delete_file', {'path': path + '.new'})
    print('installed; start the game from its HOME Menu icon')


def main():
    global BASE, HEADERS
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    sub.add_parser('status')
    b = sub.add_parser('backup')
    b.add_argument('out')
    d = sub.add_parser('deploy')
    d.add_argument('--nro', required=True)
    d.add_argument('--toml')
    d.add_argument('--cache')
    d.add_argument('--yes', action='store_true')
    p = sub.add_parser('put')
    p.add_argument('local')
    p.add_argument('path')
    g = sub.add_parser('get')
    g.add_argument('path')
    g.add_argument('local')
    h = sub.add_parser('hash')
    h.add_argument('path')
    a = ap.parse_args()
    BASE, HEADERS = server()
    if a.cmd == 'status':
        cmd_status(a)
    elif a.cmd == 'backup':
        cmd_backup(a)
    elif a.cmd == 'deploy':
        cmd_deploy(a)
    elif a.cmd == 'put':
        put(a.local, a.path)
    elif a.cmd == 'get':
        get(a.path, a.local)
    elif a.cmd == 'hash':
        print(remote_hash(a.path))


if __name__ == '__main__':
    try:
        main()
    except urllib.error.HTTPError as e:
        sys.exit('HTTP %d: %s' % (e.code, e.read(300).decode('utf-8', 'replace')))
