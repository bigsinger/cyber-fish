"""签发前检查小智 S3 服务可否独立加载。输入为拆段前的 plugins/symbols.elf。"""
from __future__ import annotations

import argparse
import bisect
import re
import struct
from pathlib import Path

from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection

SLOTS = {'asr': (0x630000,0x90000), 'radio': (0x6C0000,0x40000),
         'calendar': (0x750000, 0x10000)}
MODELS = {'wake_metadata', 'wake_index', 'wake_data', 'asr_pinyin'}
# 仅放行主机中已有运行态检查的入口。新增入口要先核对 services::mapped / on 保护。
ENTRY = {
    'asr': {
        '_ZN8boxVoiceL6activeEv', '_ZN6remoteL9voiceHttpEP9httpd_req',
        '_ZN8boxVoiceL4initER11Preferencesb', '_ZN8boxVoiceL9interruptEv',
        '_ZN8boxVoiceL7touchedEv', '_ZN8boxVoiceL7keyDownEv',
        '_ZN8boxVoiceL7requestENS_7CommandEPKc', '_ZN8boxVoiceL4tickEjbb',
        '_ZN8boxVoiceL7overlayEPt',
        *(f'_ZN8boxVoice4Lock{method}Ev' for method in ('C1', 'C2', 'D1', 'D2')),
    },
    'calendar': {
        '_ZN11boxCalendarL4initEb', '_ZN11boxCalendarL4tickEj',
        '_ZN11boxCalendarL4httpEP9httpd_req', '_ZN11boxCalendarL5alarmEjjjPKcPKjS1_j',
        '_ZN11boxCalendarL7overlayEPt',
    },
    'radio': {
        '_ZN8boxRadioL4httpEP9httpd_req', '_ZN8boxRadioL4initER11Preferencesb',
        '_ZN8boxRadioL4idleEv', '_ZN8boxRadioL4busyEv', '_ZN8boxRadioL4stopEv',
        '_ZN8boxRadioL4tickEjbbb', '_ZN8boxRadioL6presetEjj', '_ZN8boxRadioL8scheduleEjbRj',
        '_ZN8boxRadioL9voiceTuneEPKcPcj', '_ZN8boxRadioL8asrNamesEPA34_cj',
    },
}


def _allowed(source, owner, destination, kind, name):
    """只允许已审查的主机入口、唤醒模型索引和 SDK 的算法回调表。"""
    base = re.split(r'[.$](?:constprop|isra|part|cold)', name, 1)[0]
    if source == '.flash.text' and kind == 'text' and base in ENTRY[destination]:
        return True
    if destination != 'asr':
        return False
    if kind == 'data':
        return source == '.dram0.data' and owner == 'entries' and name in MODELS
    if source == '.iram0.text':
        return name == 'radix4_reorder_direct_calc'
    if source == '.flash.rodata':
        return ((owner == 'esp_sr_wakenet9_quantized' and name.startswith('model_')) or
                (owner == 'esp_fbank_f32' and name.startswith('fbank_')))
    return False


def _literal_words(sections):
    # Xtensa 指令不是定长 32 位字。仅在汇编器标注的文字池内解引用常量，
    # 避免将指令、网页压缩字节、字体或 FFT 表中恰巧相同的四个字节认作地址。
    result = set()
    for sec in sections:
        if sec.name == '.xt.prop' or sec.name.startswith('.xt.prop.'):
            for at, n, flags in struct.iter_unpack('<III', sec.data()):
                if flags & 1:
                    result.update(range(at, at + n, 4))
        elif sec.name == '.xt.lit' or sec.name.startswith('.xt.lit.'):
            for at, n in struct.iter_unpack('<II', sec.data()):
                result.update(range(at, at + n, 4))
    return result


def _relocations(sections):
    """可选的 --emit-relocs 信息提供未对齐数据字段和目标偏移量的依据。"""
    words = set()
    for sec in sections:
        if not isinstance(sec, RelocationSection) or not sections[sec['sh_info']]['sh_flags'] & 2:
            continue
        for rel in sec.iter_relocations():
            if rel['r_info_type'] == 1:  # R_XTENSA_32
                words.add(rel['r_offset'])
    return words


def _check(elf):
    if (elf['e_machine'] != 'EM_XTENSA' or elf['e_type'] != 'ET_EXEC' or
            not elf.little_endian or elf.elfclass != 32):
        raise ValueError('需要 ESP32-S3 已链接的 32 位小端 ELF')
    sections = list(elf.iter_sections())
    by_name = {s.name: s for s in sections}
    table = by_name.get('.symtab')
    if table is None:
        raise ValueError('缺少符号表，请使用未拆段的 plugins/symbols.elf')
    labels, names, objects = {}, {}, []
    for s in table.iter_symbols():
        if not s.name or s.name.startswith('$'):
            continue
        value = s['st_value']
        labels[s.name] = value
        if s['st_info']['type'] in ('STT_FUNC', 'STT_OBJECT'):
            names.setdefault(value, set()).add(s.name)
            if s['st_info']['type'] == 'STT_OBJECT' and s['st_size']:
                objects.append((value, s['st_size'], s.name))
    objects.sort()
    starts = [row[0] for row in objects]

    def containing(address):
        i = bisect.bisect_right(starts, address) - 1
        if i >= 0 and address < objects[i][0] + objects[i][1]:
            return objects[i][2]
        return ''

    spans = []
    issues = []
    for slot, (offset, capacity) in SLOTS.items():
        text, data = (by_name.get(f'.{slot}_{kind}') for kind in ('text', 'data'))
        if text is None or data is None:
            raise ValueError(f'缺少 {slot} 段，必须使用拆段前的 plugins/symbols.elf')
        size = (text.data_size + 63) & ~63
        if (text['sh_addr'] != 0x42000000 + offset or text.data_size < 512 or
                data['sh_addr'] != 0x3c000000 + offset + size or
                size + data.data_size > capacity):
            raise ValueError(f'{slot} 的 XIP 地址、对齐或容量有误')
        for kind, sec in (('text', text), ('data', data)):
            spans.append((sec['sh_addr'], sec['sh_addr'] + sec.data_size, slot, kind))
        # GCC 能在同一个 main.cpp.o 的多个命名空间间合并字符串。
        # 只读数据段仅保留独立目标文件的模型与日期服务显式导出的静态数据。
        payload = bytearray(data.data())
        if slot == 'asr':
            found = set()
            for value, length, name in objects:
                if name not in MODELS:
                    continue
                pos = value - data['sh_addr']
                if pos < 0 or pos + length > len(payload) or name in found:
                    raise ValueError(f'模型符号位置异常 {name}')
                payload[pos:pos + length] = bytes(length)
                found.add(name)
            lo, hi = (labels.get(key,0) - data['sh_addr'] for key in ('__mn_ro_begin','__mn_ro_end'))
            if not 0 <= lo <= hi <= len(payload):
                raise ValueError("识别库只读区越界")
            payload[lo:hi]=bytes(hi-lo)
            if found != MODELS:
                raise ValueError('缺少唤醒模型数据或索引')
        if slot == 'radio':
            lo, hi = (labels.get(key, 0) - data['sh_addr'] for key in ('__aac_begin', '__aac_end'))
            if lo != 0 or not 0 < hi <= len(payload):
                raise ValueError('AAC 库只读段边界错误')
            payload[lo:hi] = bytes(hi - lo)
        if slot == 'calendar':
            lo, hi = (labels.get(key, 0) - data['sh_addr'] for key in ('__cbcal_begin', '__cbcal_end'))
            if lo != 0 or not 0 <= hi <= len(payload):
                raise ValueError('日期时间只读段边界错误')
            payload[lo:hi] = bytes(hi - lo)
        if any(payload):
            issues.append(f'{data.name} 混入未声明的数据，可能包含主机或另一插件共用的合并字符串')

    literals = _literal_words(sections)
    relocations = _relocations(sections)
    if not literals and not relocations:
        raise ValueError('没有 Xtensa 字面量池或重定位信息，无法验证跨服务引用')
    # C++ 异常展开表包含每个函数的代码区间，属于被动元数据。
    eh_begin = labels.get('__EH_FRAME_BEGIN__', 0)
    eh_end = labels.get('__XT_EXCEPTION_DESCS_', 0)
    accepted = 0
    checked = set()
    for sec in sections:
        if not sec['sh_flags'] & 2 or sec['sh_type'] != 'SHT_PROGBITS' or not sec.data_size:
            continue
        start = sec['sh_addr']
        end = start + sec.data_size
        owner = next((slot for lo, hi, slot, _ in spans if start == lo), None)
        code = bool(sec['sh_flags'] & 4)
        data = sec.data()
        explicit = {v for v in relocations if start <= v <= end - 4}
        if code:
            words = explicit | {v for v in literals if start <= v <= end - 4}
            if (owner or sec.name == '.flash.text') and not words:
                raise ValueError(f'{sec.name} 缺少指令池标记')
        else:
            words = explicit | set(range((start + 3) & ~3, end - 3, 4))
        for at in sorted(words):
            if eh_begin and eh_begin <= at < eh_end:
                continue
            target, = struct.unpack_from('<I', data, at - start)
            for lo, hi, destination, kind in spans:
                if not lo <= target < hi or owner == destination:
                    continue
                symbols = names.get(target, set())
                # 没有重定位时，非代码只认符号起点。普通数值和压缩数据会落在
                # 大模型内部，不是可执行引用。插件数据内容另有全段白名单。
                if not symbols and at not in explicit and not code:
                    continue
                if not symbols and at not in explicit and kind == 'text':
                    continue
                # fishbody::nose 的 .014f、.26f、.015f 字面量序列。
                # 第一个 float 的位模式 0x3c656042 落在 WakeNet 模型内部。
                if (not symbols and at not in explicit and sec.name == '.flash.text' and
                        destination == 'asr' and kind == 'data' and containing(target) == 'wake_data' and
                        data[at-start:at-start+12] == struct.pack('<fff', .014, .26, .015)):
                    continue
                # ASR 自检在专有任务内构造 TtsHost 回调表。核对 ABI 标签和函数名。
                if (sec.name == '.flash.rodata' and destination == 'asr' and kind == 'text' and
                        '_ZN8boxVoiceL10checkpointEv' in symbols and data[at-start-4:at-start] == b'TTS1'):
                    accepted += 1
                    continue
                site = containing(at)
                if owner is None and any(_allowed(sec.name, site, destination, kind, name) for name in symbols):
                    checked.add(destination)
                    accepted += 1
                    continue
                label = ','.join(sorted(symbols)) or containing(target) or '段内偏移'
                issues.append(f'{sec.name} {site} 0x{at:08x} → {destination}_{kind} 0x{target:08x} {label}')
    if checked != set(SLOTS):
        issues.append('未找到全部受控主机入口，请确认当前符号表和链接规则')
    if issues:
        raise ValueError('XIP 独立性检查失败\n' + '\n'.join(issues[:20]))
    return {'approved': accepted, 'literals': len(literals), 'relocations': len(relocations)}


def check(path: Path) -> dict:
    with Path(path).open('rb') as handle:
        return _check(ELFFile(handle))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('elf', type=Path, help='构建目录下的 plugins/symbols.elf')
    args = parser.parse_args()
    try:
        result = check(args.elf)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    print('XIP 独立性检查通过，已核对 {approved} 个受控入口或模型引用、'
          '{literals} 个字面量和 {relocations} 个绝对重定位。'.format(**result))


if __name__ == '__main__':
    main()
