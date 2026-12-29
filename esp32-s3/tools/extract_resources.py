"""将准备好的 S3 构建副本拆成映射资源。原图、原音频与仓库头文件均不改动。

由 build_bank.py 在 PNG 转换、WASM 图集和静态网页打包完成后调用。只取非执行素材。
返回值为 资源标识 -> (所属包, 包内相对路径, 内容)。映射区至少 4 字节对齐。
"""
from array import array
import gzip
from io import BytesIO
import json
from pathlib import Path
import re
import struct
import sys
import wave

from soundpack import CLIPS

THEMES = ("aquarium", "fireworks", "farm", "pets", "grassland", "space", "market", "city", "faith")
MARK = "// CYBER_S3_BANK generated\n"


def require(ok, what):
    if not ok:
        raise ValueError("资源提取校验失败，请检查 " + what)


def once(source, needle, replacement):
    require(source.count(needle) == 1, needle[:60])
    return source.replace(needle, replacement, 1)


def branch(source, mapped):
    # 保留原始头文件供主机回归和不含映射开关的编译使用。固件只会编入一个分支。
    return MARK + "#ifdef CYBER_S3_BANK\n" + mapped + "\n#else\n" + source + "\n#endif\n"


def numbers(source):
    return [int(x) for x in source.replace("\n", "").strip().rstrip(",").split(",")]


def byte_array(source, name):
    pattern = r'static const uint8_t ' + name + r'\[\]=\{\n([\d,\n]+)\};'
    found = re.search(pattern, source)
    require(found, name)
    return found.group(0), bytes(numbers(found.group(1)))


class Assets:
    def __init__(self, work, readable=None):
        self.readable = readable
        self.src = work / "src"
        self.files = {}
        self.headers = {}
        self.attach = []

    def read(self, name):
        p = self.src / name
        require(p.is_file() and not p.is_symlink() and p.resolve().parent == self.src.resolve(), name)
        text = p.read_text("utf8")
        require(not text.startswith(MARK), "重复处理，请重新准备构建目录")
        return text

    def put(self, name, owner, path, data, binding):
        key = "RS_" + name
        require(re.fullmatch(r"RS_[A-Z0-9_]+", key) and key not in self.files and data, key)
        require(owner in THEMES or owner == "common", owner)
        require(all((o, p) != (owner, path) for o, p, _ in self.files.values()), path)
        self.files[key] = (owner, path, data)
        self.attach += ["    p=resource_map::get(resource_map::%s);" % key,
                        "    if(!p||(reinterpret_cast<uintptr_t>(p)&3))return false;",
                        "    " + binding]

    def images(self):
        # 五张额外底图的板端解码和手机预览必须共用完全相同的 PNG 字节。
        original = self.read("webdata.h")
        mapped = once(original, "static const File files[]=", "static File files[]=")
        entries = re.findall(r'\{"(/[^"]+)","image/[^"]+",(f\d+),sizeof\(\2\)\}', original)
        require(len(entries) == 30, "网页图集")
        for i, (url, ident) in enumerate(entries, 1):
            require(ident == "f%d" % i, "网页文件编号")
            declaration, buf = byte_array(original, ident)
            require(buf.startswith(b"\x89PNG\r\n\x1a\n") or
                    (buf.startswith(b"RIFF") and buf[8:12] == b"WEBP"), url)
            owner = "common" if url == "/box.webp" else "aquarium"
            var = "webdata::" + ident
            # 仅供解码器直接访问的 PNG 需要额外别名，其余数据从 HTTP 路由表取用。
            alias = url.endswith(".png")
            mapped = once(mapped, declaration, "static const uint8_t *%s;" % ident if alias else "")
            mapped = once(mapped, ",%s,sizeof(%s)" % (ident, ident), ",nullptr,%d" % len(buf))
            self.put("WEB_" + ident.upper(), owner, "图片/预览" + url, buf,
                     "webdata::files[%d].data=%sp;" % (i, var + "=" if alias else ""))
        self.headers["webdata.h"] = branch(original, mapped)

        original = self.read("packedart.h")
        decl, buf = byte_array(original, "gzip")
        require(len(gzip.decompress(buf)) == int(re.search(r"rawSize=(\d+);", original)[1]), "鱼缸精灵图集")
        self.put("SPRITES", "aquarium", "图片/鱼群图集.bin.gz", buf, "packedArt::gzip=p;")
        replacement = "static const uint8_t *gzip;\nconstexpr unsigned gzipBytes=%d;" % len(buf)
        self.headers["packedart.h"] = MARK + once(original, decl, branch(decl, replacement))
        for file, prefix in [("live.h", "packedArt::"), ("scenestorage.h", "")]:
            text = self.read(file)
            # mmap 导入后 sizeof(指针) 不代表文件长度。非映射的主机测试保留原表达式。
            size = "sizeof(" + prefix + "gzip)"
            line = next(line for line in text.splitlines() if size in line)
            self.headers[file] = MARK + once(text, line, branch(line, line.replace(size, prefix + "gzipBytes")))

    def meadow(self):
        text = self.read("meadowpets.h")
        start = text.index("alignas(4) static constexpr Row drawings")
        end = text.index("\n", text.index('static_assert(sizeof(drawings)', start))
        rows = re.findall(r'"([.A-Z]{48})"', text[start:end])
        require(len(rows) == 20*32, "田园图集")
        tones = ".ODMBSHWKPRYXLAF"
        buf = bytes(tones.index(r[i]) | tones.index(r[i+1]) << 4 for r in rows for i in range(0, 48, 2))
        self.put("FARM_FISH", "aquarium", "图片/田园宠物.4bpp", buf,
                 "meadowpets::drawings=reinterpret_cast<const meadowpets::Row (*)[32]>(p);")
        decl = 'static const Row (*drawings)[32];\nstatic_assert(sizeof(Row)==24,"4bpp row");'
        self.headers["meadowpets.h"] = MARK + text[:start] + branch(text[start:end], decl) + text[end:]

    def sky(self):
        text = self.read("skydata.h")
        decl, buf = byte_array(text, "skyData")
        require(len(buf) == numbers(re.search(r'skyOffsets\[\]=\{([\d,]+)\}', text)[1])[-1], "星图偏移")
        self.put("SKY", "space", "图片/星图与字幕.bin", buf, "boxgame::skyData=p;")
        # 星表中保存的是相对位置。在挂载前不可用尚未初始化的指针计算星座地址。
        mapped = once(text, decl, """static const uint8_t *skyData;
struct DotsAt {
    uint16_t offset;
    const uint8_t *operator+(int i)const{return skyData+offset+i;}
};""")
        mapped = once(mapped, "const uint8_t *dots;", "DotsAt dots;")
        mapped, count = re.subn(r'\{skyData\+(\d+),', r'{{\1},', mapped)
        require(count == 88, "星座数量")
        self.headers["skydata.h"] = branch(text, mapped)

    def sounds(self):
        src = self.read("sounddata.h")
        start = src.index("alignas(4) static const int16_t data[]")
        end = src.index("};", start)+2
        clips = re.findall(r'\{"([^"]+)",(\d+)u,(\d+)u\}', src[:start])
        require(len(clips) == len(CLIPS) == 13, "声效目录")
        samples = array("h", numbers(src[src.index("{", start)+1:end-2]))
        if sys.byteorder != "little":
            samples.byteswap()
        at = 0
        # 前十条可在所有玩法及闹钟里选用。最后三条仅在对应玩法的原生动作中引用。
        own = ["common"]*10 + ["grassland", "market", "city"]
        for i, ((title, offset, frames), (key, expected)) in enumerate(zip(clips, CLIPS)):
            frames = int(frames)
            require(title == expected and int(offset) == at and frames > 0, title)
            stream = BytesIO()
            with wave.open(stream, "wb") as wav:
                wav.setparams((1, 2, 16000, frames, "NONE", "none"))
                wav.writeframes(samples[at:at+frames].tobytes())
            blob = stream.getvalue()
            require(len(blob) == 44 + 2*frames and blob[36:40] == b"data", title)
            folder = "音频" if key in ("birthday", "christmas") else "声效"
            self.put("SND_" + key.upper(), own[i], folder + "/" + key + ".wav", blob,
                     "soundArt::pcm[%d]=p+44;" % i)
            at += frames
        require(at == len(samples), "PCM 长度")
        mapped = "static const uint8_t *pcm[count];"
        self.headers["sounddata.h"] = MARK + src[:start] + branch(src[start:end], mapped) + src[end:]
        text = self.read("speaker.h")
        line = "        samples=reinterpret_cast<const uint8_t*>(soundArt::data+clip.offset);"
        self.headers["speaker.h"] = MARK + once(text, line, branch(line,
            "        samples=soundArt::pcm[&clip-soundArt::clips];"))

    def notes(self):
        text = self.read("notepresets.h")
        start = text.index("alignas(4)")
        end = text.index("constexpr uint8_t offsets[]")
        glyphs = re.findall(r'^\{(\d+),\{([\d,]+)\}\},$', text[start:end], re.M)
        data = bytearray()
        for width, mask in glyphs:
            bits = numbers(mask)
            require(len(bits) == 50, "提示语字形")
            data.extend([int(width)] + bits)
        require(data, "提示语字模")
        self.put("GLYPHS", "common", "语录/共用字模.bin", bytes(data),
                 "notepresets::alphabet=reinterpret_cast<const noteart::Glyph*>(p);")
        names = ["爱人表白", "为自己加油", "英语单词", "生活关怀", "晚安好梦"]
        names += re.findall(r'"([^"]+)"', text[text.index("constexpr const char *themes"):])
        owners = ["common"] * 5 + list(THEMES) + ["common"]
        require(len(owners) == len(names), "预置语录名称")
        limits = numbers(re.sub(r"#[^\n]*", "", text[text.index("{", end)+1:text.index("};", end)]))
        require(len(limits) == len(names)+2, "预置语录分组")
        # 文件内是 68 字节小端记录表，接若干以 NUL 结尾的 UTF-8 字符串。
        # 相对地址让同一文件在不同地址直接映射，无须分配可写副本或装载时重定位。
        record = struct.Struct("<HBB32H")
        for n, (name, owner) in enumerate(zip(names, owners)):
            source = text.split("group%d[] FISH_ROM={" % n, 1)[1].split("};", 1)[0]
            rows = re.findall(r'^\{(".*?"),(\d+),\{([\d,]+)\}\},$', source, re.M)
            require(len(rows) == limits[n+2] - limits[n+1] > 0, name)
            table, strings, lines = bytearray(), bytearray(), []
            for literal, size, glyph_ids in rows:
                msg = json.loads(literal)
                lines.append(msg.replace("\n", "\\n"))
                ids = numbers(glyph_ids)
                require(len(ids) == int(size) == len(msg) <= 32 and max(ids) < len(glyphs), name)
                offset = record.size*len(rows) + len(strings) - len(table)
                table.extend(record.pack(offset, len(ids), 0, *(ids + [0]*(32-len(ids)))))
                strings.extend(msg.encode("utf8")+b"\0")
            if self.readable is not None:
                self.readable.setdefault(owner, {})["语录/" + name + ".txt"] = ("\n".join(lines)+"\n").encode()
            self.put("PHRASES_%d" % n, owner, "语录/" + name + ".phr", bytes(table+strings),
                     "notepresets::groups[%d]=reinterpret_cast<const notepresets::Phrase*>(p);" % n)
        decl = """static const noteart::Glyph *alphabet;
struct Phrase {
    struct Text {
        uint16_t offset;
        operator const char*() const {return reinterpret_cast<const char*>(this)+offset;}
    } text;
    uint8_t count, reserved;
    uint16_t glyphs[32];
};
static_assert(sizeof(Phrase)==68 && sizeof(noteart::Glyph)==51, "phrase format");
static const Phrase *groups[%d];
""" % len(names)
        self.headers["notepresets.h"] = MARK + text[:start] + branch(text[start:end], decl) + text[end:]

    def write(self):
        self.headers["resource_bindings.h"] = MARK + """#pragma once
namespace resource_bindings {
inline bool attach(){
    const uint8_t *p;
""" + "\n".join(self.attach) + """
    return true;
}
}
"""
        for name in self.headers:
            path = self.src / name
            require(not path.is_symlink() and path.resolve().parent == self.src.resolve(), name)
        for name, text in self.headers.items():
            (self.src / name).write_bytes(text.encode("utf8"))


def extract(work: Path, readable=None):
    """只用于刚执行完 prepare 的临时 S3 工作目录，重复打包前必须重新 prepare。"""
    work = Path(work).resolve()
    root = Path(__file__).resolve().parents[1]
    require(work != root and root not in work.parents and work not in root.parents and
            (work / ".cyber-fish-work").is_file() and (work / "src").resolve() == work / "src", "S3 构建目录")
    mode = (work / ".cyber-fish-work").read_text("utf8").strip()
    require(mode.startswith(("local", "public")), "S3 构建目标")
    assets = Assets(work, readable)
    assets.images()
    assets.meadow()
    assets.sky()
    assets.notes()
    if "speaker" in mode:
        assets.sounds()
    assets.write()
    return assets.files
