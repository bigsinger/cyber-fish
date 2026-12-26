# 赛博盒子 · 从赛博鱼缸到六种桌面玩法

**[在线试玩][demo]**　·　[组件清单](#组件清单)　·　**[在线使用说明][guide]**　·　**[下载固件](firmware/README.md)**　·　[接线实拍](esp32-s3/docs/点屏与排障.md)　·　[安装与升级](esp32-s3/docs/编译与烧录.md)

轻点手机上的水面，桌上的鱼就游过来抢食。到了晚上，切到星海，猜猜腰带上有三颗亮星的是哪个星座。朋友过生日时，还可以让这块小屏放一场烟花，送上你写的祝福。

**一块 ESP32-S3，一块 1.54 英寸的 240 × 240 小方屏。** 开发板自己绘制动画、保存进度、提供网页控制台。手机、平板和电脑用浏览器就能操作。接上 USB 电源后，关掉网页和电脑，盒子照常运行。

## S3 的六种玩法

**点图或玩法名直接试玩**，无需安装，也无需开发板。

| [**赛博鱼缸**][fish] | [**赛博烟花**][fireworks] | [**赛博农场**][farm] |
| :---: | :---: | :---: |
| [<img src="esp32-s3/docs/images/ocean.webp" width="272" alt="金龙鱼、蓝吊鱼和章鱼游过深蓝色的海底小镇">][fish] | [<img src="esp32-s3/docs/images/demo/fireworks.webp" width="272" alt="两朵彩虹花球在霓虹江湾上空绽放，水中映出灯火">][fireworks] | [<img src="esp32-s3/docs/images/demo/farm.webp" width="272" alt="风车谷的十二块田地种着南瓜、草莓和向日葵">][farm] |
| [**赛博猫屋**][cats] | [**赛博汪队**][dogs] | [**赛博星海**][space] |
| [<img src="esp32-s3/docs/images/demo/cats.webp" width="272" alt="三只猫在晨光书房里玩毛线球">][cats] | [<img src="esp32-s3/docs/images/demo/dogs.webp" width="272" alt="柴犬在落日海滩接住飞盘，身旁是金毛和边牧">][dogs] | [<img src="esp32-s3/docs/images/demo/space.webp" width="272" alt="流星雨划过猎户座，图下显示中英文名称和辨认提示">][space] |

鱼缸图来自固件渲染器，其余五图来自在线试玩。试玩进度只保存在当前浏览器，天气和网络信息为模拟数据。要控制自己的盒子，请打开[设备控制台](#从开箱到第一条鱼)。

| 玩法 | 第一次可以这样玩 | 专属开关 |
| --- | --- | --- |
| [赛博鱼缸][fish] | 选「海底世界」，放一条金龙鱼，给它起名、喂食升级，再去抛竿。10 种鱼可能咬钩，钓起和挣脱各有一半机会，鱼都会留在缸中。24 种伙伴可选，缸中 9 个位置，仓库 20 个。 | 打氧 |
| [赛博烟花][fireworks] | 从 15 种花型中选几种，点夜空指定绽放位置。试试「压轴」，约 6 秒内看银树亮起、多级礼花升空、彩虹花球接力，最后落下金色火雨。 | 水面倒影 |
| [赛博农场][farm] | 在 12 块地里种番茄、胡萝卜、玉米、草莓、南瓜和向日葵。点一块地播种、浇水或收获，也可以一次照料整片农场。 | 自动浇水 |
| [赛博猫屋][cats] | 从橘猫、奶牛猫、三花猫、蓝猫、布偶猫和黑猫里挑室友。点空地把猫唤来，轻点摸头，再看它们追光、扑毛线球。 | 窗边风铃 |
| [赛博汪队][dogs] | 从 8 种狗狗里挑队员。带柴犬、金毛和边牧到海滩接飞盘，玩累了点「合影」，用右下角的相机保存照片。 | 追蝴蝶 |
| [赛博星海][space] | 从 6 组图鉴里挑选全天 88 个星座。点星图描线，点空处划过流星。打开「认星」隐藏答案，猜好再点画面揭晓。星图用于辨认形状，不展示当地实时天象。 | 星座讲解 |

<details>
<summary><strong>展开查看全部 48 个互动按钮</strong></summary>

每种玩法的「互动」页都有两排按钮。也可以打开「全局 → 自动事件」，让鱼群来访、烟花升空、猫狗玩耍，或让星图自动轮播。

| 玩法 | 第一排 | 第二排 |
| --- | --- | --- |
| 鱼缸 | 喂食、钓鱼、鱼群、相遇 | 惊鱼、爱心泡泡、鲸鱼、寻宝 |
| 烟花 | 单发、三连发、齐射、爱心 | 星雨、双环、瀑布、压轴 |
| 农场 | 播种、浇水、施肥、收获 | 唤鸡、晴雨、蝴蝶、丰收节 |
| 猫屋 | 喂食、抚摸、逗猫、毛线球 | 打盹、伸懒腰、追光、合影 |
| 汪队 | 喂零食、摸摸头、接飞盘、捡球 | 握手、翻滚、打盹、合影 |
| 星海 | 上一座、下一座、随机、流星雨 | 火流星、双流星、描星、认星 |

离开鱼缸时，宠物的饥饿度和溶氧变化会暂停。作物也只在农场显示时生长。只关浏览器，当前玩法仍会继续。

[哪些鱼会上钩](https://bigsinger.github.io/cyber-fish/guide/#fishing) · [八种烟花实机画面](esp32-s3/docs/images/fire-interactions.jpg) · [十二张实机星图](esp32-s3/docs/images/sky-88.jpg) · [星图数据来源](esp32-s3/docs/development/星图数据.md)

</details>

## 同一套组件，三种搭法

在「组件」里摆好的点缀、选好的烟花和写好的留言，切换玩法后都会保留。下面三张图都来自[在线试玩][demo]，点标题可以查看相应的操作说明。

| [**会游动的桌钟**](https://bigsinger.github.io/cyber-fish/guide/#widgets) | [**会放烟花的生日卡**](https://bigsinger.github.io/cyber-fish/guide/#birthday) | [**圣诞树上的星空**](https://bigsinger.github.io/cyber-fish/guide/#sky) |
| :---: | :---: | :---: |
| ![珊瑚表盘上方依次显示时间、日期星期、天气](esp32-s3/docs/images/demo/clock.webp) | ![爱心烟花和中号蛋糕之间显示两行生日祝福](esp32-s3/docs/images/demo/birthday.webp) | ![仙后座和流星下的圣诞树与雪人](esp32-s3/docs/images/demo/christmas.webp) |
| 鱼缸选「珊瑚表盘」，把时间、日期星期和天气排在上方，留出水面。 | 烟花选纯黑底，叠加生日背景、中号蛋糕和爱心烟花，再写一句祝福。 | 星海选仙后座，加上圣诞背景、圣诞树和雪人，点空处划出流星。 |

**照着做一张生日卡。** 在「组件 → 温馨提示」添加一个类型，在同一行写入 `生日快乐\n愿你每天开心`，保存后点「试播」。`\n` 会在屏幕上换行，直接按回车则另写一条。带喇叭的盒子还可以同时播放[生日快乐 · 音乐盒](esp32-s3/art/speaker/birthday.wav)。

## 组件清单

### 六种玩法共用的 7 项功能

| 组件 | 能做什么 |
| --- | --- |
| [时间](https://bigsinger.github.io/cyber-fish/guide/#widgets) | 24 小时制显示时、分。联网自动校时，直连热点也可用手机或电脑校时。 |
| [日期星期](https://bigsinger.github.io/cyber-fish/guide/#widgets) | 同时显示月、日和星期，采用浏览器的本地时区。 |
| [天气](https://bigsinger.github.io/cyber-fish/guide/#weather) | 显示天气图标和摄氏温度。可用手机定位，定位受限时搜索城市。盒子联网后每 30 分钟自行更新，手机离开也能查。 |
| [场景点缀](https://bigsinger.github.io/cyber-fish/guide/#scene-decor) | 圣诞树、雪人、小企鹅、垂耳兔、小狐狸、水豚和小、中、大三种蛋糕。任选最多 3 件，拖动摆放，轻点互动。 |
| [烟花效果](https://bigsinger.github.io/cyber-fish/guide/#global-fire) | 15 种花型和演出可多选，也可清空。选中后约每 6 秒燃放一次，还能点「放一朵」。与赛博烟花共用花型，分别保存选择。 |
| [节日背景](https://bigsinger.github.io/cyber-fish/guide/#festival) | 春节、圣诞、中秋、生日、国庆五选一。选「原景」撤下节日装饰，保留点缀和烟花。 |
| [温馨提示](https://bigsinger.github.io/cyber-fish/guide/#tips) | 11 类共 88 条预设，支持自建类型、批量编辑和 TXT 导入。可以逐条试播、定时提醒、连续循环或随机播放，也能跟着玩法换文案。 |

时间、日期星期和天气默认关闭，各自可选左上、上中、右上、左下、下中或右下。选中已被占用的位置，两项会互换。各组标题栏都可以折叠，收起后仍会继续运行。

<details>
<summary><strong>查看 15 种烟花和留言播放规则</strong></summary>

- **8 种烟花演出**　金柳单发、牡丹三连、星环齐射、爱心、流星雨、幻影双环、金色瀑布、锦冠压轴。想在鱼缸上方看压轴秀，清空「烟花效果」后单选「锦冠压轴」即可。
- **7 种独立花型**　彩蝶、火树银花、多级礼花、十字裂星、彩虹花球、螺旋星河、萤火星瀑。可以与上面的演出混选。
- **文案跟着玩法走**　勾选「爱人表白」，再打开「跟随当前玩法」。在烟花里会一起播放「烟花心愿」，切到星海就自动换成「星海夜读」，手选的通用和自建类型继续参与轮播。
- **自己写留言**　「我的留言」加上 11 类预设，还能再建 6 类。可保存 32 条自编文案，每条最多 64 个字符。`\n` 占两个字符，连续写两个可留一行空白。每页最多 7 行，超出自动翻页。[查看批量导入示例](https://bigsinger.github.io/cyber-fish/guide/#write-note)
- **管理播放列表**　点类型名称展开内容，勾选决定播放范围。支持全选、全不选、上一条、下一条、播放和停止。定时可选 1、5、10、15、30 分钟，默认间隔 5 分钟。可向左、右、上、下移动，也可随机方向。

</details>

### 小智扬声器扩展版另有 3 项功能

| 组件 | 能做什么 |
| --- | --- |
| [电量显示](https://bigsinger.github.io/cyber-fish/guide/#power) | 兼容电池采样电路的设备可显示电池图标和估算百分比，自动找空位。充电和播放声音时读数可能波动。 |
| [每日闹钟](https://bigsinger.github.io/cyber-fish/guide/#alarm) | 24 小时制，精确到分钟。任意预置、合成或上传的声音都能当铃声。默认响 30 秒，可调 1–300 秒。短按机身功能键可停止本次响铃。 |
| [语音声效](https://bigsinger.github.io/cyber-fish/guide/#sound) | 9 条预置音频、1 首板上合成的《生日快乐》，还可上传 MP3 或 WAV。支持试听、调音量、全选或全不选、循环、随机、定时和跟随互动。 |

打开**「跟随互动」**，喂鱼能听到泡泡声，点蛋糕能听到欢呼和彩炮，点圣诞树会响起铃铛。声音从盒子的喇叭播放。文字和声效有各自的播放器，可以同时播放，也能分别停止或定时播放。**闹钟独立于声效总开关**，需要静音时记得一起检查。

<details>
<summary><strong>预置声音有哪些？能上传多少音频？</strong></summary>

- **预置音频**　烟花绽放、生日欢呼和彩炮、鱼缸泡泡、农场咯咯鸡、猫咪撒娇、小狗问好、流星划过、圣诞铃铛 · 原创、生日快乐 · 音乐盒。预置声音可以移除和恢复。
- **播放方式**　单独试听只播一遍。只勾一首，选「循环播放」并点组内播放键，就能单曲循环。定时默认关闭，可设 1–1440 分钟。手动互动可触发音效，自动事件保持安静。温馨提示以文字显示。
- **[上传与删除](https://bigsinger.github.io/cyber-fish/guide/#upload)**　从手机或电脑选择 MP3 或 WAV，每个源文件最多 12 MiB、时长 0.1–120 秒。浏览器本地转换后写入盒子闪存。最多 20 条，共约 2.92 MiB。控制台显示剩余空间，可以删除自定义音频，断电保留已存文件。

</details>

## 让小屏自己换景

在控制台顶部切换玩法。前三个页签分别用来挑主角、布置场景和互动，随玩法变化，后面的「组件」「全局」「设置」始终共用。电脑上左边预览、右边操作，手机竖屏时工具栏移到画面下方。

- **搭配画风**　鱼缸有 8 类共 29 个背景，能独立搭配 9 种宠物画风。试试「赛博之夜」配电子鱼、「星露谷」配像素鱼。烟花、农场、猫屋和汪队还提供空白、纯白和纯黑背景。星海保留黑色星空，可选银蓝、琥珀或薄荷星光。素色背景下，烟花的水面倒影会自动停用。
- **自动轮换**　六种玩法一共 **336 组背景与画风组合**。默认开启「自动切换主题」，每 60 分钟自动换景，每 30 分钟自动换画风，间隔可自行修改。当前玩法的组合轮完后进入下一种，最后回到鱼缸。[查看轮换规则](https://bigsinger.github.io/cyber-fish/guide/#global)
- **固定喜欢的画面**　先关「自动切换主题」，再按需关闭「自动换景」和「自动换画风」。可保留自动事件，让鱼群继续来访。定时留言与组件里的烟花仍按各自设置运行。
- **预览和截图**　普通鱼缸在浏览器以 480 × 480 绘制动画。其他玩法和叠加点缀、节日或烟花的鱼缸同步 240 × 240 实屏。右下角可放大互动、保存 PNG，右上角「？」可查看网页与实屏帧率、闪存和内存余量。[实测与测试方法](esp32-s3/docs/development/赛博盒子实机升级.md)
- **摆放和显示**　亮度可调 20%–100%，支持四向旋转和左右镜像。两款小智 1.54 固件另有分光镜整屏校正和四档增亮，方便透过镜片看正向文字。[显示设置与按键](https://bigsinger.github.io/cyber-fish/guide/#screen)

[经典字符鱼动图](esp32-s3/docs/images/ascii.webp) · [星露谷像素风](esp32-s3/docs/images/valley.webp) · [六种玩法共用装饰的实机示例](esp32-s3/docs/images/shared-effects.jpg)

## 先选你的开发板

| 开发板 | 玩法与硬件 | 验证状态 |
| --- | --- | --- |
| [ESP32-S3 N16R8](esp32-s3/README.md) | 16 MiB 闪存、8 MiB PSRAM、1.54 英寸 ST7789。六种玩法、共用组件、全局轮换 | 已在实机测试 · [S3 指南](esp32-s3/docs/README.md) |
| [ESP32-C3](esp32-c3/README.md) | 4 MiB 闪存、无 PSRAM、ST7789。浅湾单鱼缸，基础版或扩展版，支持联网天气 | 已编译和桌面测试，待实机验收 · [C3 帮助](esp32-c3/使用说明.html) |
| [ESP8266 D1 mini](esp8266/portable/README.md) | 4 MiB 闪存、ST7789。浅湾单鱼缸，基础版或扩展版，天气停用 | 已编译和桌面测试，待实机验收 · [8266 帮助](esp8266/portable/使用说明.html) |

### S3 固件下载

| 屏幕和接法 | 选择固件 |
| --- | --- |
| 自己接线的八针 ST7789 屏 | [外接屏版 ZIP](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/firmware/esp32-s3-local.zip) |
| 小智 1.54 一体屏，背光 GPIO13 | [小智一体屏版 ZIP](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/firmware/esp32-s3-local-xiaozhi-154.zip) |
| 上述一体屏另带兼容 I²S 功放，BCLK 15、WS 16、数据 7 | [小智扬声器扩展版 ZIP](https://github.com/bigsinger/cyber-fish/raw/refs/heads/main/firmware/esp32-s3-local-speaker-xiaozhi-154.zip) |

**三种芯片的固件不能互刷。** 同名小智设备的接法也可能不同，下载前请[核对完整引脚表](esp32-s3/docs/编译与烧录.md#使用预编译-zip)。如果手里是店家的 ESP8266 参考板，请看[原系统备份与恢复](esp8266/README.md)。FuBoTV 电子鱼缸 2.7 加密备份的恢复需要机主另存的密钥。

## 从开箱到第一条鱼

1. **还没有硬件**　用手机或电脑打开[在线试玩](https://bigsinger.github.io/cyber-fish/demo/)，点水面喂鱼，点顶部玩法名切换场景。无需下载，进度只存在当前浏览器，不会连接开发板。也可以[离线试玩](esp32-s3/docs/prototype/README.md)。
2. **手里是空白 S3**　先按[八线实物表](esp32-s3/docs/点屏与排障.md)接屏，再按[烧录指南](esp32-s3/docs/编译与烧录.md)选择空白板安装。已有存档的板子请走升级路径，先核对分区和资源包。
3. **屏幕已经有画面**　手机连接热点 **`cyber-fish`**，密码 **`12345678`**。提示无互联网时保持连接，打开 **[http://192.168.4.1/](http://192.168.4.1/)**。点顶部玩法名选择「赛博鱼缸」，轻点水面喂食。
4. **想让手机和电脑一起控制**　在热点下进入「设置 → 家庭网络」，连接家中 2.4 GHz Wi-Fi。复制显示的网址，切回家庭网络后打开。忘记地址时，在盒子运行中按住 **BOOT 约 3 秒**。

热点密码公开，建议在「设置」启用六位访问码。运行时短按 BOOT 触发第一个互动，双击触发第二个，按约 1 秒换景（星海会换星座）。小智扬声器版播放声音时，短按优先消音。[在线使用说明](https://bigsinger.github.io/cyber-fish/guide/#connect)里有配网二维码。需要离线查阅时，可提前保存[单文件 HTML](esp32-s3/docs/赛博鱼缸使用说明.html)，或从固件 ZIP 中解压 `使用说明.html`。日常遥控请用开发板的网址。

**iPad 上点了玩法却没切换？** 新版改进了触屏菜单，也兼顾了旧版 Safari。先刷新页面。实机控制台由开发板提供，仍在用旧版固件时请先看[升级指南](esp32-s3/docs/编译与烧录.md)，再重新打开设备网址。

## 资料与开发

| 想做什么 | 从这里开始 |
| --- | --- |
| 下载固件、比较版本、验证校验和 | [发布包与写入地址](firmware/README.md) · [SHA-256 清单](firmware/SHA256SUMS) |
| 解决黑屏或只有背光 | [点屏与排障](esp32-s3/docs/点屏与排障.md) · [店家接线图对照](esp32-s3/docs/店家接线图.md) |
| 自己编译、修改源码 | [S3 源码入口](esp32-s3/README.md) · [编译与烧录](esp32-s3/docs/编译与烧录.md) · [开发记录](esp32-s3/docs/development/开发记录.md) |
| 做一个桌面底座 | [外壳、纸样与底座设计器](esp32-s3/docs/enclosure/README.md)，模型尚未打印试装 |
| 了解素材来源 | [自绘素材与参考项目](esp32-s3/docs/参考项目与素材.md) · [原厂美术归档和使用范围](assets/README.md) |

C3 与 ESP8266 移植版共用部分 S3 源码和网页。自行构建时请保留仓库目录结构，进入对应芯片目录执行命令。

[demo]: https://bigsinger.github.io/cyber-fish/demo/
[guide]: https://bigsinger.github.io/cyber-fish/guide/
[fish]: https://bigsinger.github.io/cyber-fish/demo/#fish
[fireworks]: https://bigsinger.github.io/cyber-fish/demo/#fireworks
[farm]: https://bigsinger.github.io/cyber-fish/demo/#farm
[cats]: https://bigsinger.github.io/cyber-fish/demo/#cats
[dogs]: https://bigsinger.github.io/cyber-fish/demo/#dogs
[space]: https://bigsinger.github.io/cyber-fish/demo/#space
