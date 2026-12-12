# dis.py <exe> <rva hex> <length hex>: disassemble a stretch of a game exe (read-only, offline)
import sys, struct, capstone
def image(path):
    d = open(path, 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]; n = struct.unpack_from('<H', d, pe + 6)[0]; opt = struct.unpack_from('<H', d, pe + 20)[0]
    secs = []
    for i in range(n):
        o = pe + 24 + opt + i * 40
        name, vsize, va, rsize, raw = d[o:o+8].rstrip(b'\0'), *struct.unpack_from('<IIII', d, o + 8)
        secs.append((name, va, vsize, raw, rsize))
    return d, secs
def read(img, rva, n):
    d, secs = img
    for name, va, vs, raw, rs in secs:
        if va <= rva < va + max(vs, rs): return d[raw + rva - va: raw + rva - va + n]
if __name__ == '__main__':
    img = image(sys.argv[1]); rva = int(sys.argv[2], 16); n = int(sys.argv[3], 16)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    for i in md.disasm(read(img, rva, n), 0x140000000 + rva):
        print('%x: %-30s %s %s' % (i.address - 0x140000000, i.bytes.hex(), i.mnemonic, i.op_str))
