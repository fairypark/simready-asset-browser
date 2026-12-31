"""Exercise socket-table parsing without opening ports or requiring Windows."""
from pathlib import Path
import ipaddress
import runpy
import struct
import unittest


snapshot = runpy.run_path(str(Path(__file__).resolve().with_name("watch_probe.py")))["snapshot"]


class Tables:
    """Mock IP Helper data with both a matching PID and unrelated rows."""
    def __init__(self, wildcard):
        self.wildcard = wildcard

    def fill(self, buf, width, owner, addr, ipv4):
        ip = ("0.0.0.0" if ipv4 else "::") if self.wildcard else ("127.0.0.1" if ipv4 else "::1")
        encoded = ipaddress.ip_address(ip).packed
        struct.pack_into("<I", buf, 0, 2)
        for i, pid in enumerate((333, 444)):
            start = 4+width*i
            struct.pack_into("<I", buf, start+owner, pid)
            buf[start+addr:start+addr+len(encoded)] = encoded if i else bytes(len(encoded))
        return 0

    def GetExtendedTcpTable(self, buf, size, sorted_, af, kind, flags):
        if kind != 3:
            raise ValueError("TCP listener table only")
        return (self.fill(buf, 24, 20, 4, True) if af == 2 else self.fill(buf, 56, 52, 0, False))

    def GetExtendedUdpTable(self, buf, size, sorted_, af, kind, flags):
        if kind != 1:
            raise ValueError("UDP owner table only")
        return (self.fill(buf, 12, 8, 0, True) if af == 2 else self.fill(buf, 28, 24, 0, False))


class Probe(unittest.TestCase):
    def test_wildcards_are_external(self):
        self.assertEqual(snapshot(Tables(True),444), dict(tcp=2, udp=2, non_loopback=4))

    def test_loopback_and_pid_filter(self):
        self.assertEqual(snapshot(Tables(False),444), dict(tcp=2, udp=2, non_loopback=0))
        self.assertEqual(snapshot(Tables(False),111), dict(tcp=0, udp=0, non_loopback=0))


if __name__ == "__main__":
    unittest.main()
