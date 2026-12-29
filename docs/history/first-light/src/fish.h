#pragma once

#include <stdint.h>
#include <math.h>

// The host provides rgb(r,g,b) and the clipping pixel writer px(x,y,color).
namespace reef_fish {
static constexpr uint16_t inks[] = {
    rgb(37, 224, 254),  // A
    rgb(4, 145, 234),  // B
    rgb(152, 215, 248),  // C
    rgb(166, 47, 39),  // D
    0,  // E
    rgb(36, 63, 118),  // F
    rgb(243, 167, 0),  // G
    rgb(255, 226, 134),  // H
    0,  // I
    0,  // J
    rgb(12, 21, 51),  // K
    rgb(207, 111, 0),  // L
    rgb(71, 134, 182),  // M
    rgb(33, 53, 91),  // N
    rgb(255, 117, 20),  // O
    rgb(255, 251, 143),  // P
    0,  // Q
    rgb(232, 67, 23),  // R
    rgb(253, 44, 83),  // S
    rgb(255, 166, 30),  // T
    rgb(255, 245, 190),  // U
    rgb(142, 255, 250),  // V
    rgb(255, 253, 237),  // W
    0,  // X
    rgb(255, 227, 46),  // Y
    rgb(4, 82, 135),  // Z
};

// One cell per pixel, '.' leaves the underlying layer untouched.
// Tail and pectoral fin drawings progress from foreshortened to open.
static constexpr char clown[17][28] = {
    "...........KKKKKK..........",
    ".......KKKKROTOORK.........",
    "......KRROTTOOOROOKKK......",
    "....KKOTTKHWHKOTKHHWHKK....",
    "...KHKTTOKWWKTTTKHWHKHTTK..",
    "..KWKTORKWWWKTTTKWWWKOTTTK.",
    ".KWHKTOOKWWWKTTKWWWKOTKKTTK",
    "KWWKTOOKWWWKOOTKWWWKOKWKKOK",
    "KWWKTOOKWWWKOOOKWWWKOKKKKOK",
    "KCWKROORKWWKOOOKWWWKOOKKOOK",
    ".KCKROORKWWKOROKWWWKTOOOKKK",
    "..KNROROKWCKRROKWWCKORRRRK.",
    "...KKRRRKCCKRODKCCKRRRRKK..",
    ".....KDDKMCKRDDKMCKDKKK....",
    ".....KDDKKKKKKDKKKKK.......",
    ".....KKK....KDRDK..........",
    ".............KKK..........."
};

static constexpr char clownTail[3][10][8] = {
    {
        "...KK..",
        "..KTTK.",
        "..KHTOK",
        "..KTTOK",
        "..KROOK",
        "..KTORK",
        "..KRODK",
        "..KDKK.",
        "..KK...",
        "......."
    },
    {
        ".KK....",
        ".KTKK..",
        ".KTTOK.",
        ".KHOTRK",
        ".KTOTOR",
        ".KTOORR",
        ".KHTODK",
        ".KTOKK.",
        ".KRK...",
        ".KK...."
    },
    {
        ".KK....",
        "KHTKK..",
        "KTHTOK.",
        "KTROORK",
        "KHTTOTO",
        "KTROORR",
        "KHTORDK",
        "KTODKK.",
        "KRKK...",
        ".K....."
    }
};

static constexpr char clownFin[3][6][7] = {
    {
        "......",
        "..KKK.",
        "KKTTTK",
        "KROOO.",
        ".KK...",
        "......"
    },
    {
        "...KK.",
        ".KKHTK",
        "KTTTO.",
        "KROOR.",
        ".KDK..",
        "..K..."
    },
    {
        "...KK.",
        "..KHTK",
        ".KTTO.",
        ".KROD.",
        ".KRK..",
        "..K..."
    }
};

static constexpr char lemon[23][25] = {
    "......KKK...............",
    ".....KPPYKKK............",
    "....KPPYYYGGKK..........",
    "...KPYYGYYPPPYKK........",
    "...KYGGYWWYPPYKKK.......",
    "..KYGWWWYPPWPPKNNPK.....",
    "..KYYWKKWYPWPYKNNWPK....",
    "..KYWWKKWYPWYYKNNKYPK...",
    ".KPYKWWWWYWYYYKNNKWYPK..",
    ".KYKKYYYYWPYYYKPGGKPYYK.",
    "KYPNKYYYWPPYYYKGKWKKYYK.",
    "KPWNKYYPWPYYYYKGKKKKPYTK",
    "KYPNKYYWPPYYYGKYGKKGYKK.",
    ".KGKKYYPYYYGGGKNNKPYYK..",
    "..KYGGYPYYYGGTKNNKGKK...",
    "..KYYGGYYYGGTGKNNKK.....",
    "...KGGGYYGGTGKKYK.......",
    "...KGLGGGTTGKPGK........",
    "....KGLGTTGKKYGK........",
    ".....KGTGGK..KYGK.......",
    "......KGGK...KYGK.......",
    ".......KK.....KYGK......",
    "...............KKK......"
};

static constexpr char lemonTail[3][9][8] = {
    {
        "....K..",
        "...KPK.",
        "...KYYK",
        "..KWPYK",
        "..KCYGK",
        "..KWYYK",
        "...KYGK",
        "...KGK.",
        "....K.."
    },
    {
        "..KK...",
        ".KPYK..",
        ".KYYYK.",
        ".KWYYKK",
        ".KCWGYK",
        ".KWYYKK",
        ".KYYGK.",
        ".KYKK..",
        "..K...."
    },
    {
        ".KK....",
        "KPYKK..",
        "KYYYGK.",
        "KWYYYKK",
        "KCWYGYK",
        "KWYYYKK",
        "KYYYGK.",
        "KYGKK..",
        ".KK...."
    }
};

static constexpr char lemonFin[3][6][8] = {
    {
        ".......",
        "...KKK.",
        ".KKPPYK",
        "KPYGGG.",
        "KGGKK..",
        ".KK...."
    },
    {
        "....KK.",
        "..KPPYK",
        ".KPYGG.",
        "KPYGLK.",
        "KGLKK..",
        ".KK...."
    },
    {
        ".....K.",
        "...KPPK",
        "..KPYG.",
        "..KYGG.",
        "..KGLK.",
        "...KK.."
    }
};

static constexpr char tetra[8][16] = {
    ".....KKK.......",
    "...KKABKKK.....",
    ".KKZBVAAKKKKK..",
    "KVVWWWWVVAKWKK.",
    "KBAAABBZBAKKKVK",
    ".KSSSSSRVVVVKK.",
    "..KKDSSCKKKK...",
    "....KKK........"
};

static constexpr char tetraTail[3][6][6] = {
    {
        "..K..",
        "..KVK",
        "..KBK",
        "..KBK",
        "..KSK",
        "..K.."
    },
    {
        ".KK..",
        ".KVK.",
        ".KABK",
        ".KBKK",
        ".KSK.",
        ".KK.."
    },
    {
        "KK...",
        "KVKK.",
        ".KABK",
        ".KBKK",
        "KSSK.",
        "KK..."
    }
};

template<int Rows, int Columns>
inline void stamp(const char (&art)[Rows][Columns], int x, int y,
                  int cx, int cy, int dir, int scale) {
    const int x0 = cx + dir * x * scale - (dir < 0 ? scale - 1 : 0);
    const int y0 = cy + y * scale;
    for (int j = 0; j < Rows; ++j) {
        for (int i = 0; i < Columns - 1; ++i) {
            const char ink = art[j][i];
            if (ink == '.' || !ink) continue;
            const uint16_t color = inks[ink - 'A'];
            const int ax = x0 + dir * i * scale, ay = y0 + j * scale;
            px(ax, ay, color);
            if (scale == 2) {
                px(ax + 1, ay, color);
                px(ax, ay + 1, color);
                px(ax + 1, ay + 1, color);
            }
        }
    }
}

inline int beat(float t) {
    const float s = sinf(t);
    return s < -0.4f ? 0 : s > 0.4f ? 2 : 1;
}
} // namespace reef_fish

// kind 0 = clownfish, 1 = lemon butterflyfish, 2 = neon tetra.
// dir is +1 to face right or -1 to face left. scale is 1 or 2.
inline void fish(int kind, int cx, int cy, int dir, float phase, int scale) {
    using namespace reef_fish;
    const int tailFrame = beat(phase);
    const int finFrame = beat(phase * 0.67f + 1.7f);
    // A slight lift on the recovery stroke keeps the narrow tail root joined.
    const int lift = cosf(phase) > 0.5f ? 1 : 0;
    if (kind == 0) {
        stamp(clownTail[tailFrame], -16, -4 - lift, cx, cy, dir, scale);
        stamp(clown, -10, -8, cx, cy, dir, scale);
        stamp(clownFin[finFrame], 0, 0, cx, cy, dir, scale);
    } else if (kind == 1) {
        stamp(lemonTail[tailFrame], -15, -4 - lift, cx, cy, dir, scale);
        stamp(lemon, -9, -11, cx, cy, dir, scale);
        stamp(lemonFin[finFrame], -1, 0, cx, cy, dir, scale);
    } else {
        stamp(tetraTail[tailFrame], -9, -3, cx, cy, dir, scale);
        stamp(tetra, -5, -4, cx, cy, dir, scale);
    }
}
