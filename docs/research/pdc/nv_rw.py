import sys, struct, importlib.util
spec = importlib.util.spec_from_file_location("e2", "/Users/stacks/Documents/project/kimi/ee71/efs2/ee71-efs2.py")
m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)

t = m.find_transport()
print("transport:", t)
nv_id = int(sys.argv[1], 0)
op = sys.argv[2] if len(sys.argv) > 2 else 'read'
if op == 'read':
    req = bytes([0x26]) + struct.pack('<H', nv_id) + b'\x00' * 125
    t.write(m.hdlc_encode(req))
    fr = m._frame_from_reader(t.read, 5.0)
    if not fr:
        print("no response"); sys.exit(1)
    body = m.hdlc_decode(fr)
    print("resp cmd=%02x nv=%d len=%d" % (body[0], struct.unpack('<H', body[1:3])[0], len(body)))
    print("data[0:16]:", body[3:3+16].hex())
    if len(body) >= 133:
        print("status:", struct.unpack('<H', body[131:133])[0])
else:
    val = int(sys.argv[3], 0)
    data = bytes([0x27]) + struct.pack('<H', nv_id) + struct.pack('<H', val) + b'\x00' * 123
    t.write(m.hdlc_encode(data))
    fr = m._frame_from_reader(t.read, 5.0)
    if not fr:
        print("no response"); sys.exit(1)
    body = m.hdlc_decode(fr)
    print("write resp cmd=%02x status=%s" % (body[0], body[1:3].hex()))
