"""A minimal reader for the Skyrim NIF files of WOODLAND's seven model sets (spec V3D-08 7.6).

PyNifly ships its native library as a Windows DLL only, so on Linux this reader stands in for
it (gdext/README.md, V3D-08 deviations). It reads exactly what the conversion needs and nothing
else: the node tree with transforms, NiTriShape + NiTriShapeData (Skyrim LE layout, BS version
83) and BSTriShape (Skyrim SE, BS version 100) geometry, the texture set of each shape's
BSLightingShaderProperty and whether the shape has an NiAlphaProperty. Collision, wind and
extra data are skipped by their block sizes. Every parsed block is checked against its size.

Plain Python 3, no bpy; run with -I. The input is untrusted data: it is only parsed.
"""
import struct


class NifError(Exception):
    pass


class Reader:
    def __init__(self, data, pos, end):
        self.d, self.p, self.end = data, pos, end

    def take(self, fmt):
        v = struct.unpack_from("<" + fmt, self.d, self.p)
        self.p += struct.calcsize("<" + fmt)
        if self.p > self.end:
            raise NifError("read past the end of a block")
        return v

    def u8(self): return self.take("B")[0]
    def u16(self): return self.take("H")[0]
    def u32(self): return self.take("I")[0]
    def i32(self): return self.take("i")[0]
    def f32(self): return self.take("f")[0]


def half(h):
    return struct.unpack("<e", struct.pack("<H", h))[0]


class Nif:
    def __init__(self, data):
        end = data.index(b"\n")
        pos = end + 1
        self.version, _endian, self.user = struct.unpack_from("<IBI", data, pos); pos += 9
        if self.version != 0x14020007 or self.user != 12:
            raise NifError("not a Skyrim NIF (version %x, user %d)" % (self.version, self.user))
        nblocks, self.bs = struct.unpack_from("<II", data, pos); pos += 8
        if self.bs not in (83, 100):
            raise NifError("unsupported BS version %d" % self.bs)
        for _ in range(3):
            pos += 1 + data[pos]
        ntypes, = struct.unpack_from("<H", data, pos); pos += 2
        types = []
        for _ in range(ntypes):
            n, = struct.unpack_from("<I", data, pos); pos += 4
            types.append(data[pos:pos + n].decode("latin-1")); pos += n
        idx = struct.unpack_from("<%dH" % nblocks, data, pos); pos += 2 * nblocks
        sizes = struct.unpack_from("<%dI" % nblocks, data, pos); pos += 4 * nblocks
        nstr, _maxlen = struct.unpack_from("<II", data, pos); pos += 8
        self.strings = []
        for _ in range(nstr):
            n, = struct.unpack_from("<I", data, pos); pos += 4
            self.strings.append(data[pos:pos + n].decode("latin-1")); pos += n
        ngroups, = struct.unpack_from("<I", data, pos); pos += 4 + 4 * ngroups
        self.blocks = []
        for i in range(nblocks):
            self.blocks.append((types[idx[i] & 0x7FFF], pos, sizes[i]))
            pos += sizes[i]
        self.data = data

    def string(self, i):
        return self.strings[i] if 0 <= i < len(self.strings) else ""

    def reader(self, i):
        _t, pos, size = self.blocks[i]
        return Reader(self.data, pos, pos + size)

    # NiObjectNET + NiAVObject (BS 83 and 100: no property list)
    def av_object(self, r):
        name = self.string(r.i32())
        nextra = r.u32()
        r.take("%di" % nextra)
        r.i32()  # controller
        r.u32()  # flags
        t = r.take("3f")
        m = r.take("9f")
        s = r.f32()
        r.i32()  # collision
        return name, (t, m, s)

    def node_children(self, i):
        r = self.reader(i)
        name, xf = self.av_object(r)
        n = r.u32()
        children = r.take("%di" % n)
        ne = r.u32()
        r.take("%di" % ne)
        return name, xf, children

    def texture_set(self, shader):
        if shader < 0 or self.blocks[shader][0] != "BSLightingShaderProperty":
            return []
        r = self.reader(shader)
        r.u32()  # shader type, written before the name in Skyrim files
        r.i32()
        nextra = r.u32(); r.take("%di" % nextra)
        r.i32()
        r.take("2I")  # flags
        r.take("4f")  # uv offset and scale
        ts = r.i32()
        if ts < 0 or self.blocks[ts][0] != "BSShaderTextureSet":
            return []
        r = self.reader(ts)
        n = r.i32()
        out = []
        for _ in range(n):
            ln = r.u32()
            out.append(self.data[r.p:r.p + ln].decode("latin-1").rstrip("\0")); r.p += ln
        return out

    def tri_shape_data(self, i):
        r = self.reader(i)
        r.i32()  # group id
        nv = r.u16()
        r.take("2B")
        has_v = r.u8()
        verts = [r.take("3f") for _ in range(nv)] if has_v else []
        vflags = r.u16()
        r.u32()  # material CRC (BS > 34)
        has_n = r.u8()
        normals = [r.take("3f") for _ in range(nv)] if has_n else []
        if has_n and (vflags & 0x1000):
            r.take("%df" % (3 * nv)); r.take("%df" % (3 * nv))
        r.take("4f")  # bounds
        has_c = r.u8()
        colours = [r.take("4f") for _ in range(nv)] if has_c else []
        uvs = []
        if vflags & 1:
            uvs = [r.take("2f") for _ in range(nv)]
        r.u16()  # consistency
        r.i32()  # additional data
        ntri = r.u16()
        r.u32()
        has_t = r.u8()
        tris = [r.take("3H") for _ in range(ntri)] if has_t else []
        nmg = r.u16()
        for _ in range(nmg):
            k = r.u16(); r.take("%dH" % k)
        if r.p != r.end:
            raise NifError("NiTriShapeData size mismatch (%d bytes left)" % (r.end - r.p))
        return verts, normals, uvs, colours, tris

    def shape(self, i):
        t = self.blocks[i][0]
        r = self.reader(i)
        name, xf = self.av_object(r)
        if t == "NiTriShape":
            data = r.i32()
            r.i32()  # skin
            nm = r.u32(); r.take("%di" % nm); r.take("%di" % nm)
            r.i32(); r.u8()
            shader = r.i32(); alpha = r.i32()
            if r.p != r.end:
                raise NifError("NiTriShape size mismatch")
            verts, normals, uvs, colours, tris = self.tri_shape_data(data)
        elif t == "BSTriShape":
            r.take("4f")
            r.i32()
            shader = r.i32(); alpha = r.i32()
            desc = r.take("Q")[0]
            ntri = r.u16() if self.bs < 130 else r.u32()
            nv = r.u16()
            size = r.u32()
            stride = (desc & 0xF) * 4
            flags = desc >> 44
            off_uv = ((desc >> 8) & 0xF) * 4
            off_n = ((desc >> 16) & 0xF) * 4
            off_c = ((desc >> 24) & 0xF) * 4
            if size != stride * nv + 6 * ntri:
                raise NifError("BSTriShape data size %d != %d x %d + 6 x %d" % (size, stride, nv, ntri))
            verts, normals, uvs, colours = [], [], [], []
            base = r.p
            full = (flags & 0x400) != 0 or self.bs == 100
            for k in range(nv):
                o = base + k * stride
                if full:
                    verts.append(struct.unpack_from("<3f", self.data, o))
                else:
                    verts.append(tuple(half(x) for x in struct.unpack_from("<3H", self.data, o)))
                if flags & 0x2:
                    u, v = struct.unpack_from("<2H", self.data, o + off_uv)
                    uvs.append((half(u), half(v)))
                if flags & 0x8:
                    nx, ny, nz = struct.unpack_from("<3B", self.data, o + off_n)
                    normals.append((nx / 127.5 - 1, ny / 127.5 - 1, nz / 127.5 - 1))
                if flags & 0x20:
                    c = struct.unpack_from("<4B", self.data, o + off_c)
                    colours.append(tuple(x / 255 for x in c))
            r.p = base + stride * nv
            tris = [r.take("3H") for _ in range(ntri)]
            if self.bs == 100:
                r.u32()  # particle data size
            if r.p != r.end:
                raise NifError("BSTriShape size mismatch (%d bytes left)" % (r.end - r.p))
        else:
            return None
        return dict(name=name, xf=xf, verts=verts, normals=normals, uvs=uvs, colours=colours,
                    tris=tris, textures=self.texture_set(shader), alpha=alpha >= 0)

    def shapes(self):
        """Every shape with its world transform (4x4 row-major), walking the tree from block 0."""
        out = []

        def mat(xf):
            t, m, s = xf
            return [[m[0] * s, m[1] * s, m[2] * s, t[0]],
                    [m[3] * s, m[4] * s, m[5] * s, t[1]],
                    [m[6] * s, m[7] * s, m[8] * s, t[2]],
                    [0, 0, 0, 1]]

        def mul(a, b):
            return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]

        def walk(i, parent, depth):
            if i < 0 or depth > 32:
                return
            t = self.blocks[i][0]
            if t in ("NiTriShape", "BSTriShape"):
                s = self.shape(i)
                s["world"] = mul(parent, mat(s["xf"]))
                out.append(s)
            elif t in ("NiNode", "BSFadeNode", "BSLeafAnimNode", "BSTreeNode", "BSOrderedNode"):
                _name, xf, children = self.node_children(i)
                w = mul(parent, mat(xf))
                for c in children:
                    walk(c, w, depth + 1)

        ident = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
        walk(0, ident, 0)
        return out


def read(path):
    with open(path, "rb") as f:
        return Nif(f.read())


if __name__ == "__main__":
    import sys
    for p in sys.argv[1:]:
        n = read(p)
        for s in n.shapes():
            xs = [v[2] for v in s["verts"]]
            print(p.split("/")[-1], s["name"], len(s["verts"]), "v", len(s["tris"]), "t", "uv", len(s["uvs"]),
                  "alpha", s["alpha"], "z", round(min(xs), 1), round(max(xs), 1), s["textures"][:2])
