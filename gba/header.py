"""Preenche o cabecalho da ROM (logo, titulo, checksum) e alinha o tamanho."""
import sys
LOGO = bytes.fromhex(
    '24ffae51699aa2213d84820a84e409ad11248b98c0817f21a352be199309ce2010464a4af82731'
    'ec58c7e83382e3cebf85f4df94ce4b09c194568ac01372a7fc9f844d73a3ca9a615897a327fc03'
    '9876231dc7610304ae56bf38840040a70efdff52fe036f9530f197fbc08560d68025a963be0301'
    '4e38e2f9a234ffbb3e0344780090cb88113a9465c07c6387f03cafd625e48b380aac7221d4f807')
rom = bytearray(open(sys.argv[1], 'rb').read())
rom[0x04:0xA0] = LOGO
rom[0xA0:0xAC] = b'LILLY N FLIP'
rom[0xAC:0xB0] = b'ZLFE'          # codigo inedito: emuladores escolhem o tipo de save por ele
rom[0xB0:0xB2] = b'00'
rom[0xB2:0xC0] = bytes([0x96]) + bytes(13)
rom[0xBD] = -(sum(rom[0xA0:0xBD]) + 0x19) & 0xFF
size = 1 << 17
while size < len(rom): size *= 2
rom += b'\xff' * (size - len(rom))
open(sys.argv[1], 'wb').write(rom)
print(sys.argv[1], size // 1024, 'KB')
