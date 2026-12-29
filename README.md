# 赛博盒子 3.6.0

**[在线试玩][demo]** · **[在线使用说明][guide]** · **[下载固件](packages/firmware/)** · **[十四个玩法 ZIP](packages/themes/)** · [开发指南](docs/development/)

轻点手机上的水面，桌上的鱼就游过来抢食。到了晚上，切到星海，猜猜腰带上有三颗亮星的是哪个星座。朋友过生日时，还可以让这块小屏放一场烟花，送上你写的祝福。

**一块 ESP32-S3，一块 1.54 英寸的 240 × 240 小方屏。** 开发板自己绘制动画、保存进度、提供网页控制台。手机、平板和电脑用浏览器就能操作。接上 USB 电源后，关掉网页和电脑，盒子照常运行。

[![三张萌宠和六张信仰之光背景，从新版网页绘图程序输出](docs/images/nine35.webp)](docs/development/3.4.1壁炉与精简主题.md)

## 从这里开始

| 你想做什么 | 入口 |
| --- | --- |
| 先在手机或电脑上体验 | [在线试玩][demo] 提供九个原生玩法，设置保存在当前浏览器 |
| 给小智 S3 一体屏安装系统 | [选固件和安装](docs/编译与烧录.md)。带喇叭的设备可装有声九玩法版，无喇叭可选无声单鱼缸版 |
| 给已有盒子增加玩法 | 进入「全局 → 玩法主题」，直接上传 [主题 ZIP](packages/themes/)。已有同名玩法请选择「更新」 |
| 自己接屏、排查黑屏 | [接线实拍与点屏经验](docs/点屏与排障.md) · [店家接线图](docs/店家接线图.md) · [外壳与底座](docs/enclosure/) |
| 使用 C3 或 ESP8266 | [4 MiB 源码与验证](ports/)。两者共用新版框架和鱼缸 ZIP，暂不提供预编译固件 |

初次连接热点 **CyberBox**，密码为 \`12345678\`，浏览器打开 [192.168.4.1](http://192.168.4.1/)。加入家庭网络后用设备显示的局域网地址访问。控制台运行在盒子上，USB 只需供电。

## 和桌上的盒子说句话

在带麦克风和喇叭的小智 S3 上，打开「全局 → 智能语音」。按住机身键问小智一个问题，也可以打开离线唤醒，说“你好小智”，等屏幕显示“请说话”后再说“切换到赛博时钟”。切换成功后，盒子会用本地中文语音说出新玩法。普通问题由小智回答。每次回答后，屏幕会显示接话倒计时。默认 6 秒内继续说“切换到鱼缸”就能接着聊。安静到倒计时结束，盒子回到本地唤醒检测。语音对话需要联网。还可以选一个待机玩法，空闲时自动切换。

做玩法时，在 Lua 互动里写一行 `voice.say("今天的小花开了。")`，开启授权就能听到中文播报。小智官方模式使用本地朗读，自定义服务可以接收文字并返回语音。语音和脚本播报出厂均关闭。无声版和十四个玩法 ZIP 保持兼容。

[智能语音使用说明](https://bigsinger.github.io/cyber-fish/guide/#voice) · [接入原理与实测](docs/development/3.6智能语音.md) · [Lua 播报接口](docs/development/3.4Lua接口.md)

**3.4.1 更新**　开启实时预览时，小智 S3 壁炉实屏平均 40.46 帧/秒。萌宠和信仰之光保留九张底图，两包合计缩小 62.1%。全局音量支持 0%，闹钟也会静音。[更新内容与实测](docs/development/3.4.1壁炉与精简主题.md)

## 十四个玩法

### 五个独立 Lua 场景

![赛博太阳系、壁炉、黑底辉光时钟、旋转立方体的真实引擎渲染示例](docs/images/four33.webp)

| 玩法下载 | 试试这些动作 | 源码和玩法说明 |
| --- | --- | --- |
| [赛博养花](packages/themes/garden.zip) | 在花房浇水、施肥、授粉，看种子长成向日葵。 | [花园与存档](themes/garden/) |
| [赛博太阳系](packages/themes/solar.zip) | 扫描八颗行星，向太阳补能，集齐样本回传星图。 | [轨道与素材](themes/solar/) |
| [赛博壁炉](packages/themes/hearth.zip) | 鼓风拨火，添一段木柴，等火苗收起后用炭火烤栗。 | [炉温与光影](themes/hearth/) |
| [赛博时钟](packages/themes/clock.zip) | 在黑底辉光管上看时间、日期和星期，切换琥珀或冰蓝色，轻点触发电弧或秒表。 | [校时与交互](themes/clock/) |
| [赛博旋转立方体](packages/themes/cube.zip) | 反转、换轴、切到线框，让六个面从晶体上展开再合拢。 | [模型与投影](themes/cube/) |

### 九个原生玩法

点击玩法名进入在线试玩。在线版保留早期布局和部分旧场景。硬件专属功能、安装 ZIP 和最新画面请在实机控制台体验。

| 玩法 | 第一次可以这样玩 | 专属开关 |
| --- | --- | --- |
| [赛博鱼缸][fish] | 在「生态鱼缸」看金龙鱼从沉木旁慢慢转身。召来一群小鱼，或等鲸鱼上浮、喷出两束水雾再潜走。10 种鱼可能咬钩，钓起和挣脱各有一半机会，鱼都会留在缸中。可勾选全部 24 种伙伴，也可以只留一条金龙鱼。 | 打氧 |
| [赛博烟花][fireworks] | 从 15 种花型中选几种，点夜空指定绽放位置。试试「压轴」，约 6 秒内看银树亮起、多级礼花升空、彩虹花球接力，最后落下金色火雨。 | 水面倒影 |
| [赛博农场][farm] | 在 12 块地里种番茄、胡萝卜、玉米、草莓、南瓜和向日葵。点一块地播种、浇水或收获，也可以一次照料整片农场。 | 自动浇水 |
| [赛博萌宠][pets] | 猫咪从书房一侧探头走来，小狗在地毯上停一停、转身让路。点空地召集大家，或者抛球、合影。18 种伙伴可选，它们会在地面上随机出现和走动。 | 风铃与蝴蝶 |
| [赛博草原][grass] | 雪岭下放牧，换到风车村让马群奔过。牛、羊、马、鹰、小鸟和鹿可分别选择。 | 风吹草浪 |
| [赛博夜市][market] | 在江边摆下烧烤、奶茶和玩具摊，勾选亲子游客和背包客。六个摊位可同时开张，分成两排。 | 街头灯串 |
| [赛博之城][city] | 跟随进站的高铁看乘客先下后上。调度双向车流，看看十个车位还剩几个。等跑道灯亮起、直升机飞过，再到外滩看客轮、快艇和货轮交会。 | 空中飞行器 |
| [信仰之光][faith] | 从广场漫步到长城远足，看莲灯在水面摇曳、教堂彩窗映上石地。精简版六处场景各有动静，点“静观”让画面安静片刻。 | 光影与生息 |
| [赛博星海][space] | 从 6 组图鉴里挑选全天 88 个星座。点星图描线，点空处划过流星。打开「认星」隐藏答案，猜好再点画面揭晓。星图用于辨认形状，不展示当地实时天象。 | 星座讲解 |

<details>
<summary><strong>展开查看全部 72 个互动按钮</strong></summary>

每种玩法的「互动」页都有两排按钮。也可以打开「全局 → 自动事件」，让鱼群来访、烟花升空、猫狗玩耍，或让星图自动轮播。

| 玩法 | 第一排 | 第二排 |
| --- | --- | --- |
| 鱼缸 | 喂食、钓鱼、鱼群、相遇 | 惊鱼、爱心泡泡、鲸鱼、寻宝 |
| 烟花 | 单发、三连发、齐射、爱心 | 星雨、双环、瀑布、压轴 |
| 农场 | 播种、浇水、施肥、收获 | 唤鸡、晴雨、蝴蝶、丰收节 |
| 萌宠 | 喂食、抚摸、逗玩、抛球 | 打盹、翻滚、追光、合影 |
| 草原 | 放牧、羊群、奔马、鹰翔 | 群鸟、细雨、落花、召集 |
| 夜市 | 迎客、逛摊、出餐、打包 | 灯会、飘香、客潮、打烊 |
| 之城 | 起飞、降落、驶入、驶出 | 进站、发车、靠港、出航 |
| 信仰之光 | 祈愿、点灯、飞鸽、花雨 | 光晕、飘云、星光、静观 |
| 星海 | 上一座、下一座、随机、流星雨 | 火流星、双流星、描星、认星 |

离开鱼缸时，宠物的饥饿度和溶氧变化会暂停。作物也只在农场显示时生长。只关浏览器，当前玩法仍会继续。

[哪些鱼会上钩](https://bigsinger.github.io/cyber-fish/guide/#fishing) · [八种烟花实机画面](docs/images/fire-interactions.jpg) · [十二张实机星图](docs/images/sky-88.jpg) · [星图数据来源](docs/development/星图数据.md)

</details>

## 组件清单

布置决定画面里有什么，互动决定每个玩法使用哪些资源。上传一次音频、写一组祝福或添加一件点缀，就能在多个玩法里复用。

| 组件 | 能做什么 |
| --- | --- |
| [时间](https://bigsinger.github.io/cyber-fish/guide/#widgets) | 24 小时制显示时、分。联网自动校时，直连热点也可用手机或电脑校时。 |
| [日期星期](https://bigsinger.github.io/cyber-fish/guide/#widgets) | 同时显示月、日和星期，采用浏览器的本地时区。 |
| [场景点缀](https://bigsinger.github.io/cyber-fish/guide/#scene-decor) | 提供节日、天气、蝴蝶、云彩、飞鸟、烟花、火焰七个分类。42 款预设点缀，另可上传 2 张自定义图。节日背景在「节日」中选择，烟花效果只在「烟花」中选择。任选最多 9 件，拖动摆放，轻点互动。[壁炉火](docs/images/hearth.webp)可选木柴、炭火微燃或炭火旺燃，各有大中小三档。轻点炉火，火星会往上飘。 |
| [场景点缀 · 烟花效果](https://bigsinger.github.io/cyber-fish/guide/#global-fire) | 15 种花型和演出可多选，也可清空。选中后约每 6 秒燃放一次，还能点「放一朵」。与赛博烟花共用花型，分别保存选择。 |
| [场景点缀 · 节日背景](https://bigsinger.github.io/cyber-fish/guide/#festival) | 春节、圣诞、中秋、生日、国庆五选一。选「原景」撤下节日装饰，保留点缀和烟花。 |
| [温馨提示](https://bigsinger.github.io/cyber-fish/guide/#tips) | 15 类共 144 条预设，支持自建类型、批量编辑和 TXT 导入。可以逐条试播、定时提醒、连续循环或随机播放，也能跟着玩法换文案。 |

时间和日期星期默认关闭，各自可选左上、上中、右上、左下、下中或右下。选中已被占用的位置，两项会互换。各组标题栏都可以折叠，收起后仍会继续运行。

### 小智扬声器扩展版另有 3 项功能

| 组件 | 能做什么 |
| --- | --- |
| [电量显示](https://bigsinger.github.io/cyber-fish/guide/#power) | 兼容电池采样电路的设备可显示电池图标和估算百分比，自动找空位。充电和播放声音时读数可能波动。 |
| [多组闹钟](https://bigsinger.github.io/cyber-fish/guide/#alarm) | 最多 8 条，逐条开关、编辑和删除。可选只一次、法定工作日（默认）、每天。支持调休补班，可用预置、合成或上传的铃声。默认响 30 秒，可调 1–300 秒。无人停止时每隔 10 分钟重响，最多三响。响铃时短按功能键或在网页停止，等待时也可以取消重响。 |
| [语音声效](https://bigsinger.github.io/cyber-fish/guide/#sound) | 10 条歌单音频（含木鱼与寺钟）、3 条互动环境音、1 首板上合成的《生日快乐》，还可上传 MP3 或 WAV。小智 S3 默认直接解码 MP3。新声音仅入库，删除自定义声音可腾出空间。支持试听、全选或全不选、循环、随机、定时和跟随互动。 |

单个玩法可以摆放九件点缀。自动换景、画风轮换、免打扰、亮度、旋转、镜像和音量统一由「全局」管理。详见[设备指南](docs/设备指南.md)和[完整使用说明][guide]。

## 构建与目录

三种芯片共用[构建入口](engine/tools/build_bank.py)、资源映射和主题目录。按硬件选择驱动和可用能力。小智 S3 提供预编译包。4 MiB 板按无声单鱼缸设计，使用分行绘制，当前只做了桌面验证。原先的多份固件可从[历史记录](docs/history/旧版固件.md)取回。

| 目录 | 内容 |
| --- | --- |
| [packages/](packages/) | [整机固件](packages/firmware/)、[主题下载](packages/themes/)、引擎和可选音频包 |
| [themes/](themes/) | 玩法源码、原生模块、Lua 示例。想自制主题可以从[星灯小渡](themes/lantern/)开始 |
| [engine/](engine/) | [渲染与服务](engine/src/)、[控制台](engine/web/)、[素材](engine/art/)、打包工具和[离线验证](engine/tests/) |
| [ports/](ports/) | ESP32-C3、ESP8266 适配源码和[参考板归档](ports/esp8266/reference/) |
| [docs/](docs/) | 使用与接线、[开发文档](docs/development/)、[历史记录](docs/history/)、离线试玩 |

[Lua 接口](docs/development/3.4Lua接口.md) · [主题包规范](docs/development/玩法包规范.md) · [构建与分区](engine/README.md) · [素材来源与使用范围](engine/art/source/) · [参考项目](docs/参考项目与素材.md)

[demo]: https://bigsinger.github.io/cyber-fish/demo/
[guide]: https://bigsinger.github.io/cyber-fish/guide/
[fish]: https://bigsinger.github.io/cyber-fish/demo/#fish
[fireworks]: https://bigsinger.github.io/cyber-fish/demo/#fireworks
[farm]: https://bigsinger.github.io/cyber-fish/demo/#farm
[pets]: https://bigsinger.github.io/cyber-fish/demo/#pets
[grass]: https://bigsinger.github.io/cyber-fish/demo/#grass
[market]: https://bigsinger.github.io/cyber-fish/demo/#market
[city]: https://bigsinger.github.io/cyber-fish/demo/#city
[faith]: https://bigsinger.github.io/cyber-fish/demo/#faith

[space]: https://bigsinger.github.io/cyber-fish/demo/#space
