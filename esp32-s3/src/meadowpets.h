#pragma once
#include <math.h>
#include <stdint.h>
#include "pixels.h"

// 原创田园像素图。每行 48 格，编译期每两个格子合成一个字节。
// . 空 O 棕边 D 暗部 M 半影 B 主色 S 向阳 H 奶油色 W 白 K 墨色
// P 胭脂 R 栗色 Y 金黄 X 杏色 L 天青 A 辅色 F 肤色
namespace meadowpets {
enum Tone { Clear, Edge, Dark, Mid, Body, Sun, Cream, White, Ink,
            Rose, Russet, Gold, Apricot, Sky, Accent, Skin };
constexpr uint8_t shade(char p){
    return p=='.'?Clear:p=='O'?Edge:p=='D'?Dark:p=='M'?Mid:p=='B'?Body:
           p=='S'?Sun:p=='H'?Cream:p=='W'?White:p=='K'?Ink:
           p=='P'?Rose:p=='R'?Russet:p=='Y'?Gold:p=='X'?Apricot:
           p=='L'?Sky:p=='A'?Accent:Skin;
}
constexpr uint8_t pairAt(const char *p,int i){
    return uint8_t(shade(p[2*i])|(shade(p[2*i+1])<<4));
}
struct Row {
    uint8_t packed[24];
    constexpr Row(const char (&p)[49]):packed{
        pairAt(p,0),pairAt(p,1),pairAt(p,2),pairAt(p,3),pairAt(p,4),pairAt(p,5),
        pairAt(p,6),pairAt(p,7),pairAt(p,8),pairAt(p,9),pairAt(p,10),pairAt(p,11),
        pairAt(p,12),pairAt(p,13),pairAt(p,14),pairAt(p,15),pairAt(p,16),pairAt(p,17),
        pairAt(p,18),pairAt(p,19),pairAt(p,20),pairAt(p,21),pairAt(p,22),pairAt(p,23)}{}
    uint8_t at(int i) const { return (fishrom::read8(packed+(i>>1))>>((i&1)*4))&15; }
};
alignas(4) static constexpr Row drawings[20][32] FISH_ROM = {
    { // 0 金鱼
        "................................................",
        "................................................",
        "..........................OOO...................",
        ".......................OOODDDOO.................",
        "......................ODMMMMDDDO................",
        "..OOOO...............ODMHHHHSMDDOO..............",
        ".ODDDDO..............ODMSMMMMSMDDDOO............",
        "..ODMDDOOO..........ODMMMMBBBBBBBBMMOOO.........",
        "..ODMMMDDDO.......OOMBBSSSSSSSSSSSSSBBBOO.......",
        "...ODMHHDDDO.....OMSSSSYYYYYHHHHSSWSSSSSBO......",
        "....OMMMHHDDO...OMSSYYYSSSSSSSHSSSSSSSSSSBOO....",
        "....ODMBMMHHDOOOBSSYSSSSSSSSSSSSSSSSSHSSSSBBO...",
        ".....OMBBBMMHDDMBSSSSSSSSSSSSSSSSSSHKKKHSSBBO...",
        ".....OSMBBBMMDDBBBBSSSSSSSSSSSSSSSSHWWKKBBBBBO..",
        ".....ODSSBBBMMMBBBBBBSSSSSSSSSSSSSSHWKKKBBBBBO..",
        ".....ODMMSSSBBMBBBBBBBBBBSBBBBBPBBBHKRRKBBBBBO..",
        ".....ODMMBBBSSMBBBBBBSBBBBBSSSPBBBBHKKYHBBBBBO..",
        ".....OMMBBBBBBMMBBBSBBBBDSSMMMDBBBBBBHBBBBBBMO..",
        ".....OMMBBBBBMDMMBBBBBBDSMBBMMDBBBBPPPBBBOBODO..",
        ".....OMMBRBMMDDMMMBBBBDSMBMMMDDPBBBBBBBBBBOMO...",
        "....ODMBRBMMDDDDMMMMBBMMMMMDDDBBBBBBBBBBMMMDO...",
        "....ODBRMMMDDOOODMMMMDDDDDDDBBBBBBBBBMMHHMDO....",
        "...ODMRMMDDDO...ODDMMMMDDDMMMMMMHHHHHHHHDDO.....",
        "...ODRMDDDDO.....ODDDMMMMHHHHHHHHHHHHMDDDO......",
        "..ODDDDDDOO.......OODDDMMMMMHHHHHHMMDDDOO.......",
        "..ODDDDOO...........OOODDDDDDDDDDDDDOOO.........",
        ".ODDOOO................OORRRRRRROOOO............",
        "..OO...................ORRRRROOO................",
        "......................ORRROOO...................",
        ".......................OOO......................",
        "................................................",
        "................................................",
    },
    { // 1 孔雀鱼
        "................................................",
        "................................................",
        "..OO............................................",
        ".ODDOOOO........................................",
        ".ODDDDDDOO......................................",
        "..ODADDDDDO......OOOOO..........................",
        "..ODAAAADDDOO...ODDDDDOOOOO.....................",
        "...ODAAAADDDDO...ODDDDDDDDDOO...................",
        "...ODAKHAAAADDO...ODDXXXXXXDDOOOOOOOO...........",
        "...ODDAAAAAAADDO...ODDDDMMBBBBBBBBBBMOOO........",
        "....ODABBBKHAADDO..OOMSSSSHHHHHHHSSWSSSBOO......",
        "....ODDBBBBBBAADDOOMSSSSSSSSSSSSSSSSSSSSSBOO....",
        "....ODDABBBBBBAADDBSSSSSSSSSSSSSSSSSSSSSSSBBO...",
        "....ODDABBBBBBBAAMBBBSSSSSSSSSSSSSSSSSHWKBBBO...",
        "...ODDDAAKHBBBKHDBBBBBHHHHHHHHHHHHHSBBKKKBBBBO..",
        "...ODDAAAHHHBBBBDAAHHHAABBBBBDSSBBBBBBHKRBBBDO..",
        "...ODDHHHBBBHHHBDMMALLLLLLDSSSMMDBBBBBBBBBBMDO..",
        "...ODDAABBBKHBBBBDMMBAAAADSMMBMMDABBBPPPBBMDO...",
        "..ODDDAABBBBBBAADDDMMMMBDSMBBMMDDAAABBPPMMDO....",
        "..ODDAKHBBBBAADDDOODDMMMMMMMMDDDMMMMMPMMDDO.....",
        "..ODDAABBAAADDDDO..OODDDDDDDDDPPPPPPPDDDOO......",
        "..ODDAAAADDYDOOO.....OOODDDDDDDDDDDDDOOO........",
        ".ODDAAAAYYYDO...........OOOOOOOOOOOOO...........",
        ".ODDADYYDOOO....................................",
        "..OYYYDDO.......................................",
        "...ODOOO........................................",
        "....O...........................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 2 灯鱼
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "......................OOOOO.....................",
        "...O.................OBBBBBO....................",
        "..OMOO..............OBSSSSSBO...................",
        "...OMMO.............OBBBBBBSBOO.................",
        "...OMMMOO..........OBBBBBBBBSSBOOOOOO...........",
        "...OMSMMMO.......OOOMMBBBSSSSSSSBBBBMOOOO.......",
        "....OMSSMMOO..OOOBSSSSSSHHHHHHHSSWSSSSSBBOO.....",
        ".....OMMSSMMOOMBSSSSSSSSSSSSSSSSSSSSSSSSSBBO....",
        ".....OMMMMSMMMBBBSSXWWWWWWWXXXXXXXXXSSHWKBBBO...",
        ".....OMMMMMMDBBXXXXAAAAAASSSSSSSSSSSBBKKKBBBBO..",
        "......OMMMMMAAAAAAAAAAAAAAAAAAAAABBBBBHKRBBBDO..",
        ".....OMMMDMMDMAAAKKKKKKKKKKKKKKKDSSBBBBBBBBMDO..",
        ".....OMMDMMMMDDAAAAAAAAAAAAAADSSSMMBBBBBMMDDO...",
        "....OMMDMMMOOOODDMAAAAAAAAAADSMMBMMDMMMMDDOO....",
        "....OMDMMMO....OODDAAAAAAAMMSMBBMMDMDDDDOO......",
        "...OMMMMOO.......OOODDDDDDPMMMMMDDDDDOOO........",
        "...OMMOO........ORRRRRRRRRDDDDDDDOOOO...........",
        "..OMOO.........ORRRRRRRRRROODDDOO...............",
        "...O............OOOOOOOOOO..OOO.................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 3 斗鱼
        "................................................",
        "................................................",
        ".......OOOO.....................................",
        "...OOOODDDDOOO.OOO.....OOOO.....................",
        "..ODDDDDDDDDDDODDDOOOOODDDDO....................",
        "...ODDRRRDDDDDDDDDDDDDDDDDDDO...................",
        "...ODDRRRRRRDDDMMMDDDDDMMMDDDO..................",
        "....ODDRHRRRRDDDMMMMMMMMMMMMDDOOOOOOOO..........",
        "..OODDDDRARRRRDDMMMMMMMMMBBBBBBBBBBBBMOOO.......",
        ".ODDDDDRRRAARRRDDMMMMSSSSSHHHHHHHSSWSSSSBOO.....",
        ".ODDRRRRRRRRARRRDDMSSSSSSSSSSSSSSSSSSSSHSSBO....",
        "..ODDRHARRRRRARRRMBSSSSSSSSSSSSSSSSSSHKKKHBBO...",
        "..ODDRRRAAARRRARMBBLSSSLSSSLSSSSSSSSSHWWKKBBBO..",
        "...ODDRRRRRAAARAMBBBLBBBLSSSLSSSSSSSBHWKKKBBBO..",
        "...ODDRRRRRRRRAAMBBBBLBBBLBBBLBBBBDBBHKRRKBBBO..",
        "...ODDDRHAAAAAAAMMBBLBBBLBBBLBBBBDBBBHKKYHBBMO..",
        "..ODDDRRRRRRAAAADMMMLBBBLBBBLSSSBDBBBBBHBBMMDO..",
        ".ODDDDRRAAAARRRAADDMMMMBBBDSSMMMDBBBBPPPMMDDO...",
        ".ODDDHAARRRRRRARRADDDMMMMDSMBBMMDDDMMMMMDDDO....",
        "..ODRRRRRRRRRARRADRRDDDDDSMBMMMDDMMMMDDDDOO.....",
        "...ODRRRRRRRARRRADRRRRRDMMMMMDDDYDADDDOOO.......",
        "....ODDDRRAARRRADDRRRRRDDDDDDDOOYOAOOO..........",
        "....ODDRRARRRRDADRRRRRRAADDDOO.OYOAO............",
        "....ODDRHRRRDDADDRRRRRARRROO..OYO.OAO...........",
        "...ODDRRDDDDDDHDDRRRRARRRO....OYO.OAO...........",
        "...ODDDDDDDODDDDDRRRARROO....OYO..OAO...........",
        "...ODDDDDDO.ODDDRRRRROO......OYO.OAO............",
        "....OOODDO...ODORRROO........OYO.OAO............",
        ".......OO.....OOROO.........OYO...O.............",
        "................O............O..................",
        "................................................",
        "................................................",
    },
    { // 4 神仙鱼
        "................................................",
        ".........................OO.....................",
        "........................ODDO....................",
        ".......................ODDDDOO..................",
        ".......................ODDBDDDO.................",
        ".......................ODBSBDDDO................",
        ".......O..............ODDSBBBBDDO...............",
        "......ODOO...........ODDBSOOBBBDDO..............",
        "......ODDDO..........ODBSBOOOABBDDO.............",
        ".......ODDDO.........ODBDBOOOABBBBDO............",
        ".......ODDDDO.......ODBDDBOOOABBBBBDO...........",
        ".......ODDBDDOO....ODBDDBBOOOABBBHHHHOO.........",
        "........ODBBBDDO..ODBDDDBOOOOAHHHHHHHHDO........",
        "........ODDBBBDDOODBSDDDBOOOHAHHHHHWKHBDO.......",
        ".........ODDBBBBDDBSBDDBBOOOAHHHHHKKKHHBDO......",
        ".........ODDBBBBBBBBBDDBBOOOAHHHHHHKRHHBBDO.....",
        ".........ODDBBBBDDBBBDDBBOOOSSSHHHHHHHHHDO......",
        "........ODDBBBBBBDDDBDDBBDSSMMMHHHHHHHDDO.......",
        "........ODDBBBBBDODDDDDDDSMBBMMDHHHHHDDO........",
        "........ODDBBBDDO.ODDDBDSMBMMMDHRHBYDOO.........",
        ".......ODDBBBDOO...OODDMMMMMDDDHRDDYO...........",
        ".......ODDBDDO.......ODDDDDDDHHRDDDYO...........",
        ".......ODDDOO.........ODDDDOHHBRDDYO............",
        "......ODDDO...........ODDBOHBBDROOYO............",
        "......ODOO.............ODBHBBDRO.OYO............",
        ".......O...............ODDBBDDRO.OYO............",
        ".......................ODDBDDOROOYO.............",
        "........................ODDOOOROOYO.............",
        "........................ODO..ORO.O..............",
        ".........................O...ORO................",
        "..............................O.................",
        "................................................",
    },
    { // 5 虾
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "...................OOOOOOO..............OO......",
        "................OOOBBBBBBBOOOOO......OOOMMO.....",
        "..............OOBBBBBBBBBBBBBBBOOOOOOMMMMO......",
        ".............ODBBBBDBHBBBBBBBBBBBHWKMMMMMO......",
        "..OO........OOBHDBHBBHDBBDBBBBBMMKKKMMMMO.......",
        ".ORROOO...OOBBBBDBHBBBBBHBBHBBBMMHKRMMMMO.......",
        ".ORRRRROOOBDBBDBDBBDBBBBDBBHBBBBMMMMMMMO........",
        "..ORRRRRRBBDHBDDBDBDBDBBDBBBHBBBMMMMMMO.........",
        "..ORRHHRDHBDBHBBDDDDDBBBDBBBHBBBMMMMMO..........",
        "...ORRRHHDHBDDDDDOOXODDBDBBBHSBBBMMOO...........",
        "...ORRRRRBRDOOXOOOXO.ODBDBBBBBSBBMDRO.OO........",
        "....OORRBRRROOXO.OXO.OXDDDBBBBBSBDOOROSSO.......",
        "....ORRBRRRO.OXO.OXO.OXOODDBBBBBSDOSRSOOOO......",
        "...ORRBRRRROOXOOOXOOOXOOOXODDDDDOSSOROORRRO.....",
        "...ORRRRROORRRORRRORRRORRRORRROO.OO.ORROOO......",
        "....ORRRO..OOO.OOO.OOO.OOO.OOO.......OO.........",
        ".....OOO........................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 6 螃蟹
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "...O.....O............................O.....O...",
        "..OHO...OBO..........................OHO...OBO..",
        ".OBHBO.OBBBO........................OBHBO.OBBBO.",
        ".OHBBO.OBYBO......O.........O.......OBHBO.OBYBO.",
        ".OHBBBOBBBBO.....ODO.OOOOO.ODO......OHBBBOBBBBO.",
        ".OHBBBBBBBBO....OHWKODDDDDOHWKO.....OHBBBBBBBBO.",
        ".OBHBBBBBBBO...OOKKKBSSSSSBKKKOO....OBHBBBBBBBO.",
        ".ODBBBBBBBDO.OOMSHKRHHHHHHSHKRSBOO..ODBBBBBBBDO.",
        ".ODDBBBBBDDOODSSSSDSSOSSSOSSDSSSSBO.ODDBBBBBDDO.",
        ".ODDDDBDDDDBDBSSSSSSSSOOOSSSSSSSSBBOBDDDDBDDDDO.",
        "..ODDDDDDDBDMBBSSSSSSSSSSSSSSSSSBBBBDBDDDDDDDO..",
        "...OOODORRRDBBBBBBBSSSSSSSSSBBBBBBBBBRRRODOOO...",
        ".....OORBBBDMBBBPPPBBBBBBBBBPPPBBBBDBBBBROO.....",
        "....ORRORRRDMMBBBBBBBOBBBOBBBBBBBBMDBRRRORRO....",
        "...OROORBBBODMMBBBBBBBOOOBBBBBBBBMDROBBBROORO...",
        "....OORORRBBDDMMMBBBBBBBBBBBBBBMMDDBBBRROROO....",
        "....ORORBBRRRDDMYYYMMBBBBBBMMYYMDDORRRBBRORO....",
        ".....OORRROOOOODDMMYYYYYYYYYYMDDOO.OOORRROO.....",
        ".....ORORO.....OODDDDDDDDDDDDDOO......ORORO.....",
        "......ORO........OOOODDDDDOOOO.........ORO......",
        "......ORO............OOOOO.............ORO......",
        ".......O................................O.......",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 7 龟
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "...................OOOOO........................",
        "..............OOOOODAMMDOOOOO...................",
        "............OODMBAAYYYAABBBBDOO.................",
        "..........OOMBASDDDDADDDDSASSBBOO...............",
        ".........ODDAAAAADDDDDDDAAAAADSSBO..............",
        "........OMSAAYYYAASSDSSAAYYYAASSSBOOOOOOOOO.....",
        ".......OMBDDAAAAADDSASDDAAAAADDSSBBSSSSSSSSO....",
        ".......OBBBDDDADDAAAAAAADDADDDSSBBBBHHHHHSSSO...",
        "......OMBBBADDDDDAAAAAAADDDDDDABBBBBSSSSHWKSSO..",
        "......OMBDAAADDBAAAYYYAAABDBDAAADBBBSSSSKKKSSO..",
        "......OMBAYYYABDDAAAAAAADDBBAYYYABBBSSSSHKRSSSO.",
        "..OOOODMDDAAADDBDAAAAAAADBBDDAAADDBMSSSSSSSSSO..",
        ".ODDDDDDMDDADDBBDDDDADDDDBBBDDADDBMDSSSSSSSOOO..",
        "..OODDDDMDDDDDBBBDDDDDDDBBBBDDDDDMMSSSSSSSOSDO..",
        "....OOODHHHDMMBBBBBBDBBBDDDDDDDMMHHSSSSSSSSDO...",
        ".......OODDHHHMMMMBBBBBDDDDSDMMHHDDDDDDDDDDDO...",
        "........OMDDMMHHHHHHHHHDDDSDDHHDDDDDDDDDDDOO....",
        ".......OMMMMDDDMMMMMMMDDDDSDDDDOOOOODDDOOO......",
        "......OMMMMMMMDDDDDDDDDDDSDDDOO.....OOO.........",
        ".....OMMMMMMOOOOOOODDDDSSDDOO...................",
        "......OOMMMO.......ODDSDDDO.....................",
        "........OOO........ODDDDOO......................",
        "....................ODOO........................",
        ".....................O..........................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 8 水母
        "................................................",
        "................................................",
        "......................OOOOO.....................",
        "..................OOOODMMMDOOOO.................",
        "...............OOOMMBBBBBBBBBBMOOO..............",
        "..............ODMBSSSSSSSSSSSSSBBDO.............",
        ".............OMSSSSLLWHHHHHSSSSSSSBOO...........",
        "............OSSSSLLSSSSSSSSSSWSSSSSSBO..........",
        "...........OBSSLLSSSSSSSSSSSSSSWSSSSBBO.........",
        "..........OBBSLSSSSSSSSSSSSSSSSSSSSSBBBO........",
        ".........OMBBSLSSSSSSSSSSSSSSSSSSWSSBBBO........",
        ".........OMBBLBWSSHWKSSSSSSSHWKSSSBBBBBO........",
        ".........OBBBLBBBSKKKSSSSSSSKKKSBBBBBBBBO.......",
        "........ODMBLBBBBBHKRBBBBBBBHKRBBBBBBBBDO.......",
        "........ODBBBBBBBBBBBBOBBBOBBBBBBBBBBBBDO.......",
        "........OBBBBBBPPPBBBBBOOOBBBBBPPPBBBBBBO.......",
        "........OBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBO.......",
        "........OBBHHHBBBHHHBBBHHHBBBHHHBBBHHHBBO.......",
        ".........OBBBBBOBBBBBOBBBBBOBBBBBOBBBBBO........",
        "..........OOOOO.OOOOO.OOOOO.OOOOO.OOOOLO........",
        "...........O........................OLO.........",
        "..........OPO......................OLO..........",
        ".........OPO......................OLO...........",
        ".........OPO....O..............O...OLO..........",
        "..........OPO..OLO............OPO..OLO..........",
        "...........OPO.OLO....O....O...OPO.OLO..........",
        "...........OPO..OLO..OPO..OLO..OPO..OLO.........",
        "..........OPO..OLO...OPO.OLO...OPO..OLO.........",
        "...........O...OLO..OPO...O...OPO..OLO..........",
        "................O...OPO........O...OLO..........",
        ".....................O..............O...........",
        "................................................",
    },
    { // 9 河蚌
        "................................................",
        "................................................",
        "................................................",
        "...................OOOOOOOO.....................",
        ".................OODDDDDDDDOOOOOO...............",
        "...............OODDBBBBBBBDDDDDDDOO.............",
        ".............OODBBHHHHHHHHHBBBBBBDDOO...........",
        "...........OODBBHHBBBBBBBBBBBBBBBBDDDOO.........",
        ".........OODBBHHBBBBBBBBBBBBBBBBBBBBBDDO........",
        "........ODDSHHBBBSSBBBBSBBBBSSBBBSSSBBDDO.......",
        ".......ODBHHBBSSSSBSSBBSBBSSBSSSSBBBBBBBDO......",
        "......ODBBBBBBBBBDDDDDDDDDDDBBBBBBBBBBBBBDO.....",
        "......OBBBBBBDDDDDMOWWWWDDDDDDDDBBBBBBBBBDO.....",
        ".....OBBBDDDDDDDOOOOWWWWWWWSBOODDDDDBBBBBDDO....",
        "....ODDDDDDDDOOOOOOWWWWWWWWWBPPOODDDDDDDBBDDO...",
        ".....OOODDDOOOOOPPPDWWWWWWLBBDPPPPOODDDDDDOO....",
        ".....OODOOOPPPPPPPPPWLLWWLWBBPPPPPPPPPDDDO......",
        "....ODOOOPPPPPPPPPPPDWWLLWBBDPPPPPPPPPPPOOO.....",
        ".....OMMOOOOPPPPPPPPDDMWMMMDDPPPPPPPPPOOMDDO....",
        "......OOMMMMOOOOPPPPPDDDDDDDPPPPPOOOOOMMMMO.....",
        "........ODDMMMMMOOOOOOOODOOOOOOOOOOOMMMMDO......",
        ".........OOXXDMMMMMMMMMMMOOOOOOOOOMMMMDOO.......",
        "...........OOXXXDMMMMMMMMMMMMMMMMMMMDDO.........",
        ".............ODDXXXDDDDDDDMMMMMMMMDDOO..........",
        "..............OODDDXXXXXXXXXXXDDDDDO............",
        "................OOODDDDDDDDDDDDDOOO.............",
        "...................OOODDDDDOOOOO................",
        "......................OOOOO.....................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 10 海星
        "................................................",
        "........................O.......................",
        ".......................ODO......................",
        "......................ODDDO.....................",
        ".....................ODDBDO.....................",
        ".....................ODHBBDO....................",
        "....................ODYYYBDO....................",
        "...................ODDBYBBBDO...................",
        "...................ODBBBBBBDDO..................",
        "................OOODBBBBBBBBDOOO................",
        "..........OOOOOODDDDBBBBBBBBDDDDOOOOOO..........",
        ".......OOODDDDDBBBBBBBBBBBBBBBBBBDDDDDOOO.......",
        "......ODDBBBBHBBBBBBBBBBBBBBBBBBBBHBBBBDDO......",
        ".......ODDBBYYYBBBBHWKBBBBHWKBBBBYYYBBDDO.......",
        "........ODDBBYBBBBBKKKBBBBKKKBBBBBYBBDDO........",
        ".........OODBBBBBBBHKRBBBBHKRBBBBBBBDOO.........",
        "...........ODDBBBBBBBOBBBOBBBBBBBBDDO...........",
        "............OODBPPPBBBOOOBBBBPPPBDOO............",
        "..............ODBBBBBBBBBBBBBBBBDO..............",
        "..............ODBBBBBBBBBBBBBBBBDO..............",
        "..............ODBBBBBBBBBBBBBBBBDO..............",
        ".............ODDBBBBBBBBBBBBBBBBDDO.............",
        ".............ODDBHBBBBBBBBBBBBHBBDO.............",
        ".............ODBYYYBBBBDDDBBBYYYBDO.............",
        ".............ODBBYBBBDDOOODBBBYBBDO.............",
        "............ODDBBBBDOOO...OODDBBBDDO............",
        "............ODDBBDOO........OOOBBDDO............",
        "............ODDOOO.............OODDO............",
        ".............OO..................OO.............",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 11 章鱼
        "................................................",
        "......................OOOOO.....................",
        "..................OOOODMMMDOOOO.................",
        "................OOMMBBBBBBBBBBMOO...............",
        "..............OOMBSSSSSHHHHSSSSBBOO.............",
        ".............OMSSSSSHHHSSSSSWSSSSSBO............",
        "............OMSSSHHHSSSSSSSSSSSSSSSBO...........",
        "...........OMSSSHSSSSSSSSSSSSSSSSSSSBO..........",
        "..........ODBBSHSSSSSSSSSSSSSSSLSSSBBBO.........",
        "..........OMBBHSSSSSSSSSSSSSSSSSSLBBBBO.........",
        "..........OBBBBBBSSSSSSSSSSSSSLSBBBBBBBO........",
        ".........ODMBBBBBBBBBBBBBBBBBBBBBBBBBBDO........",
        ".........ODMBBBBBHWKBBBBBBBBHWKBBBBBBBDO........",
        ".........ODMBBBBBKKKBBBBBBBBKKKBBBBBBBDO........",
        "..........OMMBBBBHKRBBBBBBBBHKRBBBBBBMO.........",
        "..........ODMMBBBBBBBOBBBOBBBBBBBBBBMDO.........",
        "..........ODMMMPPPBBBBOOOBBBBBPPPBMMMDO...O.....",
        ".......O...ODMMMMMMBBBBBBBBBBBBMMMMMDO...OBO....",
        "......OBO..OBDMMMMMMMMMMMMMMMMMMMMMDOBO..OBO....",
        "......OBO..OMBDDMMMMMMMMMMMMMMMMMDDOOBO.OBMO....",
        "......OMBO.ODBOBDDMMMMMMMMMMMMMDDOOOBMO.OBDO....",
        "......ODBBOODMBBMDDDDDDDDDDDDDDMBBOBBDOOBMDO....",
        "......ODMBBBBHBBBDMBBBDDDDDOBDMDDMBBBDBBBHO.....",
        ".......OHMOBBDMDBBHMOBDOOODBBODMBDMBBBBOMDO.....",
        ".......ODDDMMDDDMBDDDMDO.ODMMDDDMMDMMBMDDO......",
        "........OOODDOOODMDOODDO..ODDOOODDODDMDOO.......",
        "...........OO...ODO..OO...ODO...OO.OODO.........",
        ".................O.........O.........O..........",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 12 蝾螈
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "....................OO.....................OO...",
        "...................OPYO...................OYPO..",
        "..O.................OPO...................OPO...",
        ".ODO.................OPO.......OOO.......OPO....",
        ".ODDOO................OPO...OOODDDOOO...OPO.....",
        "..ODDDO...OOOOO.....OOOOPOOOMSHHHHSSBOOOPO......",
        "..OPPDDOOODDDDDOOOOODDDDRPSSSSSSSSSWSSSPROOOO...",
        "..ODDPPDDDDDDDDMBSSHPYPPHMSHWKSSSSSHWKSBOPPYPO..",
        "..ODDDDPPPPPDSSSSSSSSRRRPMBKKKSSSSSKKKBBPRRRO...",
        "...ODDDSSDDMBSSSSSSSSSSSDMBHKRBBBBBHKRBBDOOO....",
        "...ODDDDDSSBBBBBSSSSSSSSPMMBBBOBBBOBBBBMPO......",
        "....OODDDDDMBBBBBBBBBBBPBPPPBBBOOOBBBPPPOPOO....",
        "......OODDDMMBBBBBBBBPPRRBDDMMMMMMMMMDDORRPPO...",
        "........OOODDMMBBBBBPYRBBBBBDDDDDDDDDOO.OORYPO..",
        "...........OODDMMMMMMRMMMMMMMMDDDDOOO.....ORO...",
        ".............OODDDDDDDDDDDDDDDOOOO.........O....",
        "...............OSOOODDDDDSOOOO..................",
        "...............OSOO.OOOOOSOO....................",
        "..............OMOSSO...OMOSSO...................",
        "..............OMMMMMO..OMMMMMO..................",
        "...............OOOOO....OOOOO...................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 13 螺
        "................................................",
        "................................................",
        "................................................",
        ".................OOOOO..........................",
        "..............OOODMMMDOOO.......................",
        "............OOMMBBBBBBBBMOO.....OOO.....OOO.....",
        "...........OMBSSSHHHHHSSSBBOO..OHWKO...OHWKO....",
        "..........OSSSHHHHHSSSSWSSSSBO.OKKKO...OKKKO....",
        ".........OSSHHSSSSYDSDSSSSSSSBOOHKRO...OHKRO....",
        "........OMDHSSSSYSSSSSDDSSSSSBO.OBOO...OBOO.....",
        ".......OMBHSSSSYSSSSSSSSSDSSSBBOODBDOOOOBO......",
        ".......OMBDSSSYSSSSYYSSSSSDSBBBODDBSSDDBOO......",
        ".......OBBBBBSYSSYYYSYYSSSDBBBBBDDSBSSBSDDO.....",
        "......ODMDBBBYBBBYBBBBYBBBBBBBBDDDSBSBSSDDO.....",
        "......ODMBBBBYBBBYBYBBBYBBBDBBBDDDSSBBSSDDO.....",
        "......ODMDBBBYBBBBYYBBBYBBBDBBBDDSSSBSSSDDO.....",
        ".......OMMDBBBYBBBBBBBBYBBBBBBMDSSOSSSOSDDO.....",
        ".......ODMMBBBBYBBBBBBYBBBDBBMDDSSSOOOSSDO......",
        ".......ODMMDBBBBYBYYYYBBBBDBMMDDSSSSSSSSDO......",
        "........ODMMDMMBBBBBBBBBDMMMMDSSSSSSSSSSDO......",
        ".........ODMMMDMMMMMMMMDMMMMDSSSSSSSSSSSDO......",
        "......OOOOODMMMMDMDMDDMMMMMDSSSSSSSSSSDDDO......",
        "...OOODSSSSSDDMMMMMMMMMMMDDSSSSSSSSSDDDDO.......",
        "..ODDDDDDDDDDDDDDDDDDDDDDSSSSSSSSSDDDDOO........",
        "...OOOOODDDDDDDDDDDDDDDDDDDDDDDDDDDDDO..........",
        "........OOOOOOOOOOOOOOOOOOOOOOOOOOOOO...........",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 14 虾米
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        ".........................OOOOOO.................",
        "........................ODDDDDDOOOOOO...........",
        "....................OOOODLDDDHHHHBHWKO..........",
        "..................OODLLDLBHHHBBBBHKKKOOO........",
        "................OOLOLLLDDDBBBBBBBBHKRBDDO.......",
        "....OOO........OLLLDLHLDDDBBYBYBBBBBBBBDDO......",
        "...OMMMOOO...OODLHLDLHLDLDDBBAAAAAAAABDDO.......",
        "...OMMMMMMO.ODLDLHLDLHLDDLAAABBBYBBBDDDO.OO.....",
        "...OMXMMMMMOOLLDLHLLDLLLDDDDBBBBBBXXXDOOOXXO....",
        "...OMMXXMMMLDLHLDDLDDDDDDDDDDDDHDDDDDXXXXOO.....",
        "....OMMMXXDLLDHLLDDOOAOOAOODDDDDHHOOOOOOO.......",
        ".....OMMMDDHLDDDDDAOAO.OAOAOOOAOAOHOOOHHO.......",
        ".....OMMMMDHLLDOOXOOXOOXOOXOOXOOXOOHHHOO........",
        "...OOMMMLLLMDMOOAOOAOOAOOAOOAOOAO..OOO..........",
        "..OMMLLLMMMMMOAAOAAOAAOAAOAAOAAO................",
        "..OMMMMMMMMOO.OO.OO.OO.OO.OO.OO.................",
        "..OMMMMMMMO.....................................",
        "...OOOOOOO......................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 15 魔鬼鱼
        "..................OO............................",
        ".................ODDOOOOO.......................",
        "..................ODDDDDDOO.....................",
        "...................ODDDDDDDOO...................",
        "....................ODDSSSDDDO..................",
        "....................ODDBBBSSDDO.................",
        "....................ODDBBBBBSDDOO...............",
        "...................ODDDBBBBBBSSDDO..............",
        "...................ODDDBBBBBBBBSDDOO............",
        "...................ODDBBDDDDDDDDDDDDOOO......O..",
        "...................ODDDDDDDDBBBBBBMDDDDOO..OODO.",
        "................OOODDDDBBBBBBHBBBBBBBMMDDOODDDO.",
        ".O............OODDDDDBBBHBHBBBBBBBBBBBBMMDDDDO..",
        "ODOO........OODDDMBBBBBBBBBBHBBBHBBBHWKBMMDDDO..",
        ".ODDOOO...OODMMMBBBDDMMMMMDDBBBBBBBBKKKMMMDDO...",
        "..OODDDOOODMMMBDDMMHSSSSSSSSMMDDDMMMHKRMMKMDO...",
        "....OOAADDDAAMMMDDMMBBBBBBBBSSSMDDMMMLLLKMDO....",
        "......OOAAAOOOOODDDMMMBHBBBBBBMMMDLLHHHLKDO.....",
        "........OOO.....ODDDMMMBBBHBBMMMMLDDHHHLDDOOO...",
        ".................ODDMMMBBBBBMMMMLDDHHHMMMMDDDOO.",
        ".................ODDMMHBHBBMMMMLDLLDDDDDDMMDDDDO",
        ".................ODDMMBBBMMMMDLDOOOOOODDDDDDDOO.",
        "................ODDMMMBMMMMMLLDO......OODDDOO...",
        "................ODDMMHMMMMLLDOO.........OOO.....",
        "...............ODDMMMMMMLLDDO...................",
        ".............OODDDMMMDLLDOOO....................",
        "............ODDDDMLLLLDDO.......................",
        "...........ODDDDLLDDDOOO........................",
        "..........ODDDDDDDOOO...........................",
        ".........ODDDOOOOO..............................",
        "..........OOO...................................",
        "................................................",
    },
    { // 16 鲨鱼
        "................................................",
        "..........................O.....................",
        ".........................ODO....................",
        ".........................ODDO...................",
        ".OO.....................ODDMDO..................",
        "ODDOO...................ODMSDDO.................",
        ".ODDDO.................ODDMMSDDO................",
        ".ODSDDO................ODMMMSDDO................",
        "..ODSDDO..............ODDMMMMSDO................",
        "..ODMSDO.......O.....ODDMMMMMSDDO...............",
        "...ODMSDO.....ODO....ODMMMDDDDDDDOOOOO..........",
        "...ODMMSDO....ODDOOOODDDDDMBBBBBBDDDDDOOO.......",
        "....ODMMSDO...ODDDDDDMMBBSSSSSSSBBBBBBDDDO......",
        ".....OMMSDDOOODDDMBBBSSSSBBBBBBBSSSSSBBBBDOO....",
        ".....ODMMSDODDBBBBSSSBBBBBBBBBBBBBBBBSHWKBBDOO..",
        ".....ODMMMDBBBBBBBBBBBBBBBBBBBBDBDBDBBKKKBBBMDO.",
        "......ODMMMMMMMMMBBBBBBBBBBBBBDBDBDBBBHKRBBBBDDO",
        ".....ODDMMMMMMLLLLLLMMMMMDDMMMDBDLDLKLLLLLKKDOO.",
        ".....ODMMMDDDDMMLLLLLLLLLSMDDLDLDLDLLKKKWKLDO...",
        "....ODDMMMDDDODDDDLLLLLLDSMMDDDLLWWWWWWKLDOO....",
        "....ODMMMDDDO.ODDDDDDLLLSMMMMDDWWWWWWWWLDDO.....",
        "...ODDMDDDOO.ODDDDDDODDLSMMMDDWWWWWWLLDDDO......",
        "...ODDDDDO...ODDDDOO.OODSMMDDLLLLLLDDDDOO.......",
        "..ODDDDOO...ODDOOO....ODMMDDDODDDDDDOOO.........",
        "..ODDOO......OO......ODMMDDDO.OOOOOO............",
        "...OO................ODMDDOO....................",
        "....................ODDDDO......................",
        "....................ODDOO.......................",
        "...................ODOO.........................",
        "....................O...........................",
        "................................................",
        "................................................",
    },
    { // 17 鲸鱼
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "..OOO...........................................",
        ".ODDDOO.........................OOOOO...........",
        "ODSSDDDO...................OOOOODDDDDOOOOO......",
        ".ODBSSSDO................OODDDDDBBBBBBDDDDO.....",
        ".ODDBBBSDO......OO.....OODDDMBBBBSSSSSBBBBDOO...",
        "..ODDBBBSDO....ODDOOO.ODDMBBBSSSHHHHHHHSSSBMDO..",
        "...ODDBBDSO....ODDDDDODDMBSSSHHHSSSSSSSSSSSBMDO.",
        "....ODDBBDDO..ODDDDDDDMBSSSSSSSSSSSSSSSSSSSBBMO.",
        ".....OODBBDO..ODDDDDDMSSSSLSSSSSBBBBBBBBSSLSBMDO",
        "....OODBBBDDOOODDDDDBSSSLSBBLBBBBBBBBBBBBBBLBMDO",
        "...ODDBBBBDDDDDMBBBBBBLBBBLBBBBHWKBBBBBBBBBBBBDO",
        "..ODDDBBBDMMMMBBBBBBBBBBBBBBBBBKKKBBBBBBBBBBBBDO",
        ".ODDDBBDDDDDMMMMMMMMMMMMMMMMMBBHKRBBBBBBBBBBMODO",
        "ODDDDDDDDOODDDDDMMMMMMMMMMMMMMMMMMMOBBBBOOOOOMDO",
        ".OODDDOOO..OODODDDMMMMMMMDDDDDDPPPLLOOOOLLLLLLO.",
        "...OOO.......ODOODDDLLLLBSBBBDDLLLLLLWWWWWWWLDO.",
        "..............O..OODDDLBSBBBDDLWAWWAWWAWWAWLLDO.",
        "...................OODDSBBBDDLLLWAWWAWWAWWALDO..",
        ".....................OBBBBDDDLLLWWWWWWWLLLDOO...",
        "....................OBBBBDDDDDDLLLLLLLLLDOO.....",
        "..................OODBBDDDOOOOODDDDDDOOOO.......",
        ".................ODDBBDDDO.....OOOOOO...........",
        "................ODDDDDDOO.......................",
        ".................OOOOOO.........................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 18 小丑鱼
        "................................................",
        "................................................",
        "................................................",
        "................................................",
        "..........................OOOO..................",
        ".........................OKKKKOOOO..............",
        ".................OOOOOO.OKKBBBKKKKO.............",
        "................OKKKKKKOKKBBBBBBBKKO............",
        "...............OKKBBBBBKKKKKKKKKKKBKO...........",
        "...OOOO........OKBBBBBKKKKKKBBBKWWKKKOO.........",
        "..OKKKKO......OKBBBKWWWWKKSSSSKKWWWWKKKOO.......",
        ".OKKKBBKO....OKKKKKKWWWWWKKBBBKKWWWWSSBKKOO.....",
        "OKKBBBBBKOOOOOKKKMBSKWWWWWKKBBKKWWWKBBSHBKKO....",
        "OKKBBBBBBKKKKKKBBSSBKKWWWWWKKBKWWWWKBHKKKHBKO...",
        "OKKBSSBBBKKWWWKBBBBBBKWWWWWKBBKWWWKBBHWWKKBMKO..",
        "OKKBBBSSBKKWWWWBBBBBKKWWWWKKBKKWWWKBBHWKKKBBMKO.",
        "OKKBSSSSSKKWWWWKBBBBKKWWWWKBBSSSWWKKBHKRRKBBBMKO",
        "OKKBBBBBMKKKWWWWBBBBKWWWWKDSSMMMDWWKBHKKYHBBBKO.",
        "OKKBBBMMBKMKWWWWKBBKKWWWWDSMBBMMDWWKKBBHBBBOOO..",
        "OKKBMMBBBKKKWWWKKMBBKKWWDSMBMMMDDLWWKBBPPPMMKO..",
        "OKKBBBBBKKOKKWWKMMMMKKLWMMMMMDDDKLWWKKMMMMMKO...",
        "OKKKKBBKKO.OOOKKKMMMMKLDDDDDDDMMKKLWWKMMMKOO....",
        ".OKKKKKKO.....OOKKKKKKKLLDDDMMMMKKWWWKKKOO......",
        "..OOOOOO........OKKMMKKKKWKKMMMKKKKKKKOO........",
        "................OKKKMMMMMKKKKKKKOOOOOO..........",
        ".................OKKKKKMMMKKKOOO................",
        "..................OOOOOKKKKKO...................",
        ".......................OOOOO....................",
        "................................................",
        "................................................",
        "................................................",
        "................................................",
    },
    { // 19 美人鱼
        "..............................OOOOOOO...........",
        "...........................OOORRRRRRROO.........",
        "..........................OOORRRRRRRRRROO.......",
        "........................OOOPHPRRAAAAARRRRO......",
        ".......................OOOPPPPPARRRRRAARRO......",
        "......................OOORHPYPHRRRFRRRRARO......",
        ".....................OOORRPPPPPRRFFFFRRRRRO.....",
        "....................OOOORYRPHPRRRFFFWFFFRRO.....",
        "...........OOO.....OOOORYRRRRRRRFFFKKKFFFO......",
        ".OOOO.....OOOOOOOOOOORRYRRARRRRFFFFFKFFFFO......",
        "ODDDDO.....OOOOOOOORYYYRRRARRRHFPPPFFFFFO.......",
        ".ODBDDOO....OORRRRYYRRRRRARRRRFYFFFFFOOFO.......",
        ".ODDHBDDOO...OORRRRRRRRAARRRRRRFFFFFFFFO....OOO.",
        "..ODBHBDDOOOOOOORRRRRAARRMMMMARXXFFFFFO...OOFFFO",
        "...OBBHDDOOOOORRRRRAARROMMSMMBBBBHXXOO..OODDFFFO",
        "...ODBBHDOOORRRRRRRROOOMMSMMMBBBBBBAADOODDYDFFFO",
        "...ODBBBHDOOOOOOOOOOOOMMSMMMMMBBBBBYASDSSSYDDOO.",
        "...ODDBBHDDOOOOOOOOOMMSSMMMMMMBBBBBADDSDDDDYDO..",
        "...ODDBBHBDO..OOOMYMSSMMMMMMBBBBBBBADDDDDDDDO...",
        "....ODDBBHBDO..OFMYSMMMMMMAAXXBBBBAADDDDDDOO....",
        ".....ODDDBBDDOOFFFMYMMMAAAYYYBXBBBAODDDDOO......",
        "......OODDBBDOOOFOMMDDMBBAAAAYAXBAAOOOOO........",
        ".....OODDDDDBBBDOOOODDBBSBAAAAYAXAO.............",
        "....ODDDDDSSSBBBBBDDDBSSBBHBBAAYAO..............",
        "...ODDDSSSSSDDMSSSBBBSBHBBBBBMAADO..............",
        "...ODDSSSSDDDDDDBBSHSBBBBBMHMMDDO...............",
        "..ODDSSSDDDDDOODDMBBBHMMMMMMDDDO................",
        ".ODDSSDDDDOOO..ODDDMMMMMMDDDDOO.................",
        "ODDDDDDOOO......OODDMMMDDDDDO...................",
        ".OOOOOO...........OOODDDDOOO....................",
        ".....................OOOO.......................",
        "................................................",
    },
};
static_assert(sizeof(drawings)==15360,"田园图集尺寸错误");
constexpr uint16_t rgb16(uint32_t n){
    return uint16_t(((n>>8)&0xf800)|((n>>5)&0x07e0)|((n>>3)&31));
}
// 每只宠物保留自身的花纹、配饰与腹色，仅对身体主色做染色。
inline void paints(uint16_t *p,int k,int color,int mode){
    static constexpr uint32_t natural[20] FISH_ROM={
        0xf79034,0x4fbfa9,0x47bcc8,0xc15da0,0xffc94a,0xfb8b74,0xee6742,
        0x8ac077,0x9fdcdf,0xb595d9,0xec8351,0xe97676,0xffbdc3,0xe19d56,
        0x9fddaf,0x5587a3,0x599daf,0x4889bb,0xff7828,0x3cbb9d
    };
    static constexpr uint32_t swatch[10] FISH_ROM={0xfca238,0xfa6388,0x509fe5,0x62d8ab,
        0xb58fe2,0xff7651,0xffd23f,0xe0faf3,0x605fbc,0x319171};
    uint16_t c=rgb16(color>0 && color<10?fishrom::aligned32(swatch+color):fishrom::aligned32(natural+k));
    if(mode==6)c=mix565(c,rgb16(0x98bf8f),37);
    if(mode==7||mode==8){
        static constexpr uint32_t deep[20] FISH_ROM={
            0xff9461,0x29dcbe,0x13bfe9,0xfe4d91,0xffd540,0xf68c9b,0xf74b69,0x4dc792,0x55cafb,0xa785ea,
            0xff994d,0x8c79f8,0xfa89bc,0xd8a64f,0x49f5c7,0x446fdb,0x38acdc,0x406be1,0xff7847,0x3aeedf};
        static constexpr uint32_t reef[20] FISH_ROM={
            0xff9440,0x44caab,0x31affe,0xfa60a6,0xffde32,0xff8259,0xff5154,0x83dd59,0xc473ff,0xf68aee,
            0xffac39,0xfc6da2,0xff949d,0xffba50,0xff796f,0x915bee,0x4286f4,0x19c9ff,0xff8231,0x18d9a7};
        if(color==0)c=rgb16(fishrom::aligned32((mode==7?deep:reef)+k));
    }
    bool warm=mode==5,soft=mode==3;
    if(soft)c=mix565(c,0xffff,70);
    if(mode==0)c=mix565(c,rgb16(0x598898),25);
    p[Edge]=rgb16(warm?0x603633:soft?0x693e60:mode==2?0x281e35:0x142e42);
    p[Ink]=rgb16(warm?0x361f2c:0x101a30);
    p[Dark]=mix565(c,p[Edge],mode==2?168:144);
    p[Mid]=mix565(c,p[Edge],mode==2?86:61);
    p[Body]=c;
    p[Cream]=rgb16(warm?0xffecb0:0xfff6d6);
    p[White]=rgb16(warm?0xfff9e1:0xffffff);
    p[Sun]=mix565(c,p[Cream],warm?100:125);
    p[Rose]=rgb16(soft?0xff589b:0xff8c83);
    p[Russet]=rgb16(warm?0x9b4540:0x85334f);
    p[Gold]=rgb16(0xffbe32);p[Apricot]=rgb16(0xffbc79);
    p[Sky]=rgb16(warm?0xb8e2d6:0xabe1f7);
    p[Accent]=rgb16(k==19?0xee7744:k==7?0xc6d854:k==14?0x6cd4bb:
                    k==17||k==15?0x729bbd:0xff7135);
    p[Skin]=rgb16(0xffcf97);
    if(k==14)p[Sky]=mix565(c,0xffff,132);
    if(mode==6){
        p[Edge]=mix565(p[Mid],rgb16(0x1c4d39),83);
        p[Sun]=mix565(c,rgb16(0xedffc7),138);
        p[Accent]=mix565(c,p[Gold],120);
    }else if(mode==7){
        p[Edge]=mix565(c,rgb16(0x082755),136);
        p[Sky]=rgb16(0x66fcff);p[Accent]=rgb16(0x9cfbf7);
        p[Sun]=mix565(c,p[Sky],96);p[Cream]=rgb16(0xd1fffc);
    }else if(mode==8){
        p[Edge]=rgb16(0x27224e);p[Ink]=rgb16(0x161539);
        p[Accent]=rgb16(0xffdf52);p[Rose]=rgb16(0xff6b91);
        p[Sun]=mix565(c,p[White],132);p[Sky]=rgb16(0xcceeff);
    }
    if(mode==1){
        uint16_t ray=mix565(c,rgb16(0x31fff3),color?79:165);
        p[Edge]=ray;p[Ink]=rgb16(0x150b34);
        p[Body]=mix565(c,p[Ink],175);
        p[Mid]=mix565(c,p[Ink],207);
        p[Dark]=rgb16(0x1d1449);
        p[Sun]=ray;p[Sky]=rgb16(0x4aedff);p[Cream]=rgb16(0xc6fffc);
        p[Russet]=rgb16(0x632daf);p[Accent]=rgb16(0xff559b);p[Gold]=rgb16(0xff91e6);
    }
}
struct Column {int16_t dx,dy,bend;};
// 在列上采样行波，按部位设定关节和幅度。尾鳍的运动略迟于身体。
inline void stroke(Column *a,int k,float phase,float meal,float beat){
    float s=sinf(phase-3.28f),c=cosf(phase-3.28f);
    for(int i=0;i<48;i++){
        float tail=i<27?(27-i)*(1.f/27):0.f;
        float arc=tail*tail,dx=0,dy=0,bend=0;
        if(k<5||k>=14){
            float amp=k==3?5.f:k==14?4.5f:k==17?6.7f:k==19?5.8f:k==16?4.7f:3.9f;
            dy=amp*arc*s;
            dx=arc*s*s*2.3f;
            if(k==15){
                // 魔鬼鱼双翅先收后展，后缘略滞后；面部保持平稳。
                float w=i<22?i/22.f:i<37?(37-i)/15.f:0.f;
                bend=w*(.16f+.24f*s);
                dy+=w*beat*1.35f;
            }else if(k==16||k==18){
                bend=arc*.20f*s*s;
            }else if(k==19)dx*=.65f;
        }else if(k==5||k==12){
            dy=arc*s*3.6f;
        }else if(k==6){
            int claw=i<15?15-i:i>32?i-32:0;
            dy=claw*(i<15?beat:-beat)*.21f;
            dx=claw*.085f*s;
        }else if(k==7){
            if(i>32)dy=(i-32)*(.10f*beat-.16f*meal);
        }else if(k==9){
            bend=-.13f*beat-.20f*meal;
        }else if(k==10){
            dy=(i-24)*.11f*beat;
        }else if(k==13&&i>25)dy=(i-25)*.1f*s;
        if((k<6||k==7||k==12||k>=14)&&i>36)dx-=(i-36)*.105f*meal;
        a[i]={int16_t(dx*256),int16_t(dy*256),int16_t(bend*256)};
        float next=s*.989506f+c*.144492f;
        c=c*.989506f-s*.144492f;
        s=next;
    }
}
// 须使用屏幕像素直接绘制，缩小到 24 格仍保持一像素粗细。
inline void feeler(float x,float y,float sx,float sy,float dir,float cs,float sn,
                   float wave,int side,uint16_t tone,int alpha){
    int n=int(19.f*sx+7.f*sy)+3;
    for(int j=0;j<=n;j++){
        float t=float(j)/n;
        float u=(13.5f+12.f*t)*sx,v=(-3.f-11.f*t+8.f*t*t+t*(wave+side*3.f))*sy;
        int px=int(x+dir*(u*cs-v*sn)),py=int(y+u*sn+v*cs);
        if((unsigned)px<unsigned(spriteSide())&&(unsigned)py<unsigned(spriteSide()))blend(px,py,tone,alpha);
    }
}
} // namespace meadowpets

inline void paintMeadowPet(int k,int color,int style,float x,float y,float len,
                           float facing,float pitch,float phase,int alpha,float bite=-1.f){
    using namespace meadowpets;
    if((unsigned)k>=20u||alpha<=0||!(len>=1&&len<=1024))return;
    if(alpha>255)alpha=255;
    if(facing>1)facing=1;
    if(facing< -1)facing=-1;
    float meal=bite>=0 && bite<1?sinf(bite*3.14159265f):0.f;
    float cs=cosf(pitch),sn=sinf(pitch),dir=facing<0?-1.f:1.f;
    float beat=sinf(phase),scale=len/44.f;
    float sx=scale*sqrtf(.18f+.82f*facing*facing),sy=scale*(style==3?1.16f:style==8?1.12f:style==6?.91f:1.f);
    if(k==8||k==11){sx*=1.f-.095f*beat;sy*=1.f+.094f*beat;}
    float offset=(k<5||k>=15)?3.15f:0.f;
    // 鲨鱼和小丑鱼的轮廓居中，偏心量沿视线连续投影，掉头时不横跳。
    float shiftX=(k==16||k==18)?scale*facing:dir*sx;
    float mx=x-cs*offset*shiftX,my=y-sn*offset*sx;
    if(k==9||k==13)my-=sy*3;
    float hx=25*sx*fabsf(cs)+23*sy*fabsf(sn);
    float hy=25*sx*fabsf(sn)+23*sy*fabsf(cs);
    if(mx+hx<0||my+hy<0||mx-hx>spriteSide()||my-hy>spriteSide())return;
    int x0=int(mx-hx)-1,x1=int(mx+hx)+1,y0=int(my-hy)-1,y1=int(my+hy)+1;
    if(x0<0)x0=0;
    if(y0<0)y0=0;
    if(x1>=spriteSide())x1=spriteSide()-1;
    if(y1>=spriteSide())y1=spriteSide()-1;
    if(frameRows!=H){
        // 触须可超出身体的包围盒，另留出余量。发光轮廓会影响相邻一行。
        int margin=(k==5||k==14)?int(len*.15f)+3:1;
        if(y1+margin<frameTop||y0-margin>=frameTop+frameRows)return;
    }
    int ux=int(256*dir*cs/sx),uy=int(256*sn/sx),vx=int(-256*dir*sn/sy),vy=int(256*cs/sy);
    int u0=6144+int((x0+.5f-mx)*ux+(y0+.5f-my)*uy);
    int v0=4096+int((x0+.5f-mx)*vx+(y0+.5f-my)*vy);
    Column col[48];stroke(col,k,phase,meal,beat);
    int8_t fringe[32]={};
    if(k==8||k==11||k==13||k==19){
        for(int j=0;j<32;j++)fringe[j]=int8_t(2.4f*sinf(phase+j*.395f));
    }
    uint16_t p[16]={};paints(p,k,color,style);
    if(k==14||k==5)for(int side=-1;side<=1;side+=2)
        feeler(mx,my,sx,sy,dir,cs,sn,beat*2.7f,side,k==14?p[Sky]:p[Apricot],alpha*2/3);
    int scan=int(phase*(60.f*16/(50.f*3.14159265f)))%60,step=beat>.35f?1:beat<-.35f?-1:0;
    const auto &fig=drawings[k];
    // 大型像素鱼占据大部分采样面积。没有须和透明材质时跳过通用着色，
    // 将列形变折成 v 的一次函数，保留与通用路径相同的定点舍入和鳍部动作。
    if((style==2||style==5)&&alpha==255&&k>=15&&k<=18){
        int shift[48];
        for(int j=0;j<48;++j){
            shift[j]=col[j].dy*256-4096*col[j].bend;
            col[j].bend+=256;
        }
        const int kick=(k==16||k==17)?step:0;
        for(int py=y0;py<=y1;py++,u0+=uy,v0+=vy){
            if(frameRows!=H&&!inBand(py))continue;
            auto *row=canvas+(py-frameTop)*spriteSide();
            int u=u0,v=v0;
            for(int px=x0;px<=x1;px++,u+=ux,v+=vx){
                int j=u>>8;
                if((unsigned)j>=48u)continue;
                int t=(v*col[j].bend+shift[j])>>16;
                if((unsigned)t>=32u)continue;
                int i=(u+col[j].dx)>>8;
                if(t>=21&&i>16&&i<31)i+=kick;
                if((unsigned)i>=48u)continue;
                uint8_t n=fig[t].at(i);
                if(n)row[px]=p[n];
            }
        }
        return;
    }
    for(int py=y0;py<=y1;py++,u0+=uy,v0+=vy){
        if(frameRows!=H && (py<frameTop-1 || py>frameTop+frameRows))continue;
        int u=u0,v=v0;
        for(int px=x0;px<=x1;px++,u+=ux,v+=vx){
            int j=u>>8;
            if((unsigned)j>=48u)continue;
            int i=(u+col[j].dx)>>8;
            int t=(v+col[j].dy+(((v-4096)*col[j].bend)>>8))>>8;
            if((unsigned)t>=32u)continue;
            if((k==8&&t>16)||(k==11&&t>18)||(k==13&&i>27&&t<14))i+=fringe[t];
            if(t>=19&&(k==6||k==7||k==12||k==5||k==14))i+=step;
            if(k==19&&i<24&&t<15)i+=fringe[t]/2;
            if((k==17||k==16)&&i>16&&i<31&&t>=21)i+=step;
            if((unsigned)i>=48u)continue;
            uint8_t n=fig[t].at(i);
            if(!n)continue;
            uint16_t tone=p[n];
            int a=alpha;
            if(k==14 && n!=Ink&&n!=White&&n!=Cream)
                a=n==Sky||n==Body?alpha*3/5:alpha*4/5;
            if(k==8&&n>=Dark&&n<=Sun)a=alpha*4/5;
            if(style==1){
                if(n==Edge){
                    if((i+t)%9<2)tone=p[Accent];
                    if(px>0)blend(px-1,py,tone,a/5);
                    if(px<spriteSide()-1)blend(px+1,py,tone,a/5);
                    if(py>0)blend(px,py-1,tone,a/5);
                    if(py<spriteSide()-1)blend(px,py+1,tone,a/5);
                }else if(i==scan&&n!=Ink)tone=p[Cream];
                else if((t&3)==0&&n==Body)tone=p[Mid];
            }else if(style==3&&t>0&&t<31){
                if(fig[t-1].at(i)==Ink&&n==Russet)tone=p[Ink];
                if(fig[t-1].at(i)==Ink&&n==Body)tone=p[Rose];
            }else if(style==6){
                if(n==Edge)a=a*3/5;
                if(n>=Dark&&n<=Sun){
                    if(t<15)tone=mix565(tone,p[Sun],(15-t)*9);
                    if(t>18)tone=mix565(tone,p[Edge],(t-18)*8);
                    if(((3*i+t*5+scan)%27)==0)tone=mix565(tone,p[White],91);
                }
            }else if(style==7){
                if(n==Sky||n==Accent||(n==Edge&&((i+t*2)%11)<2)){
                    tone=p[Sky];
                    blend(px+1,py,tone,a/4);blend(px-1,py,tone,a/4);
                    blend(px,py-1,tone,a/4);blend(px,py+1,tone,a/4);
                }else if(n==Body&&t>15)tone=p[Mid];
            }else if(style==8&&n>=Dark&&n<=Sun){
                if(t>19)tone=mix565(tone,p[Edge],46);
                else if(t<=12&&(n==Sun||n==Body))tone=mix565(tone,p[White],65);
                if((i-28)*(i-28)+(t-10)*(t-10)*4<7)tone=p[White];
            }else if(style==0&&n>=Dark&&n<=Sun){
                if(t<12)tone=mix565(tone,p[White],26);
                else if(t>17)tone=mix565(tone,p[Edge],44);
            }
            blend(px,py,tone,a);
        }
    }
}
