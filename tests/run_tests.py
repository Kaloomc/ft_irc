#!/usr/bin/env python3
"""make stub && python3 tests/run_tests.py [--valgrind]"""
import os
import signal
import socket
import struct
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.path.join(ROOT, "ircserv_stub")
PORT = 6789
VALGRIND = "--valgrind" in sys.argv
results = []


def check(name, ok, detail=""):
    results.append(ok)
    print(("  OK   " if ok else "  FAIL ") + name + (("  -> " + detail) if detail and not ok else ""))


def connect():
    s = socket.create_connection(("127.0.0.1", PORT), timeout=3)
    return s


def recv_until(s, token, timeout=3.0):
    s.settimeout(timeout)
    data = b""
    end = time.time() + timeout
    while token not in data and time.time() < end:
        try:
            chunk = s.recv(65536)
        except socket.timeout:
            break
        if not chunk:
            break
        data += chunk
    return data


def is_closed(s, timeout=2.0):
    s.settimeout(timeout)
    try:
        while True:
            d = s.recv(65536)
            if not d:
                return True
    except (ConnectionResetError, BrokenPipeError):
        return True
    except socket.timeout:
        return False


def start_server(args=None):
    cmd = [BIN, str(PORT), "pass"] if args is None else [BIN] + args
    if VALGRIND and args is None:
        cmd = ["valgrind", "--leak-check=full", "--show-leak-kinds=all",
               "--track-fds=yes", "--error-exitcode=42",
               "--log-file=/tmp/ircserv_valgrind.log"] + cmd
    # stdout -> /dev/null (pipe plein)
    p = subprocess.Popen(cmd, stdout=subprocess.DEVNULL,
                         stderr=subprocess.PIPE if args is not None else subprocess.DEVNULL)
    if args is None:
        for _ in range(100):
            try:
                socket.create_connection(("127.0.0.1", PORT), timeout=0.2).close()
                break
            except OSError:
                time.sleep(0.1)
    return p


print("== Arguments du main")
for args, label in [([], "sans argument"), (["abc", "p"], "port non numérique"),
                    (["0", "p"], "port 0"), (["70000", "p"], "port > 65535"),
                    (["12ab", "p"], "port '12ab'"), (["6667", ""], "mot de passe vide"),
                    (["6667"], "un seul argument")]:
    p = start_server(args)
    out, err = p.communicate(timeout=5)
    check(label + " -> refusé (code 1)", p.returncode == 1, "code %s" % p.returncode)

srv = start_server()
p2 = start_server([str(PORT), "pass"])
out, err = p2.communicate(timeout=5)
check("port déjà utilisé -> erreur propre", p2.returncode == 1 and b"bind" in err, err.decode())

print("== Lecture / écriture")
c = connect()
c.sendall(b"hello\r\n")
check("echo simple", b"ECHO hello\r\n" in recv_until(c, b"\n"))

c.sendall(b"a\r\nb\nc\r\n")
d = recv_until(c, b"ECHO c")
check("plusieurs commandes dans un seul paquet", d == b"ECHO a\r\nECHO b\r\nECHO c\r\n", repr(d))

for part in [b"com", b"ma", b"nd\r", b"\n"]:     # nc + Ctrl+D
    c.sendall(part)
    time.sleep(0.15)
d = recv_until(c, b"\n")
check("commande en paquets partiels (nc + Ctrl+D)", d == b"ECHO command\r\n", repr(d))

c.sendall(b"\r\n\n")
c.sendall(b"after\r\n")
check("lignes vides ignorées", recv_until(c, b"\n") == b"ECHO after\r\n")

print("== Déconnexions")
q = connect()
q.sendall(b"QUIT\r\nhello\r\n")
d = recv_until(q, b"\n")
check("QUIT : message envoyé avant fermeture", b"ERROR :Closing link" in d, repr(d))
check("QUIT : connexion fermée, commandes suivantes ignorées", is_closed(q) and b"ECHO" not in d)
q.close()

# RST
r = connect()
r.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
r.sendall(b"FLOOD 1000\r\n")
r.close()

# demi-ligne
h = connect()
h.sendall(b"half a line")
h.close()

# ligne > 4096
g = connect()
try:
    g.sendall(b"x" * 10000)
except OSError:
    pass
check("ligne > 4096 octets sans \\n -> client déconnecté", is_closed(g))
g.close()

socks = [connect() for _ in range(200)]
for s in socks:
    s.close()
time.sleep(0.3)
c.sendall(b"still alive\r\n")
check("serveur vivant après RST, demi-ligne, 200 connexions", b"ECHO still alive" in recv_until(c, b"\n"))

print("== Envoi différé (POLLOUT)")
slow = connect()
slow.sendall(b"FLOOD 100000\r\n")         # ~6.2 Mo, send partiels
time.sleep(0.5)
t = time.time()
c.sendall(b"ping during flood\r\n")
d = recv_until(c, b"\n")
check("le serveur ne bloque pas pendant qu'un client ne lit pas",
      b"ECHO ping during flood" in d and time.time() - t < (5 if VALGRIND else 1), repr(d))

other = connect()
for i in range(200):
    c.sendall(b"BCAST msg %d\r\n" % i)
d = recv_until(other, b"msg 199\r\n")
check("broadcast de 200 messages reçu en entier par un autre client", d.count(b"\r\n") == 200)

# BCAST après FLOOD END
d = recv_until(slow, b"msg 199\r\n", timeout=10)
flood_part, _, bcast_part = d.partition(b"FLOOD END\r\n")
flood = flood_part.split(b"\r\n")[:-1]
ok = (len(flood) == 100000
      and all(flood[i] == b"line %d " % i + b"x" * 50 for i in range(100000))
      and bcast_part == b"".join(b"msg %d\r\n" % i for i in range(200)))
check("le client lent reçoit tout, dans l'ordre (%d octets)" % len(d), ok)
slow.close()
other.close()

# client qui ne lit jamais
zombie = connect()
zombie.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
time.sleep(0.1)
big = b"BCAST " + b"y" * 400 + b"\r\n"
for i in range(2000):
    c.sendall(big)
c.sendall(b"after zombie\r\n")
check("broadcast massif vers un client qui ne lit pas : pas de blocage",
      b"ECHO after zombie" in recv_until(c, b"ECHO after zombie", timeout=5))
zombie.close()
c.close()

print("== Arrêt du serveur")
stay = connect()
stay.sendall(b"partial")
time.sleep(0.2)
srv.send_signal(signal.SIGINT)
try:
    srv.wait(timeout=20 if VALGRIND else 5)
    check("Ctrl+C (SIGINT) : arrêt propre, code 0", srv.returncode == 0, "code %s" % srv.returncode)
except subprocess.TimeoutExpired:
    srv.kill()
    check("Ctrl+C (SIGINT) : arrêt propre", False, "le serveur ne s'arrête pas")
stay.close()

if VALGRIND:
    log = open("/tmp/ircserv_valgrind.log").read()
    leak_ok = "All heap blocks were freed" in log and "ERROR SUMMARY: 0 errors" in log
    check("valgrind : 0 fuite, 0 erreur", leak_ok, "voir /tmp/ircserv_valgrind.log")
    fds = [l for l in log.splitlines() if "Open file descriptor" in l]
    check("valgrind : aucun socket laissé ouvert", not any("socket" in l for l in fds), "\n".join(fds))

print("\n%d/%d tests OK" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
