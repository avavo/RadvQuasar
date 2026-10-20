"""Read the single-part, scanline HALF/FLOAT EXR files emitted by the Arm test oracle."""
import struct
import zlib


def read_half_rgba(path):
    data=path.read_bytes()
    assert struct.unpack_from('<II',data)==(20000630,2),'Only ordinary single-part scanline EXR is supported.'
    def string(buf,pos):
        end=buf.index(0,pos)
        return buf[pos:end].decode('ascii'),end+1
    pos=8;attributes={}
    while data[pos]:
        name,pos=string(data,pos);kind,pos=string(data,pos)
        size=struct.unpack_from('<I',data,pos)[0];pos+=4
        attributes[name]=(kind,data[pos:pos+size]);pos+=size
    pos+=1
    xmin,ymin,xmax,ymax=struct.unpack('<iiii',attributes['dataWindow'][1])
    width,height=xmax-xmin+1,ymax-ymin+1
    assert 0<width<=32768 and 0<height<=32768
    compression=attributes['compression'][1][0]
    assert compression in [0,2,3],'Only uncompressed, ZIPS and ZIP EXR are supported.'
    channels=[];raw=attributes['channels'][1];cursor=0
    while raw[cursor]:
        name,cursor=string(raw,cursor)
        pixel_type,linear,xsample,ysample=struct.unpack_from('<iB3xii',raw,cursor);cursor+=16
        assert pixel_type in [1,2] and xsample==ysample==1
        channels.append((name,pixel_type,2 if pixel_type==1 else 4))
    assert set(n for n,_,_ in channels)==set('RGBA')
    lines=16 if compression==3 else 1
    chunks=(height+lines-1)//lines
    offsets=struct.unpack_from('<'+'Q'*chunks,data,pos)
    output=bytearray(width*height*8);seen=set()
    for offset in offsets:
        y,size=struct.unpack_from('<ii',data,offset)
        row=y-ymin;rows=min(lines,height-row)
        assert 0<=row<height and row not in seen;seen.add(row)
        expected=width*rows*sum(s for _,_,s in channels)
        block=data[offset+8:offset+8+size]
        assert len(block)==size and 0<size<=expected
        if size<expected:
            block=bytearray(zlib.decompress(block));assert len(block)==expected
            for i in range(1,len(block)):block[i]=(block[i-1]+block[i]-128)&255
            half=(len(block)+1)//2
            ordered=bytearray(len(block));ordered[0::2]=block[:half];ordered[1::2]=block[half:]
            block=ordered
        cursor=0
        for dy in range(rows):
            for name,pixel_type,step in channels:
                component='RGBA'.index(name)
                for x in range(width):
                    dest=((row+dy)*width+x)*8+component*2
                    if pixel_type==1:output[dest:dest+2]=block[cursor:cursor+2]
                    else:struct.pack_into('<e',output,dest,struct.unpack_from('<f',block,cursor)[0])
                    cursor+=step
        assert cursor==expected
    assert len(seen)==chunks
    return bytes(output),width,height
