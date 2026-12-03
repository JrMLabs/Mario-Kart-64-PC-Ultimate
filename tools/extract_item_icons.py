#!/usr/bin/env python3
"""Extract the US ROM's 16 original item icons locally. Requires Pillow."""
import argparse
import hashlib
import struct
from pathlib import Path
from PIL import Image, ImageDraw

NAMES = ('none','banana','banana_bunch','mushroom','double_mushroom','triple_mushroom','super_mushroom','blue_shell','boo','green_shell','triple_green_shell','red_shell','triple_red_shell','star','thunder_bolt','fake_item_box')
SEGMENT = 0x132B50

def decompress_mio0(data):
    if data[:4] != b'MIO0':
        raise ValueError('Expected MIO0 segment')
    length, comp, raw = struct.unpack_from('>III',data,4)
    out = bytearray()
    mask_pos = 16
    mask = bits = 0
    while len(out) < length:
        if not bits:
            mask = data[mask_pos]; mask_pos += 1; bits = 8
        if mask & 0x80:
            out.append(data[raw]); raw += 1
        else:
            pair = struct.unpack_from('>H',data,comp)[0]; comp += 2
            count = (pair >> 12) + 3
            distance = (pair & 0xfff) + 1
            for _ in range(count):
                out.append(out[-distance])
        mask <<= 1; bits -= 1
    return bytes(out[:length])

def rgba16(value):
    return tuple((v*255+15)//31 for v in (value>>11,(value>>6)&31,(value>>1)&31)) + (255 if value&1 else 0,)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rom',type=Path)
    parser.add_argument('--out',type=Path,default=Path('local-assets/item-icons'))
    args=parser.parse_args()
    data=args.rom.read_bytes()
    if data[:4]!=bytes.fromhex('80371240') or len(data)!=12582912:
        raise ValueError('Expected a 12 MiB big-endian USA ROM')
    if hashlib.sha1(data).hexdigest()!='579c48e211ae952530ffc8738709f078d5dd215e':
        raise ValueError('Unsupported ROM revision; offsets have only been verified for USA SHA-1 579c48e2...')
    segment=decompress_mio0(data[SEGMENT:]) if data[SEGMENT:SEGMENT+4]==b'MIO0' else data[SEGMENT:]
    args.out.mkdir(parents=True,exist_ok=True)
    sheet=Image.new('RGB',(800,480),'#24272d'); draw=ImageDraw.Draw(sheet)
    for i,name in enumerate(NAMES):
        pal=0x1DED8+i*512; tex=0x1FED8+i*1280
        palette=[rgba16(v[0]) for v in struct.iter_unpack('>H',segment[pal:pal+512])]
        indices=segment[tex:tex+1280]
        if len(palette)!=256 or len(indices)!=1280: raise ValueError('Truncated icon')
        im=Image.new('RGBA',(40,32)); im.putdata([palette[j] for j in indices]); im.save(args.out/f'{name}.png')
        x=(i%4)*200+40; y=(i//4)*120+8
        enlarged=im.resize((120,96),Image.Resampling.NEAREST); sheet.paste(enlarged,(x,y),enlarged)
        draw.text((x,y+97),name,fill='white')
    sheet.save(args.out/'preview.png')
    print(f'{len(NAMES)} icons extracted to {args.out}; MIO0 segment: {len(segment)} bytes')
if __name__=='__main__': main()
