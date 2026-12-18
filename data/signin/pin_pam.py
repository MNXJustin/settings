#!/usr/bin/python3 -IS
"""pam_exec helper for the Raye PIN (pam-configs/raye-pin). Exit 0 only
when raye-signind says the PIN is right; every other case exits 1, and PAM
goes on to check the same text as the password."""
import json
import os
import socket
import sys

SOCKET = "/run/raye-signin/socket"
SERVICES = ("sddm", "kde")


def ask_service(req, path=SOCKET, timeout=5.0):
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as s:
        s.settimeout(timeout)
        s.connect(path)
        s.sendall(json.dumps(req).encode("utf-8") + b"\n")
        data = b""
        while not data.endswith(b"\n") and len(data) < 4096:
            chunk = s.recv(4096)
            if not chunk:
                break
            data += chunk
    return json.loads(data.decode("utf-8"))


def decide(env, token, ask):
    if env.get("PAM_TYPE") != "auth" or env.get("PAM_SERVICE") not in SERVICES:
        return 1
    pin = token[:-1] if token.endswith(b"\x00") else token
    if not 4 <= len(pin) <= 12 or not pin.isdigit():
        return 1
    try:
        answer = ask({"op": "verify-pin", "user": env.get("PAM_USER", ""), "pin": pin.decode("ascii")})
    except Exception:
        return 1
    return 0 if isinstance(answer, dict) and answer.get("ok") is True else 1


if __name__ == "__main__":
    sys.exit(decide(os.environ, sys.stdin.buffer.read(64), ask_service))
