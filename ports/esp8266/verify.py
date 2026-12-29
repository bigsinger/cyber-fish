"""4 MiB ESP8266 的单鱼缸硬件适配。使用原有的 4m1m 链接布局。"""
from pathlib import Path
import struct
# 资源从首个映射窗口的 0xd0000 起单独写入，应用不可越界。
APP_SIZE=0xd0000


# eboot 的 CRC-32/MPEG-2，校验前须把两个校验字段还原成零。
def checksum(b):
    table=[]
    for i in range(256):
        value=i<<24
        for _ in range(8):
            value=((value<<1)^(0x04c11db7 if value & 0x80000000 else 0))&0xffffffff
        table.append(value)
    value=0xffffffff
    for byte in b:
        value=((value<<8)&0xffffffff)^table[(value>>24)^byte]
    return value


def validate(blob):
    if not 0x1018<len(blob)<=APP_SIZE:
        raise ValueError("镜像大小不符合资源分区前的应用预算")
    b=bytearray(blob)
    length,crc=struct.unpack_from("<II",b,0x1010)
    b[0x1010:0x1018]=bytes(8)
    if length!=len(blob) or checksum(b)!=crc:
        raise ValueError("镜像 CRC 或长度错误")
    for offset in (0,4096):
        magic,n,mode,size=struct.unpack_from("<BBBB",b,offset)
        if (magic,mode,size)!=(0xe9,2,0x40) or not 1<=n<=16:
            raise ValueError("预期 Flash DIO、4 MiB、40 MHz 的 ESP8266 镜像")
        pos=offset+8
        check=0xef
        for _ in range(n):
            if pos+8>len(b):raise ValueError("镜像段头越界")
            addr,count=struct.unpack_from("<II",b,pos)
            pos+=8
            if pos+count>len(b) or not 0x3ffe8000<=addr<0x40300000:
                raise ValueError("镜像段越界")
            for v in b[pos:pos+count]:
                check^=v
            pos+=count
        end=(pos|15)+1
        if end>len(b) or b[end-1]!=check or (end!=len(b) if offset else end>4096):
            raise ValueError("镜像段异或校验失败")


def memory(elf):
    # 从实际 ELF 节表核对 DRAM 与 IRAM，不依赖工具链的绝对路径。
    data=elf.read_bytes()
    if data[:6]!=b"\x7fELF\x01\x01" or struct.unpack_from("<H",data,18)[0]!=94:
        raise ValueError("不是 32 位小端 Xtensa ELF")
    base=struct.unpack_from("<I",data,32)[0]
    step,count=struct.unpack_from("<HH",data,46)
    dram=iram=0
    for i in range(count):
        flags,addr,_,size=struct.unpack_from("<IIII",data,base+i*step+8)
        if not flags&2:
            continue
        if 0x3ffe8000<=addr<0x40000000:
            dram=max(dram,addr+size-0x3ffe8000)
        if 0x40100000<=addr<0x40110000:
            iram=max(iram,addr+size-0x40100000)
    if not (0<dram<=81920 and 0<iram<=32768):
        raise ValueError("ELF 内存布局异常")
    return dram,iram


def verify_bank(work: Path) -> dict:
    build=work/".pio/build/aquarium"
    b=(build/"firmware.bin").read_bytes()
    validate(b)
    dram,iram=memory(build/"firmware.elf")
    print(f"ESP8266 镜像 {len(b)} B，应用区剩余 {APP_SIZE-len(b)} B，"
          f"静态 DRAM 含对齐 {dram} B，链接后余量 {81920-dram} B，IRAM {iram} B",flush=True)
    return {"app-0x000000.bin":b}
