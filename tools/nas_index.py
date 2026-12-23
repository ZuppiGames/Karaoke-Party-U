"""Publish a static Zuppi library index. No running service beyond ordinary HTTP."""
import argparse
import hashlib
from pathlib import Path
import zlib


def leaf(value):
    if (not value or len(value.encode()) >= 256 or value.startswith(".")
            or value.endswith((" ", ".")) or any(ord(c) < 32 or c in '/\\:*?"<>|' for c in value)):
        raise ValueError(f"Unsupported file or directory name {value!r}")
    return value


def metadata(value):
    return " ".join(value.split()).encode()[:127].decode("utf8", errors="ignore") or "-"


def describe(path):
    size = path.stat().st_size
    if not 0 < size <= 512 * 1024**2:
        raise ValueError(f"Empty or oversized file {path}")
    crc = 0
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(256 * 1024), b""):
            crc = zlib.crc32(chunk, crc)
    return f"{leaf(path.name)}|{size}|{crc:08x}"


def entry(folder):
    files = {}
    for path in sorted(folder.iterdir(), key=lambda f: f.name.casefold()):
        if path.is_symlink() or not path.is_file() or path.name.startswith("."):
            continue
        key = path.name.casefold()
        if key in files:
            raise ValueError(f"Ambiguous filename {path}")
        files[key] = path
    chart = next((f for k, f in files.items() if k.endswith(".txt")), None)
    if not chart:
        return None
    if chart.stat().st_size > 2 * 1024**2:
        raise ValueError(f"Oversized chart {chart}")
    tags = {}
    for line in chart.read_text(encoding="utf-8-sig").splitlines():
        if not line:
            continue
        if not line.startswith("#"):
            break
        key, _, value = line[1:].partition(":")
        key = key.upper()
        tags["AUDIO" if key == "MP3" else key] = value.strip()
    if not tags.get("AUDIO"):
        raise ValueError(f"No audio tag in {chart}")
    assets = [chart]
    cover = "-"
    for key in ("AUDIO", "COVER", "VIDEO", "BACKGROUND"):
        name = tags.get(key)
        if not name:
            continue
        file = files.get(leaf(name).casefold())
        if not file or file == chart:
            raise ValueError(f"Invalid {key} in {chart}: {name}")
        if key == "COVER":
            cover = file.name
            if len(cover.encode()) >= 128 or cover == "-":
                raise ValueError(f"Unsupported cover {file}")
        if file not in assets:
            assets.append(file)
    if not tags.get("BACKGROUND"):
        bg = next((f for k, f in files.items() if "[bg]" in k and
                   k.endswith((".jpg", ".jpeg", ".png"))), None)
        if bg and bg not in assets:
            assets.append(bg)
    fields = [leaf(folder.name), metadata(tags.get("TITLE") or folder.name),
              metadata(tags.get("ARTIST", "")), cover, *map(describe, assets)]
    row = "\t".join(fields)
    return hashlib.sha256(row.encode()).hexdigest() + "\t" + row + "\n"


def publish(root):
    rows = {}
    for d in sorted(root.iterdir(), key=lambda f: f.name.casefold()):
        if d.is_symlink() or not d.is_dir() or d.name.startswith("."):
            continue
        row = entry(d)
        if row:
            key = d.name.casefold()
            if key in rows:
                raise ValueError(f"Ambiguous song folder {d}")
            rows[key] = row
    data = (f"ZUPPI1\t{len(rows)}\n" + "".join(rows.values())).encode()
    if len(rows) > 500 or len(data) > 2 * 1024**2:
        raise ValueError("Library exceeds Zuppi catalogue limits")
    tmp = root / ".songs.tsv.tmp"
    tmp.write_bytes(data)
    tmp.replace(root / "songs.tsv")
    return len(rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    print(f"Published {publish(parser.parse_args().library)} songs")
