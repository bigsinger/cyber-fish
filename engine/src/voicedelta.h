#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// 每次相对当前固件的默认表生成独立快照，不累积历史差量。输入与输出不能重叠。
// 小端格式 V1：标记、原文长度 u16、默认表 CRC32、若干段、末尾整包 CRC32。
// 段首 u16 低 15 位是长度，高位 1 表示随后为默认表偏移 u16，0 表示随后为原文。
namespace voicedelta {
constexpr size_t maxText = 12288;
constexpr size_t maxEncoded = maxText + 14;
namespace detail {
inline size_t length(const char *s) {
    size_t n = 0;
    while (n <= maxText && s[n]) ++n;
    return n;
}
inline uint32_t crc(const void *data, size_t n) {
    const uint8_t *p = static_cast<const uint8_t *>(data);
    uint32_t v = 0xffffffffu;
    while (n--) {
        v ^= *p++;
        for (int i = 0; i < 8; ++i) v = (v >> 1) ^ ((v & 1) ? 0xedb88320u : 0);
    }
    return ~v;
}
inline void put16(uint8_t *p, size_t v) {
    p[0] = uint8_t(v);
    p[1] = uint8_t(v >> 8);
}
inline unsigned get16(const uint8_t *p) {
    return p[0] | (unsigned(p[1]) << 8);
}
inline void put32(uint8_t *p, uint32_t v) {
    put16(p, v);
    put16(p + 2, v >> 16);
}
inline uint32_t get32(const uint8_t *p) {
    return get16(p) | (uint32_t(get16(p + 2)) << 16);
}

// 每隔 12 字节找一个锚点，命中后向两端扩展。额外限制查找工作量，避免
// 大量重复前缀拖慢保存。预算用完后余下部分直接存原文，不影响还原。
constexpr size_t anchor = 12;
inline size_t find(const char *dict, size_t size, const char *key, size_t &budget) {
    size_t i = 0;
    while (i + anchor <= size && budget >= anchor) {
        size_t span = size - i - anchor + 1;
        if (span > budget) span = budget;
        const char *p = static_cast<const char *>(memchr(dict + i, *key, span));
        if (!p) { budget -= span; break; }
        budget -= size_t(p - (dict + i)) + 1;
        if (budget < anchor) break;
        budget -= anchor;
        if (!memcmp(p, key, anchor)) return size_t(p - dict);
        i = size_t(p - dict) + 1;
    }
    return size;
}
} // namespace detail

inline size_t encode(const char *defaults, const char *value, uint8_t *out, size_t capacity) {
    using namespace detail;
    if (!defaults || !value || !out || capacity < 12) return 0;
    const size_t d = length(defaults), n = length(value);
    if (d > maxText || n > maxText) return 0;
    out[0] = 'V';
    out[1] = '1';
    put16(out + 2, n);
    put32(out + 4, crc(defaults, d));
    size_t used = 8, pending = 0, budget = 2 * 1024 * 1024;
    const auto literal = [&](size_t end) {
        const size_t count = end - pending;
        if (!count) return true;
        if (used + 2 + count + 4 > capacity) return false;
        put16(out + used, count);
        memcpy(out + used + 2, value + pending, count);
        used += 2 + count;
        return true;
    };
    for (size_t i = 0; budget >= anchor && i + anchor <= n;) {
        size_t ref = i;
        if (i + anchor > d || memcmp(defaults + i, value + i, anchor))
            ref = find(defaults, d, value + i, budget);
        if (ref == d) { i += anchor; continue; }
        while (i > pending && ref && value[i - 1] == defaults[ref - 1]) { --i; --ref; }
        size_t count = anchor;
        while (i + count < n && ref + count < d && value[i + count] == defaults[ref + count]) ++count;
        if (!literal(i) || used + 8 > capacity) return 0;
        put16(out + used, 0x8000u | count);
        put16(out + used + 2, ref);
        used += 4;
        i += count;
        pending = i;
    }
    if (!literal(n)) return 0;
    put32(out + used, crc(out, used));
    return used + 4;
}

inline bool decode(const char *defaults, const uint8_t *bytes, size_t n, char *value, size_t capacity) {
    using namespace detail;
    if (!defaults || !bytes || !value || !capacity || n < 12 || n > maxEncoded) return false;
    const size_t d = length(defaults), expected = get16(bytes + 2), end = n - 4;
    if (d > maxText || expected > maxText || expected >= capacity ||
        bytes[0] != 'V' || bytes[1] != '1' ||
        get32(bytes + 4) != crc(defaults, d) || get32(bytes + end) != crc(bytes, end)) return false;
    size_t used = 0;
    for (size_t i = 8; i < end;) {
        if (end - i < 2) return false;
        const unsigned tag = get16(bytes + i);
        i += 2;
        const size_t count = tag & 0x7fffu;
        if (!count || count > expected - used) return false;
        if (tag & 0x8000u) {
            if (end - i < 2) return false;
            const size_t ref = get16(bytes + i);
            i += 2;
            if (ref + count > d) return false;
            memcpy(value + used, defaults + ref, count);
        } else {
            if (count > end - i || memchr(bytes + i, 0, count)) return false;
            memcpy(value + used, bytes + i, count);
            i += count;
        }
        used += count;
    }
    if (used != expected) return false;
    value[used] = 0;
    return true;
}
} // namespace voicedelta
