"""Opens a page for tapping out where the thumps in the music should land.

    python tools/music_marker.py           then open http://localhost:8765

The page plays a song without its thumps, with live ones in their place. Everything saves as you go to
tools/markers. Needs what make_music.py needs.
"""
import json
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Lock
from urllib.parse import parse_qs, urlsplit

import soundfile

import make_music

PORT = 8765
TITLES = {"main": "Main theme", "battle": "Battle music", "victory": "Victory music"}
TOOLS = Path(__file__).resolve().parent
PAGE = TOOLS / "music_marker.html"
LARGEST_SAVE = 1 << 20
RENDERING = Lock()


def saved_path(song):
    return make_music.MARKERS / (song + ".json")


def build_audio(song):
    """Renders a song without its thumps, unless that has been done since it last changed."""
    path = TOOLS.parent / "build" / "marker" / (song + ".ogg")
    newest = max((TOOLS / name).stat().st_mtime for name in ("make_music.py", "make_sounds.py"))
    with RENDERING:
        if not path.exists() or path.stat().st_mtime < newest:
            print(f"Rendering {song} without its thumps...", flush=True)
            x = make_music.build(*make_music.SONGS[song])
            path.parent.mkdir(parents=True, exist_ok=True)
            with soundfile.SoundFile(path, "w", make_music.OUT_RATE, 2, format="OGG", subtype="VORBIS") as out:
                for start in range(0, len(x), make_music.OUT_RATE):
                    out.write(x[start:start + make_music.OUT_RATE])
        return path.read_bytes()


def describe(song):
    """What the page needs to know about the song, with anything saved before."""
    tempo, parts, _, intro, _ = make_music.SONGS[song]
    sections, roots = [], []
    for name, shift, bars in parts:
        sections.append({"name": name.replace("_", " ").capitalize(), "bar": len(roots), "bars": len(bars)})
        for chord, _ in bars:
            root = 24 + (make_music.chord_of(chord)[0] + shift) % 12
            roots.append(root + 12 if root < 29 else root)
    return {"song": song, "titles": TITLES, "tempo": tempo, "intro": intro, "sections": sections, "roots": roots, "saved": make_music.read_markers(song)}


class Handler(BaseHTTPRequestHandler):
    def reply(self, status, kind, body):
        self.send_response(status)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = urlsplit(self.path).path
        song = parse_qs(urlsplit(self.path).query).get("song", ["battle"])[0]
        if song not in TITLES:
            self.reply(404, "text/plain", b"No such song")
            return
        if path == "/":
            self.reply(200, "text/html; charset=utf-8", PAGE.read_bytes())
        elif path == "/song.json":
            self.reply(200, "application/json", json.dumps(describe(song)).encode())
        elif path == "/song.ogg":
            self.reply(200, "audio/ogg", build_audio(song))
        else:
            self.reply(404, "text/plain", b"Not found")

    def do_POST(self):
        size = int(self.headers.get("Content-Length", 0))
        # Asking for JSON keeps other websites from saving over the file
        if self.path != "/save" or size > LARGEST_SAVE or self.headers.get("Content-Type") != "application/json":
            self.reply(400, "text/plain", b"Bad request")
            return
        try:
            data = json.loads(self.rfile.read(size))
        except ValueError:
            self.reply(400, "text/plain", b"Not JSON")
            return
        if not isinstance(data, dict) or data.get("song") not in TITLES:
            self.reply(400, "text/plain", b"No such song")
            return
        path = saved_path(data["song"])
        path.parent.mkdir(exist_ok=True)
        fresh = path.with_suffix(".tmp")
        fresh.write_text(json.dumps(data, indent=1) + "\n", encoding="utf-8")
        fresh.replace(path)
        self.reply(200, "application/json", b"{}")

    def log_message(self, *_):
        pass


def main():
    print(f"Open http://localhost:{PORT}")
    sys.stdout.flush()
    ThreadingHTTPServer(("127.0.0.1", PORT), Handler).serve_forever()


if __name__ == "__main__":
    main()
