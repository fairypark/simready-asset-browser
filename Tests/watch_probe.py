"""Launch only the local Shipping fixture. Observe sockets owned by this PID until it exits."""
import argparse
import ctypes as ct
import ipaddress
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import time


# Microsoft IP Helper, MIB_*ROW_OWNER_PID tables. Only counts for the newly
# launched game are retained. No endpoint is contacted and no policy is edited.
def snapshot(api, pid):
    seen = dict(tcp=0, udp=0, non_loopback=0)
    # Table class TCP_TABLE_OWNER_PID_LISTENER (3) / UDP_TABLE_OWNER_PID (1).
    # Each tuple specifies AF, row width, offset of owner PID and address.
    for proto, get, category, family, width, owner, addr in (
        ("tcp", api.GetExtendedTcpTable, 3, 2, 24, 20, 4),
        ("tcp", api.GetExtendedTcpTable, 3, 23, 56, 52, 0),
        ("udp", api.GetExtendedUdpTable, 1, 2, 12, 8, 0),
        ("udp", api.GetExtendedUdpTable, 1, 23, 28, 24, 0),
    ):
        size = ct.c_uint32(16384)
        for attempt in range(4):
            buf = ct.create_string_buffer(size.value)
            error = get(buf, ct.byref(size), 0, family, category, 0)
            if error != 122:  # table may have grown, retry ERROR_INSUFFICIENT_BUFFER
                break
        if error:
            raise ct.WinError(error)
        count, = struct.unpack_from("<I", buf)
        if count*width + 4 > len(buf):
            raise ValueError("Unexpected network table layout")
        for row in range(count):
            base = 4 + width*row
            if struct.unpack_from("<I", buf, base+owner)[0] != pid:
                continue
            length = 4 if family == 2 else 16
            local = ipaddress.ip_address(buf[base+addr:base+addr+length])
            seen[proto] += 1
            seen["non_loopback"] += int(not local.is_loopback)
    return seen


def run(root, case):
    if os.name != "nt" or not re.fullmatch(r"SRPlay[a-f0-9]{8}", root.name):
        raise ValueError("Expected the isolated Windows game")
    if root.resolve() != (Path(os.environ["TEMP"]).resolve() / root.name):
        raise ValueError("Only the new TEMP project is valid")
    cwd = root / "Drop/Windows"
    exe = cwd / "SRProbe/Binaries/Win64/SRProbe-Win64-Shipping.exe"
    if not exe.is_file() or exe.resolve() != exe or not (root/"SRProbe.uproject").is_file():
        raise ValueError("Missing Shipping build or unexpected path")
    target = json.loads((root/"Binaries/Win64/SRProbe-Win64-Shipping.target").read_bytes())
    if (target["TargetName"], target["Platform"], target["Configuration"], target["TargetType"]) != (
            "SRProbe", "Win64", "Shipping", "Game") or {"UdpMessaging","TcpMessaging"} & set(target["BuildPlugins"]):
        raise ValueError("Only run the isolated Shipping game without network messaging")
    out = root / "Reports" / case
    if out.resolve() != out:
        raise ValueError("Unexpected report path")
    out.mkdir()
    args = [str(exe), "-RenderOffscreen", "-windowed", "-ResX=1280", "-ResY=720",
            "-d3d12" if case.startswith("d3d12") else "-d3d11", "-NoSound", "-NoSplash",
            "-NoTraceServer", "-unattended", "-language=en", "-NoVSync", "-NoSaveConfig",
            "-NoScreenMessages", "-NoCrashDialog", "-NoSteam", "-SRCase=" + case]
    api = ct.WinDLL("iphlpapi.dll", winmode=0x800)  # LOAD_LIBRARY_SEARCH_SYSTEM32
    snapshot(api, os.getpid())  # fail before launch if monitoring is unavailable
    start = subprocess.STARTUPINFO()
    start.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    start.wShowWindow = subprocess.SW_HIDE
    worst = dict(tcp=0, udp=0, non_loopback=0)
    began = time.monotonic()
    samples = 0
    with subprocess.Popen(args, cwd=cwd, startupinfo=start, creationflags=subprocess.CREATE_NO_WINDOW) as game:
        try:
            while game.poll() is None:
                row = snapshot(api, game.pid)
                for k in worst:
                    worst[k] = max(worst[k], row[k])
                samples += 1
                if time.monotonic() - began > 180:
                    raise TimeoutError("Test game did not exit")
                time.sleep(0.02)
        except BaseException:
            if game.poll() is None:
                game.terminate()  # only the child started above
            raise
    result = dict(exit_code=game.returncode, samples=samples, max_tcp_listeners=worst["tcp"],
                  max_udp_endpoints=worst["udp"], max_non_loopback=worst["non_loopback"],
                  elapsed_seconds=round(time.monotonic()-began, 3))
    (out/"network.json").write_text(json.dumps(result, indent=2)+"\n", encoding="utf8")
    print(case, result)
    if game.returncode or samples < 3 or not (out/"metrics.txt").is_file() or worst["non_loopback"]:
        raise RuntimeError("Inspect this test run before launching any further cases")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path)
    parser.add_argument("case", choices=("d3d11-60","d3d11-30","d3d11-120","d3d12-60","slide","impulse"))
    args = parser.parse_args()
    run(args.project, args.case)
