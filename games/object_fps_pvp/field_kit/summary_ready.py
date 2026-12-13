"""Object_FPS_PVP's own section of a field session summary (session.py loads it): every press on the room's ready
button in a client run and whether the UI action and the Gateway call followed (U, the 2026-11-26 report that the
room owner sometimes could not press ready). Reading only; the verdict words name what the log shows."""
import re

READY_PRESS = re.compile(r"mouse: pressed .*hits 'ready' of canvas 'room'")
ROOM_PRESS = re.compile(r"mouse: pressed .*\(room\)$")
FOLLOWING = 8


def chains(lines):
    """lines: one output's lines in order, each {"line", "time", "text", ...}. What follows a press is read up to the
    next press, at most FOLLOWING lines."""
    found = []
    for index, entry in enumerate(lines):
        text = entry["text"]
        if not ROOM_PRESS.search(text):
            continue
        ready = bool(READY_PRESS.search(text))
        if not ready and "hits nothing" not in text:
            continue
        after = []
        for following in lines[index + 1:index + 1 + FOLLOWING]:
            if "mouse: pressed" in following["text"]:
                break
            after.append(following["text"])
        action = next((t for t in after if "ui: pvp.ready" in t), None)
        call = next((t for t in after if "/ready (ready)" in t), None)
        if not ready:
            verdict = "a press in the room that hit nothing"
        elif action is None:
            verdict = "BROKEN: the press hit ready but no ui: pvp.ready followed"
        elif call is None:
            verdict = f"BROKEN: ui: pvp.ready but no POST .../ready within {FOLLOWING} lines"
        else:
            verdict = "ok"
        found.append(f"{entry['time'] or '?'}  {entry['stream']}:{entry['line']}: {verdict}"
                     + (f"  [{call.split('-> ')[-1]}]" if call else ""))
    return found


def sections(run, lines):
    by_stream = {}
    for entry in lines:
        by_stream.setdefault(entry["stream"], []).append(entry)
    found = [item for stream in sorted(by_stream) for item in chains(by_stream[stream])]
    return [("ready presses (U)", found)] if found else []
