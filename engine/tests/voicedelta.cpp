// 主机离线测试。可将默认规则文本的文件名作为第一个参数，实测改动后的大小。
#include "../src/voicedelta.h"
#include <stdio.h>
#include <stdlib.h>
#include <fstream>
#include <string>

using voicedelta::encode;
using voicedelta::decode;
using std::string;
static uint8_t data[voicedelta::maxEncoded + 1], again[sizeof data];
static char text[voicedelta::maxText + 2];
static unsigned checks;
#define CHECK(expr) do { ++checks; if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static size_t roundtrip(const string &dict, const string &value) {
    const char *d = dict.c_str();
    const size_t n = encode(d, value.c_str(), data, sizeof data);
    CHECK(n >= 12 && n <= value.size() + 14);
    again[n - 1] = 0xa5;
    CHECK(!encode(d, value.c_str(), again, n - 1));
    CHECK(again[n - 1] == 0xa5);
    again[n] = 0x5a;
    CHECK(encode(d, value.c_str(), again, n) == n && !memcmp(data, again, n));
    CHECK(again[n] == 0x5a);
    text[value.size() + 1] = '!';
    CHECK(decode(d, data, n, text, value.size() + 1));
    CHECK(value == text && text[value.size() + 1] == '!');
    text[value.size()] = '?';
    CHECK(!decode(d, data, n, text, value.size()));
    CHECK(text[value.size()] == '?');
    CHECK(!decode((dict + "!").c_str(), data, n, text, sizeof text));
    return n;
}

// 即使有正确的封包校验，解码器也应独立拒绝越界和非法段。
static void invalid(const char *dict, size_t n) {
    voicedelta::detail::put32(again + n - 4, voicedelta::detail::crc(again, n - 4));
    CHECK(!decode(dict, again, n, text, sizeof text));
}

int main(int argc, char **argv) {
    CHECK(voicedelta::detail::crc("123456789", 9) == 0xcbf43926u);
    CHECK(!encode(nullptr, "", data, sizeof data));
    CHECK(!encode("", nullptr, data, sizeof data));
    CHECK(!encode("", "", nullptr, sizeof data));
    CHECK(!decode("", nullptr, 12, text, sizeof text));
    CHECK(!decode("", data, sizeof data, text, sizeof text));
    CHECK(!decode(nullptr, data, 12, text, sizeof text));
    CHECK(!decode("", data, 12, nullptr, sizeof text));
    roundtrip("", "");
    roundtrip("", "最小\r\n最大\n");
    const string a = "互动/赛博鱼缸/1 = 喂食|投喂|撒鱼食\n";
    const string b = "互动/赛博草原/2 = 放牧|吃草\n";
    const string c = "互动/赛博星海/3 = 流星|看星星\n";
    const string dict = a + b + c;
    CHECK(roundtrip(dict, dict) == 16);
    CHECK(roundtrip(dict, "") == 12);
    roundtrip(dict, b + a + c + b);
    const size_t n = roundtrip(dict, "前缀" + c + a + "新条目\n");
    for (size_t i = 0; i < n; ++i) {
        CHECK(!decode(dict.c_str(), data, i, text, sizeof text));
        for (int bit = 0; bit < 8; ++bit) {
            data[i] ^= uint8_t(1u << bit);
            CHECK(!decode(dict.c_str(), data, n, text, sizeof text));
            data[i] ^= uint8_t(1u << bit);
        }
    }
    CHECK(!decode(dict.c_str(), data, n + 1, text, sizeof text));
    CHECK(!decode((a + c + b).c_str(), data, n, text, sizeof text));
    const size_t ref = roundtrip(dict, dict);
    again[10] = 255; again[11] = 255;
    invalid(dict.c_str(), ref);
    again[10] = 0; again[11] = 0;
    invalid(dict.c_str(), ref - 1);
    invalid(dict.c_str(), ref - 3);
    const size_t raw = roundtrip("", "ABC");
    again[10] = 0;
    invalid("", raw);
    again[10] = 'A';
    again[8] = 0;
    invalid("", raw);
    again[8] = 4;
    invalid("", raw);
    again[2] = 4;
    invalid("", raw);
    again[8] = 3;
    invalid("", raw);

    const string full(voicedelta::maxText, 'a');
    CHECK(roundtrip("", full) == voicedelta::maxEncoded);
    CHECK(roundtrip(full, full) == 16);
    CHECK(!encode("", (full + 'b').c_str(), data, sizeof data));
    CHECK(!encode((full + 'b').c_str(), "", data, sizeof data));
    string changed = full;
    changed[5000] = 'b';
    CHECK(roundtrip(full, changed) < 32);
    for (size_t i = 11; i < changed.size(); i += 12) changed[i] = 'c';
    roundtrip(full, changed);

    // 连续编辑同一份文本，每次均相对于固定的默认表保存。
    string value = dict;
    uint32_t seed = 1;
    for (int i = 0; i < 500; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const size_t pos = seed % (value.size() + 1);
        const size_t remove = (seed >> 10) % 30;
        value.replace(pos, remove, dict, (seed >> 15) % dict.size(), (seed >> 20) % 32);
        roundtrip(dict, value);
    }
    if (argc > 1) {
        std::ifstream file(argv[1], std::ios::binary);
        CHECK(file);
        file.read(text, sizeof text);
        const size_t size = size_t(file.gcount());
        CHECK(file.eof() && size > 64 && size <= voicedelta::maxText);
        const string rules(text, size);
        value = rules;
        value.insert(size / 2, "|新的说法");
        const size_t one = roundtrip(rules, value);
        value.erase(size / 4, 25);
        value.replace(size * 3 / 4, 15, "其他说法");
        const size_t three = roundtrip(rules, value);
        CHECK(one < 128 && three < 256);
        printf("rules %zu, one edit %zu, three edits %zu bytes\n", size, one, three);
    }
    printf("voicedelta %u checks OK\n", checks);
}
