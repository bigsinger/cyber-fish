"""在目标固件链接时拆出三个 XIP 服务。最终 .bin 不包含插件指令和模型。"""
from pathlib import Path
import hashlib
import shutil
import subprocess
from elftools.elf.elffile import ELFFile

Import("env")
# qio_opi 的应用启动时由 IDF 设置数据缓存，S3 只增大行宽，不改变 SRAM 分区。
env.Append(LINKFLAGS=["-Wl,--wrap=rom_config_data_cache_mode"])
root = Path(env["PROJECT_DIR"])
sdk = Path(env.PioPlatform().get_package_dir("framework-arduinoespressif32"))/"tools/sdk/esp32s3"
script = (sdk/"qio_opi/sections.ld").read_text("utf8")
# 同一次链接解析跨模块调用和共享的驱动。指令和只读数据使用相同 MMU 页号。
libs = ("multinet5","wakenet","esp_audio_processor","dl_lib","c_speech_features","hufzip")
voice = ("boxVoice","voiceMic","voiceBarge","voicewake","voiceEcho","voicebadge","voicecommands",
         "asrWords","voiceintent","voicepercent","voicedelta","voiceHttp","voiceConfig","voiceRules","voiceDefaults")
slots = (("asr",0x630000,0x90000,voice),("radio",0x6C0000,0x40000,("boxRadio","stationMatch","radioaac")),
         ("calendar",0x750000,0x10000,("boxCalendar",)))
extra = ""
for name,offset,capacity,symbols in slots:
    for part in ("text","data"):
        patterns = (".literal",".text") if part=="text" else (".rodata",".srodata")
        fields = " ".join(s+"*"+k+"*" for k in symbols for s in patterns)
        if name=="asr":fields+=" .text._ZN2mn* .literal._ZN2mn*"
        # GCC 会把同一翻译单元的字符串在不同命名空间之间合并。只将专有模型和显式标注的日期数据随指令移动。
        body = "    *main.cpp.o("+fields+")\n" if part=="text" else "    BYTE(0)\n"
        if name=="radio":
            # 文本和定点常量表都留在可卸载的电台镜像中。
            if part=="data":body="    __aac_begin = .;\n"
            body += "    *librecaac.a:*("+" ".join(s+" "+s+".*" for s in patterns)+")\n"
            if part=="data":body+="    __aac_end = .;\n"
        if name=="calendar" and part=="data":
            # 只有明确放入专用段的年表、字模等可进入日期服务只读页。
            body = "    __cbcal_begin = .;\n    *main.cpp.o(.rodata.cbcalendar.*)\n    __cbcal_end = .;\n"
        if name=="asr" and part=="data":
            body += "    *voicewake_model.c.o(.rodata.wake_*)\n    *asr_dict.c.o(.rodata.asr_pinyin)\n    __mn_ro_begin = .; *libmultinet5.a:*(.rodata .rodata.* .srodata .srodata.*) __mn_ro_end = .;\n"
        if name=="asr" and part=="text":
            for obj in ["*lib"+lib+".a:*" for lib in libs]+["*voicewake_model.c.o"]:
                body += "    "+obj+"("+" ".join(s+" "+s+".*" for s in patterns)+")\n"
        base = hex(0x42000000+offset) if part=="text" else hex(0x3c000000+offset)+" + ALIGN(SIZEOF(."+name+"_text), 64)"
        extra += "  ."+name+"_"+part+" ("+base+") :\n  {\n"+body+"    . = ALIGN(16); . += 16;\n  }\n"
    extra += '  ASSERT(SIZEOF(.'+name+'_data) + ALIGN(SIZEOF(.'+name+'_text),64) <= '+hex(capacity)+', "service too large: '+name+'")\n'
assert script.count("  .flash.text :")==1
script=script.replace("  .flash.text :",extra+"\n  .flash.text :")
ld=root/"sections.ld"
if not ld.exists() or ld.read_bytes()!=script.encode():
    ld.write_bytes(script.encode())
target=env.subst("$BUILD_DIR/$"+"{PROGNAME}.elf")
env.Depends(target,str(ld))
env.Depends(target,str(root/"linkservices.py"))

def split(source,target,env):
    elf=Path(str(target[0]))
    # 确认新版 TCP 控制块的所有读写方一同链接，不能混用 SDK 原对象。
    mapping=elf.with_suffix(".map").read_text("utf8",errors="replace").replace(chr(92),"/")
    for name in ("tcp","tcp_in","tcp_out","api_msg","sockets","memp","pbuf"):
        if "/src/boxnet_"+name+".c.o" not in mapping or "liblwip.a("+name+".c.obj)" in mapping:
            raise ValueError("lwIP 接收配置不完整 "+name)
    out=root/"plugins"
    out.mkdir(exist_ok=True)
    shutil.copyfile(elf,out/"symbols.elf")
    sections=[]
    digest=hashlib.sha256()
    with elf.open("rb") as f:
        data=ELFFile(f)
        for name,offset,capacity,_ in slots:
            text=data.get_section_by_name("."+name+"_text")
            ro=data.get_section_by_name("."+name+"_data")
            if text is None or ro is None or text.data_size<512:
                raise ValueError("XIP linker not active: "+name)
            pos=ro["sh_addr"]-0x3c000000-offset
            image=text.data().ljust(pos,b'\xff')+ro.data()
            if name=="radio":image+=b"\n"+(root/"radioaac/LICENSE").read_bytes()
            assert text["sh_addr"]==0x42000000+offset and len(text.data())<=pos and len(image)<=capacity
            (out/(name+".bin")).write_bytes(image)
            print("XIP",name,"text",text.data_size,"const",ro.data_size,"total",len(image))
            sections.extend(["--remove-section="+text.name,"--remove-section="+ro.name])
            digest.update(image)
        for sec in data.iter_sections():
            if sec["sh_flags"]&2 and sec["sh_type"]!="SHT_NOBITS":
                digest.update(sec["sh_addr"].to_bytes(4,"little"))
                digest.update(sec.data())
    subprocess.run([str(Path(env.PioPlatform().get_package_dir("toolchain-xtensa-esp32s3"))/"bin/xtensa-esp32s3-elf-objcopy"),*sections,str(elf)],check=True)
    raw=elf.read_bytes()
    prefix=b"CyberBox4Api:"
    marker=prefix+bytes(range(0x80,0xa0))
    with elf.open("rb") as f:
        section=ELFFile(f).get_section_by_name(".flash.rodata")
        count=section.data().count(marker)
    if count!=1:
        raise ValueError("Missing or duplicate engine signature")
    start=section["sh_offset"]
    pos=raw.index(marker,start,start+section["sh_size"])+len(prefix)
    elf.write_bytes(raw[:pos]+digest.digest()+raw[pos+32:])
    (out/"engine.id").write_bytes(digest.digest())

env.AddPostAction(target,split)
