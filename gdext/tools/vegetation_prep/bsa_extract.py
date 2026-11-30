"""Extract named files from a Skyrim SE BSA archive (version 105, LZ4 frames). Plain Python, -I.

  python3 -I bsa_extract.py <archive.bsa> <out dir> <file name>...

Only files whose base name matches one given are written, into <out dir>/<folder path>/.
Used for WOODLAND's snowberry, which the mod ships only inside its BSA. The archive is
untrusted data: it is only parsed; output paths are checked to stay under <out dir>.
"""
import os, struct, sys


def lz4_block(src, out):
    i = 0
    n = len(src)
    while i < n:
        tok = src[i]; i += 1
        lit = tok >> 4
        if lit == 15:
            while True:
                b = src[i]; i += 1
                lit += b
                if b != 255:
                    break
        out += src[i:i + lit]; i += lit
        if i >= n:
            break
        off = src[i] | (src[i + 1] << 8); i += 2
        ml = tok & 15
        if ml == 15:
            while True:
                b = src[i]; i += 1
                ml += b
                if b != 255:
                    break
        ml += 4
        start = len(out) - off
        if off <= 0 or start < 0:
            raise ValueError("bad LZ4 offset")
        for k in range(ml):
            out.append(out[start + k])


def lz4_frame(data):
    if struct.unpack_from("<I", data, 0)[0] != 0x184D2204:
        raise ValueError("not an LZ4 frame")
    flg = data[4]
    p = 6
    if flg & 8:
        p += 8
    if flg & 1:
        p += 4
    p += 1
    out = bytearray()
    while True:
        size, = struct.unpack_from("<I", data, p); p += 4
        if size == 0:
            break
        raw = size & 0x80000000
        size &= 0x7FFFFFFF
        blk = data[p:p + size]; p += size
        if raw:
            out += blk
        else:
            lz4_block(blk, out)
        if flg & 0x10:
            p += 4
    return bytes(out)


def main():
    arc, dest, want = sys.argv[1], sys.argv[2], {w.lower() for w in sys.argv[3:]}
    d = open(arc, "rb").read()
    magic, ver, foff, flags, nfold, nfile, _fnl, _filel, _ff, _pad = struct.unpack_from("<4sIIIIIIIHH", d, 0)
    if magic != b"BSA\0" or ver != 105:
        sys.exit("not an SSE BSA")
    compressed = bool(flags & 4)
    embed = bool(flags & 0x100)
    folders = [struct.unpack_from("<QIIQ", d, foff + 24 * i) for i in range(nfold)]
    p = foff + 24 * nfold
    recs = []
    for _h, count, _pad2, _off in folders:
        ln = d[p]; p += 1
        name = d[p:p + ln - 1].decode("latin-1"); p += ln
        for _ in range(count):
            _fh, size, off = struct.unpack_from("<QII", d, p); p += 16
            recs.append((name, size, off))
    names = d[p:p + _filel].split(b"\0")
    for (folder, size, off), fname in zip(recs, names):
        fname = fname.decode("latin-1")
        if fname.lower() not in want:
            continue
        comp = compressed != bool(size & 0x40000000)
        size &= 0x3FFFFFFF
        q = off
        if embed:
            ln = d[q]; q += 1 + ln; size -= 1 + ln
        if comp:
            orig, = struct.unpack_from("<I", d, q)
            body = lz4_frame(d[q + 4:q + size])
            if len(body) != orig:
                sys.exit("size mismatch for " + fname)
        else:
            body = d[q:q + size]
        rel = os.path.normpath(os.path.join(folder.replace("\\", "/"), fname))
        if rel.startswith("..") or os.path.isabs(rel):
            sys.exit("refused " + rel)
        out = os.path.join(dest, rel)
        os.makedirs(os.path.dirname(out), exist_ok=True)
        open(out, "wb").write(body)
        print(rel, len(body))


main()
