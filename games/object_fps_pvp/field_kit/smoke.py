"""Object_FPS_PVP field kit smoke check (macOS, Linux): one player through the Gateway with HTTP only (protocol v1),
then the started Match must be told to players at ADVERTISE and listen on UDP on every interface.

    python3 -I smoke.py ADVERTISE MAP [GATEWAY_HOST]

The steps go to stderr; the last line on stdout is SMOKE OK or SMOKE FAILED: why. The Match ends by itself once
nobody has come for 60 s. GATEWAY_HOST (default ADVERTISE): 127.0.0.1 checks this machine alone.
"""
import json
import secrets
import subprocess
import sys
import time
import urllib.error
import urllib.request


def main() -> int:
    advertise, map_id = sys.argv[1], sys.argv[2]
    base = f"http://{sys.argv[3] if len(sys.argv) > 3 else advertise}:7700"
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    token = None

    def call(method, target, body=None):
        headers = {"Content-Type": "application/json"}
        if token:
            headers["Authorization"] = f"Bearer {token}"
        if method == "POST" and target != "/v1/session":
            headers["Idempotency-Key"] = secrets.token_hex(16)
        data = None if body is None else json.dumps(body).encode()
        request = urllib.request.Request(base + target, data=data, method=method, headers=headers)
        try:
            with opener.open(request, timeout=15) as answer:
                text = answer.read().decode()
        except urllib.error.HTTPError as error:
            raise SystemExit(f"SMOKE FAILED: {method} {target} -> HTTP {error.code} {error.read().decode()}")
        except OSError as error:
            raise SystemExit(f"SMOKE FAILED: {method} {target} -> {error}")
        print(f"{method} {target} -> {text}", file=sys.stderr)
        return json.loads(text)

    session = call("POST", "/v1/session", {"deviceId": "field-kit-smoke-" + secrets.token_hex(16)})
    token = session["sessionToken"]
    room = call("POST", "/v1/rooms", {"team_rules": "survival", "map": map_id})
    target = f"/v1/rooms/{room['id']}"
    call("POST", target + "/ready", {"ready": True})
    started = call("POST", target + "/start")
    connect = started.get("connect") or call("GET", target).get("connect")
    if not connect:
        print("SMOKE FAILED: the started room has no connect")
        return 1
    host, _, port = connect["server"].rpartition(":")
    call("POST", target + "/leave")
    if host != advertise:
        print(f"SMOKE FAILED: players are told {connect['server']}, not {advertise} (the services' --advertise)")
        return 1
    listening = ""
    for _ in range(60):
        listening = subprocess.run(["lsof", "-nP", f"-iUDP:{port}"], capture_output=True, text=True).stdout
        if listening:
            break
        time.sleep(0.5)
    print(listening, file=sys.stderr)
    if not listening:
        print(f"SMOKE FAILED: nothing listens on UDP {port}")
        return 1
    if f"*:{port}" not in listening:
        print(f"SMOKE FAILED: the Match on UDP {port} does not listen on every interface")
        return 1
    print(f"SMOKE OK: connect {connect['server']}, the Match listens on UDP *:{port}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
