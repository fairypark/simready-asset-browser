"""SimReady Browser protocol v1. Runs under Unreal's isolated Win64 CPython."""
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
from urllib.request import HTTPRedirectHandler, ProxyHandler, Request, build_opener
from urllib.parse import quote, urlsplit
from urllib.error import HTTPError
import hashlib
import http.client
import json
import msvcrt
import os
import re
import shutil
import sys
import tempfile
import time

INDEX = "https://raw.githubusercontent.com/NVIDIA-Omniverse/simready-central/main/"
DATA = "nvidia/simready-assets"
HF = "https://huggingface.co/datasets/" + DATA + "/"
PKG = "com.nvidia.simready.packaging.json"
BOM = "com.nvidia.simready.packaging.bom.json"
ROOT = "com.nvidia.simready.root_usds.json"
LICENSES = {"CC-BY-4.0": "https://creativecommons.org/licenses/by/4.0/",
            "CC0-1.0": "https://creativecommons.org/publicdomain/zero/1.0/"}
M = 1024 * 1024
PAGE = 8  # Original paged request kept for v1 clients.
WINDOW = 16
USD = {".usd", ".usda", ".usdc"}
FORMATS = USD | {".mdl", ".exr", ".png", ".jpg", ".jpeg", ".tga", ".hdr", ".tif", ".tiff", ".bmp"}
ENTRY = re.compile(re.escape(HF) + r"resolve/([a-f0-9]{40})/([a-zA-Z0-9_][-a-zA-Z0-9_.]{0,109})/" + re.escape(PKG))


class Error(Exception):
    pass


def check(test, detail):
    if not test:
        raise Error(detail)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def safe(name):
    check(isinstance(name, str) and len(name) <= 210, "Invalid path length")
    for bit in name.split("/"):
        check(re.fullmatch(r"[A-Za-z0-9_+@.() -]{1,120}", bit) and
              not bit.endswith((".", " ")) and not os.path.isreserved(bit), "Unsafe package path")
    return name


def local(root, name):
    p = root / safe(name)
    for part in (p, *p.parents):
        check(not part.is_symlink() and not part.is_junction(), "Cache links not supported")
    check(len(str(p)) < 254, "Choose a shorter local SSD cache path")
    return p


def atomic(path, data):
    path.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        tmp = Path(f.name)
        try:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
            f.close()
            os.replace(tmp, path)
        finally:
            f.close()
            tmp.unlink(missing_ok=True)


def valid(path, size, digest):
    if not path.is_file() or path.stat().st_size != size:
        return False
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest() == digest


class StrictRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        dst = urlsplit(newurl)
        check(dst.scheme == "https" and dst.username is None and dst.password is None and dst.port in (None, 443)
              and dst.hostname in {"huggingface.co", "cdn-lfs.huggingface.co", "cdn-lfs.hf.co",
                                   "us.aws.cdn.hf.co", "eu.aws.cdn.hf.co",
                                   "cas-bridge.xethub.hf.co", "cdn-lfs-us-1.hf.co"},
              "Unexpected redirect")
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def download(url, limit, dest, digest=None):
    """Only publish completed files. Keep partial payloads for Range retries."""
    check(url.startswith((INDEX, HF)), "Invalid origin")
    dest.parent.mkdir(parents=True, exist_ok=True)
    tmp = local(dest.parent, dest.name + ".part")
    if tmp.exists():
        check(tmp.is_file() and tmp.stat().st_nlink == 1, "Unsafe partial download")
    for attempt in range(3):
        try:
            if digest and valid(tmp, limit, digest):
                os.replace(tmp, dest)
                return
            start = tmp.stat().st_size if digest and tmp.is_file() else 0
            if start >= limit:
                start = 0
            headers = {"Range": f"bytes={start}-"} if start else {}
            opener = build_opener(ProxyHandler({}), StrictRedirect())
            with opener.open(Request(url, headers=headers), timeout=22) as r:
                if r.status == 200:
                    start = 0
                else:
                    check(start > 0 and r.status == 206 and r.headers.get("Content-Range") ==
                          f"bytes {start}-{limit-1}/{limit}", "Invalid range")
                left = limit - start
                length = getattr(r, "headers", {}).get("Content-Length")
                if isinstance(length, str):
                    check(length.isdecimal() and int(length) <= left, "Response exceeds size limit")
                with tmp.open("ab" if start else "wb") as f:
                    while chunk := r.read(min(131072, left + 1)):
                        left -= len(chunk)
                        check(left >= 0, "Response exceeds size limit")
                        f.write(chunk)
                    f.flush()
                    os.fsync(f.fileno())
                if isinstance(length, str) and limit - start - left != int(length):
                    raise OSError("Incomplete response")
                if not digest and left == limit:
                    raise OSError("Empty response")
            if digest and not valid(tmp, limit, digest):
                if not left:
                    tmp.unlink()
                raise OSError()
            os.replace(tmp, dest)
            return
        except HTTPError as exc:
            if exc.code == 416:
                tmp.unlink(missing_ok=True)
            if attempt == 2 or exc.code not in {408, 416, 429, 500, 502, 503, 504}:
                raise Error(f"Public server HTTP {exc.code}") from None
        except (OSError, http.client.HTTPException):
            if attempt == 2:
                raise Error("Network, disk or SHA-256 error. Retry to resume.") from None
        time.sleep(attempt + 1)


def parse_bom(doc):
    check(doc["format_version"] == "1.0" and 0 < len(doc["items"]) <= 1024, "Unsupported BOM")
    files, previews, seen = {}, {}, set()
    for obj in doc["items"]:
        n, size, h = safe(obj["relative_path"]), obj["size"], obj["hash"]["sha256"]
        check(n.lower() not in seen and type(size) is int and size >= 0 and
              re.fullmatch("[a-f0-9]{64}", h), "Invalid BOM entry")
        seen.add(n.lower())
        ext = Path(n).suffix.lower()
        if ".thumbs" in n.split("/"):
            if (ext == ".png" and 24 <= size <= 4*M and
                    ("_thumbnail" in n.lower() or n.lower().endswith((".usd.png", ".usda.png", ".usdc.png")))):
                previews[n] = size, h
        elif ext in FORMATS:
            files[n] = size, h
        else:
            check(ext in {".csv", ".json", ".txt", ".md"}, "Unsupported package file")
    return files, previews


def catalog(folder, refresh):
    def read(name):
        target = local(folder, name)
        if refresh or not target.exists() or time.time() - target.stat().st_mtime > 3600:
            download(INDEX + name, 6*M, target)
        return target.read_text(encoding="utf-8-sig")

    labels = {}

    def walk(nodes, path):
        for node in nodes:
            if isinstance(node, dict):
                for label, children in node.items():
                    walk(children, path + [label])
            elif isinstance(node, str):
                labels.setdefault(node, []).append(" / ".join(path))
    walk(json.loads(read("namespaces/nvidia.categories.json")), [])
    found = {}
    for line in read("submissions/" + DATA).splitlines():
        m = ENTRY.fullmatch(line.strip())
        if m:
            commit, name = m.groups()
            key = DATA + "/" + safe(name)
            pin = key + "@" + commit
            found[pin] = dict(pin=pin, name=name, commit=commit, source=m[0],
                              category=" | ".join(labels.get(key, [])) or "Unclassified",
                              key=sha(pin.encode())[:24])
    check(found, "Index format changed")
    return found


def inspect(item, folder, acquire=False, license_filter=""):
    base = item["source"].removesuffix(PKG)
    home = local(folder, "info/" + item["key"])

    def meta(n, refresh=False):
        p = local(home, n)
        if refresh or not p.is_file():
            download(base + n, 4*M, p)
        return p.read_bytes()

    pkg = json.loads(meta(PKG, acquire))
    check(pkg["format_version"] == "1.0", "Unsupported package version")
    expected = next((m["hash"]["sha256"] for m in pkg["metadata"] if m["name"] == BOM), "")
    body = meta(".metadata/" + BOM)
    if sha(body) != expected:
        body = meta(".metadata/" + BOM, True)
    check(sha(body) == expected, "BOM digest mismatch")
    files, previews = parse_bom(json.loads(body))
    lic = pkg.get("license") or "Unknown"
    check(isinstance(lic, str) and len(lic) <= 128 and lic.isprintable(), "Invalid license metadata")
    author = pkg.get("author") or "Unspecified"
    check(isinstance(author, str) and len(author) <= 2048 and author.isprintable()
          and author.strip(), "Invalid author metadata")
    size = sum(s for s, _ in files.values())
    item.update(license=lic, allowed=lic in LICENSES and size <= 64*M,
                publisher="NVIDIA", author=author,
                package_id=pkg["package_id"], size=size, bom_sha256=expected,
                cached=local(folder, "usd/" + item["key"] + "/receipt.json").is_file())
    if not acquire:
        if previews and matches_license(item, license_filter):
            # Some official packages only ship the .thumbs/256x256/*.usda.png form.
            # Keep the authored thumbnail first and never fall back to a texture map.
            n = min(previews, key=lambda name: ("_thumbnail" not in name.lower(), len(name), name))
            s, h = previews[n]
            p = local(home, "preview.png")
            try:
                if not valid(p, s, h):
                    download(base + quote(n), s, p, h)
                with p.open("rb") as stream:
                    hdr = stream.read(24)
                if hdr[:8] == b"\x89PNG\r\n\x1a\n" and all(0 < int.from_bytes(hdr[i:i+4], "big") <= 2048 for i in (16,20)):
                    item["preview"] = str(p)
                else:
                    item["preview_error"] = True
            except (Error, OSError):
                item["preview_error"] = True
        return item
    check(item["allowed"], "License excluded or package exceeds 64 MiB")
    roots = json.loads(meta(".metadata/" + ROOT, True))
    check(roots["format_version"] == "1.0" and len(roots["entries"]) == 1,
          "Expected one root USD")
    root = safe(roots["entries"][0])
    check(root in files and Path(root).suffix.lower() in USD, "Invalid root USD")
    notice = meta(".metadata/LICENSE.txt", True).decode("utf-8-sig")
    check(("Attribution 4.0 International" if lic == "CC-BY-4.0" else "CC0 1.0") in notice,
          "License text not recognized")
    return files, root, notice



def acquire(item, folder, shared, report):
    files, root, notice = inspect(item, folder, True)
    home = local(folder, "usd/" + item["key"])
    home.mkdir(parents=True, exist_ok=True)
    check(shutil.disk_usage(home).free >= item["size"] + 128*M, "Insufficient free space")
    advisor = shared / "assets" / DATA / item["commit"] / item["name"]
    groups = {}
    for n, (size, digest) in files.items():
        groups.setdefault((size, digest), []).append(n)

    def group(row):
        (size, digest), names = row
        source = None
        counts = [0, 0, 0, 0]
        for n in names:
            p = local(home, n)
            if valid(p, size, digest):
                counts[0] += 1
            else:
                if source is None and advisor.is_dir():
                    alt = local(advisor, n)
                    if valid(alt, size, digest):
                        source = alt
                if source:
                    data = source.read_bytes()
                    check(len(data) == size and sha(data) == digest, "Cache changed during copy")
                    atomic(p, data)
                    counts[1] += 1
                else:
                    download(item["source"].removesuffix(PKG) + quote(n), size, p, digest)
                    counts[2] += 1
                    counts[3] += size
            source = p
        return counts

    totals = [0, 0, 0, 0]
    with ThreadPoolExecutor(4) as pool:
        for i, counts in enumerate(pool.map(group, groups.items())):
            totals = list(map(sum,zip(totals,counts)))
            report(dict(progress=f"SHA-256   {i+1} / {len(groups)}"))
    check(all(valid(local(home, n), *spec) for n,spec in files.items()), "Final check failed")
    credit = dict(schema=1, pin=item["pin"], source=item["source"], package_id=item["package_id"],
                  publisher=item["publisher"], author=item["author"], license=item["license"],
                  license_url=LICENSES[item["license"]], notice=notice,
                  changes="USD to Unreal static mesh and materials. Review physics and shaders.",
                  bom_sha256=item["bom_sha256"], files=files, root=root)
    receipt = local(home, "receipt.json")
    atomic(receipt, json.dumps(credit, indent=2).encode())
    return dict(usd=str(local(home, root)), receipt=str(receipt), pin=item["pin"],
                reused=totals[0], copies=totals[1], fetched=totals[2], bytes=totals[3])


def usage(folder):
    # This runs in the isolated worker, never in the Slate thread. Do not
    # follow junctions, count Advisor files or include the active lock.
    size = count = 0
    pending = [folder]
    while pending:
        root = pending.pop()
        for p in root.iterdir():
            if p.is_symlink() or p.is_junction() or p == folder / "writer.lock":
                continue
            if p.is_dir():
                pending.append(p)
            elif p.is_file():
                size += p.stat().st_size
                count += 1
    return dict(folder=str(folder), bytes=size, count=count)


def matches_license(item, mode):
    if not mode:
        return True
    if mode == "Eligible":
        return item["allowed"]
    if mode == "Blocked":
        return not item["allowed"]
    return mode == item["license"]


def previews(req, index, folder, report):
    """Return only pinned records in the viewport request. No model paths or URLs from the client."""
    pins = req.get("pins")
    mode = req.get("license_filter", "")
    check(isinstance(pins, list) and 0 < len(pins) <= WINDOW and
          all(isinstance(p, str) and p in index for p in pins) and len(set(pins)) == len(pins),
          "Invalid preview window")
    check(mode in ("", "Eligible", "Blocked", *LICENSES), "Invalid license filter")

    def resolve(pin):
        item = dict(index[pin])
        try:
            return inspect(item, folder, license_filter=mode)
        except Exception as exc:
            # An individual provider failure must not discard other cards or allow import.
            item.pop("preview", None)
            item.update(license="Unknown", allowed=False,
                        error=str(exc) if isinstance(exc, Error) else "Metadata unavailable")
            return item

    # Cumulative, bounded snapshots let a reader skip an intermediate update.
    # Request order controls dispatch, while completion order drives presentation.
    rows = []
    last = 0
    with ThreadPoolExecutor(max_workers=6) as pool:
        for future in as_completed([pool.submit(resolve, p) for p in pins]):
            rows.append(future.result())
            now = time.monotonic()
            if report and len(rows) < len(pins) and (len(rows) == 1 or now-last >= .08):
                report(dict(items=list(rows), complete=False))
                last = now
    return dict(items=rows, complete=True)


def run(req, report):
    check(type(req.get("schema")) is int and req["schema"] == 1, "Incompatible provider version")
    check(req.get("action") in ("usage", "search", "index", "previews", "fetch"), "Unsupported request")
    base = Path(req.get("cache") or os.environ.get("SIMREADY_CACHE") or
                Path(os.environ["LOCALAPPDATA"]) / "SimReadyAdvisor")
    check(base.is_absolute() and not str(base).startswith("\\\\") and ".." not in base.parts,
          "Choose an absolute local cache")
    for p in (base, *base.parents):
        check(not (p / ".git").exists() and not list(p.glob("*.uproject")), "Cache must be outside projects")
    folder = local(base, "unreal-v1")
    folder.mkdir(parents=True, exist_ok=True)
    with local(folder, "writer.lock").open("a+b") as lock:
        # Allow the previous, canceled worker a short interval to release its OS lock.
        for attempt in range(11):
            try:
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
                break
            except OSError:
                if attempt == 10:
                    raise Error("Another browser is using this cache. Retry later.") from None
                time.sleep(.05)
        if req["action"] == "usage":
            return usage(folder)
        index = catalog(folder, req.get("refresh", False))
        if req["action"] == "previews":
            return previews(req, index, folder, report)
        if req["action"] == "fetch":
            check(req["pin"] in index, "No longer listed. Refresh search.")
            return acquire(index[req["pin"]], folder, base, report)
        check(req["action"] in ("search", "index"), "Unsupported request")
        words = req.get("query", "").lower().split()
        category = req.get("category", "").lower()
        favorites = req.get("favorites")
        matches = [i for i in index.values() if category in i["category"].lower()
                   and (favorites is None or i["pin"] in favorites)
                   and all(w in (i["name"]+" "+i["category"]).lower() for w in words)]
        matches.sort(key=lambda i: (not all(w in i["name"].lower() for w in words),i["name"].lower()))
        if req["action"] == "index":
            # No package, BOM, image or model I/O for this request.
            return dict(total=len(matches), indexed=len(index), items=[
                dict(pin=i["pin"], name=i["name"]) for i in matches])
        offset = max(0, int(req.get("page",0))) * PAGE
        batch = matches[offset:offset+PAGE]

        def get(item):
            try:
                return inspect(item, folder)
            except Exception as exc:
                item.update(license="Unknown", allowed=False,
                            error=str(exc) if isinstance(exc,Error) else "Metadata unavailable")
                return item

        with ThreadPoolExecutor(4) as pool:
            rows = list(pool.map(get, batch))
        return dict(total=len(matches), indexed=len(index), more=len(matches)>offset+PAGE, items=rows)


if __name__ == "__main__":
    output = Path(sys.argv[2])

    def emit(result):
        body = json.dumps(dict(result, schema=1), separators=(",", ":")).encode()
        for attempt in range(8):
            try:
                atomic(output, body)
                break
            except PermissionError:
                if attempt == 7:
                    raise
                time.sleep(.01)

    try:
        emit(run(json.loads(Path(sys.argv[1]).read_text(encoding="utf-8-sig")),emit))
    except Exception as err:
        emit({"error":str(err) if isinstance(err,Error) else "Provider error: "+type(err).__name__})
        sys.exit(1)
