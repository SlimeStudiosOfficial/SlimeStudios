import pathlib, struct, sys
data=pathlib.Path(sys.argv[1]).read_bytes()
if data[:2]!=b'MZ': raise SystemExit('Not a Windows PE binary')
offset=struct.unpack_from('<I', data, 0x3c)[0]
if data[offset:offset+4]!=b'PE\0\0': raise SystemExit('Invalid PE header')
machine=struct.unpack_from('<H', data, offset+4)[0]
if machine != 0x8664: raise SystemExit('Not an AMD64 binary')
print('PE AMD64 verified:',sys.argv[1])
