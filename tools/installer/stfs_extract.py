#!/usr/bin/env python3
# Xbox 360 STFS packages (LIVE / PIRS / CON): the Trouble Witches Neo! game file (Xbox Live
# Arcade, 584109B8\000D0000) and its DLC (584109B8\00000002). Used by install.sh on Linux; the
# same reader as the one in install.ps1. Standard library only.
#
#   stfs_extract.py info <file>              prints: <title id> <content type> <display name>
#   stfs_extract.py extract <file> <folder>  extracts every file into <folder>
import hashlib
import os
import struct
import sys

BS = 0x1000


class Stfs:
    def __init__(self, path):
        self.f = open(path, 'rb')
        h = self.f.read(0x971A)
        if len(h) < 0x971A or h[:4] not in (b'LIVE', b'PIRS', b'CON '):
            raise ValueError('not an Xbox 360 STFS package')
        self.content_type = struct.unpack('>I', h[0x344:0x348])[0]
        self.title_id = h[0x360:0x364].hex().upper()
        self.name = h[0x411:0x411 + 0x80].decode('utf-16-be', 'replace').split('\0')[0]
        header_size = struct.unpack('>I', h[0x340:0x344])[0]
        flags = h[0x37B]
        self.ft_count = h[0x37C] | (h[0x37D] << 8)
        self.ft_block = h[0x37E] | (h[0x37F] << 8) | (h[0x380] << 16)
        self.bpht = 1 if (flags & 1) else 2
        self.base = (header_size + 0xFFF) & ~0xFFF
        self.bad_blocks = 0

    def phys(self, b):
        blk, base = b, 0xAA
        for _ in range(3):
            blk += ((b + base) // base) * self.bpht
            if b < base:
                break
            base *= 0xAA
        return blk

    def read_phys(self, p):
        self.f.seek(self.base + p * BS)
        d = self.f.read(BS)
        return d + b'\0' * (BS - len(d))

    def read_block(self, b):
        """The block's data and the next block, checked against the hash table."""
        data = self.read_phys(self.phys(b))
        tp = self.phys((b // 0xAA) * 0xAA) - self.bpht
        idx = (b % 0xAA) * 0x18
        digest = hashlib.sha1(data).digest()
        for c in range(self.bpht):
            t = self.read_phys(tp + c)
            if t[idx:idx + 20] == digest:
                return data, (t[idx + 0x15] << 16) | (t[idx + 0x16] << 8) | t[idx + 0x17]
        self.bad_blocks += 1
        t = self.read_phys(tp)
        return data, (t[idx + 0x15] << 16) | (t[idx + 0x16] << 8) | t[idx + 0x17]

    def entries(self):
        raw = bytearray()
        b = self.ft_block
        for _ in range(self.ft_count):
            d, b = self.read_block(b)
            raw += d
        out = []
        for i in range(0, len(raw) - 0x3F, 0x40):
            e = raw[i:i + 0x40]
            nl = e[0x28] & 0x3F
            if nl == 0:
                break
            out.append(dict(
                name=e[:nl].decode('latin-1'),
                isdir=bool(e[0x28] & 0x80),
                contig=bool(e[0x28] & 0x40),
                start=e[0x2F] | (e[0x30] << 8) | (e[0x31] << 16),
                parent=struct.unpack('>h', bytes(e[0x32:0x34]))[0],
                size=struct.unpack('>I', bytes(e[0x34:0x38]))[0],
            ))
        return out

    def extract(self, out_dir):
        ents = self.entries()
        files = 0
        for i, e in enumerate(ents):
            parts, k = [], i
            while 0 <= k < len(ents):
                parts.insert(0, ents[k]['name'])
                k = ents[k]['parent']
            path = os.path.join(out_dir, *parts)
            if e['isdir']:
                os.makedirs(path, exist_ok=True)
                continue
            os.makedirs(os.path.dirname(path), exist_ok=True)
            left, blk = e['size'], e['start']
            with open(path, 'wb') as o:
                while left > 0:
                    d, nxt = self.read_block(blk)
                    n = min(BS, left)
                    o.write(d[:n])
                    left -= n
                    blk = blk + 1 if e['contig'] else nxt
            files += 1
            print('  %s  (%d bytes)' % ('/'.join(parts), e['size']))
        print('Files extracted: %d   Bad blocks: %d' % (files, self.bad_blocks))


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == 'info':
        try:
            s = Stfs(sys.argv[2])
        except (OSError, ValueError):
            print('- - -')
            return 0
        print('%s %08X %s' % (s.title_id, s.content_type, s.name))
        return 0
    if len(sys.argv) >= 4 and sys.argv[1] == 'extract':
        Stfs(sys.argv[2]).extract(sys.argv[3])
        return 0
    print(__doc__ or 'usage: stfs_extract.py info <file> | extract <file> <folder>', file=sys.stderr)
    return 2


if __name__ == '__main__':
    sys.exit(main())
