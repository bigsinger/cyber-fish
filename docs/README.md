# 赛博盒子 · 文档导航

[项目首页](../README.md) · [在线使用说明](https://bigsinger.github.io/cyber-fish/guide/) · [在线试玩](https://bigsinger.github.io/cyber-fish/demo/) · [文档归档](history/)

[S3 安装与升级](编译与烧录.md) · [硬件适配](../ports/) · [开发文档](development/) · [Lua 接口](development/3.4Lua接口.md)

[S3 设备指南](设备指南.md) · [当前固件](../packages/firmware/) · [玩法 ZIP](../packages/themes/)

**按手里的设备选择入口。** 这里使用 ESP32-S3 N16R8 和 1.54 英寸 ST7789。其他板型请看 [ESP32-C3](../ports/esp32-c3/README.md)、[ESP8266 移植版](../ports/esp8266/README.md)或[店家参考板恢复](../ports/esp8266/reference/README.md)。

[开发文档与复测](development/README.md) · [星海和鱼缸叠加优化](history/星海鱼缸叠加优化.md) · [九玩法基准](history/农场星海与组件实测.md) · [首次拆包对比](history/CBR1实机对比.md)

## 第一次使用

| 目前进度 | 接下来做什么 |
| --- | --- |
| 还没有买板子 | 直接[在线试玩](https://bigsinger.github.io/cyber-fish/demo/)九种玩法，也可以按[离线试玩指南](prototype/README.md)在本地打开。两种方式都不会向实机发指令。 |
| 正准备接线 | 看[八根线的实物照片](点屏与排障.md)和[店家图对照](店家接线图.md)。注意照片中的橙线拍摄于改线前，本机 BL 最终接第二个 3V3。 |
| 第一次写入或从旧版本升级 | 先[核对发布包与硬件](编译与烧录.md)。CBR1 和旧版布局不同，空板出厂玩法镜像会覆盖已装包。 |
| 屏幕已有画面 | 未联网时连接 `CyberBox/XXXX`，后四位以本机为准，密码 `12345678`，打开 [直连控制台](http://192.168.4.1/)。已联网时请快速按两次 BOOT，第二次按住约 3 秒查看局域网地址，约 6 秒可临时开启热点。 |
| 有光但没有画面 | 按[点屏记录](点屏与排障.md)分别检查背光、复位、片选和屏幕驱动。先保留现有存档。 |
| 希望小智的喇叭发声 | 先[核对引脚和扩展版固件](编译与烧录.md)。CBR1 按需组包时加 [`--audio`](../packages/)。参阅[语音声效操作](赛博鱼缸使用说明.html#sound)和[预置素材表](../engine/art/speaker/README.md)。 |
| 想做外壳 | 查[外壳与底座](enclosure/README.md)、[A4 纸样](enclosure/纸样.html)和[底座设计器](enclosure/底座设计器.html)。建议先用纸样核对尺寸，尚未验证打印装配。 |

## 在手机和 iPad 上查操作

打开[在线使用说明](https://bigsinger.github.io/cyber-fish/guide/)，点[操作目录](https://bigsinger.github.io/cyber-fish/guide/#directory)按需跳转。准备连接盒子热点时，建议先保存[单文件说明](赛博鱼缸使用说明.html)或从固件 ZIP 中解压 `使用说明.html`。离线打开也能查看二维码、接线图和实机样片。

| 想做什么 | 在说明中选择 | 在控制台操作 |
| --- | --- | --- |
| 用家里多台设备遥控 | [家庭网络、六位访问码](https://bigsinger.github.io/cyber-fish/guide/#lan) | 直连热点后打开「设置」，接入 2.4 GHz Wi-Fi，记下数字地址 |
| iPad 选了玩法没切换 | [Safari 触屏菜单](https://bigsinger.github.io/cyber-fish/guide/#ipad) | 刷新页面，点顶部玩法名再选目标。使用旧版实机时先[升级 S3](history/2.0编译与烧录.md) |
| 管理主题包 | [玩法 ZIP](https://bigsinger.github.io/cyber-fish/guide/#bundles) | 在「全局 → 玩法主题」添加、更新、回滚、导出、删除。[按需下载玩法 ZIP](../packages/) |
| 布置金龙鱼 | [布置和互动](https://bigsinger.github.io/cyber-fish/guide/#fish) | 选「生态鱼缸」，在「布置 → 元素」添加金龙鱼，最后选择「仿真」画风 |
| 更新调休日历、设置节日提醒 | [日期时间](development/4.2日期时间.md) | 有声版 4.2 将闹钟移至「插件 → 日期时间」。服务要启动，日常使用请打开自启 |
| 在实屏显示信号波动 | [Wi-Fi 探人](development/4.2Wi-Fi探人.md) | 连上家庭 Wi-Fi 后校准。只能观察波动，无法确认是否有人 |
| 让闹钟重响 | [闹钟重响与取消](https://bigsinger.github.io/cyber-fish/guide/#rerings) | 不操作会在首响后第 10、20 分钟各重响一次。按键或网页可以停止和取消重响 |
| 用一个按键轮流互动 | [BOOT 快捷操作](https://bigsinger.github.io/cyber-fish/guide/#screen) | 短按依次执行下一项，双击固定执行第二项。播放声音或响铃时，短按优先停止 |
| 用语音控制盒子 | [小智语音和自动待机](https://bigsinger.github.io/cyber-fish/guide/#voice) | 在「插件 → 智能语音」启用对话。回答与试听统一用「全局 → 扬声器音量」调节，范围为 0%–100%。回答时说“你好小智”打断，看到“请说话”再问。回答结束后的倒计时内可以直接追问。换玩法只显示新画面和“已切换” |
| 让玩法朗读文字 | [自定义服务与玩法播报](https://bigsinger.github.io/cyber-fish/guide/#voice-say) | 选择支持文字转语音的自定义服务，打开「允许玩法播报」并保存，再点「试听朗读」。小智官方模式不提供这一项 |
| 让互动发声 | [小智扬声器版](https://bigsinger.github.io/cyber-fish/guide/#sound) | 调低全局音量，开启「互动 → 语音声效」和「手动互动时播放音效」。自动事件不会触发音效 |
| 设置改乱了 | [恢复默认配置](https://bigsinger.github.io/cyber-fish/guide/#reset-config) | 在「全局」确认重置所有玩法的布置和互动，保留个人内容与联网设置 |
| 做生日贺卡 | [生日祝福](https://bigsinger.github.io/cyber-fish/guide/#birthday) | 42 款内置点缀，另可上传 2 张图片。每个玩法最多同时摆九件。选小号、中号或大号蛋糕，搭配生日背景、爱心烟花和留言 |
| 固定当前鱼缸或星空 | [轮换与固定](https://bigsinger.github.io/cyber-fish/guide/#global) | 「全局」先关自动切换主题，再按需关闭自动换景和自动换画风 |
| 摆一群小动物 | [场景点缀](https://bigsinger.github.io/cyber-fish/guide/#scene-decor) | 「互动 → 场景点缀」中，鸟群在「飞鸟」，蝶群和蜂群在「蝴蝶」。拖动一处可移动整群 |
| 学认星座 | [全天 88 星座](https://bigsinger.github.io/cyber-fish/guide/#sky) | 「布置 → 元素」选择星座分组和卡片，「互动」描星或认星 |
| 在鱼缸里放烟花 | [共用组件](https://bigsinger.github.io/cyber-fish/guide/#global-fire) | 「互动 → 场景点缀 → 烟花」选择花型，清空后停止自动燃放 |
| 轮播留言 | [播放内容](https://bigsinger.github.io/cyber-fish/guide/#tips) | 在「互动 → 温馨提示」导入所需类型。选择顺序或随机轮播，间隔 0 分钟表示连续播放 |
| 只播自己的留言 | [导入留言](https://bigsinger.github.io/cyber-fish/guide/#write-note) | 移除不需要的全局引用，再导入「我的留言」，或用「自定义添加」创建本玩法专用提示 |
| 收起预览 | [预览与截图](https://bigsinger.github.io/cyber-fish/guide/#fish) | 点预览右下角的收起按钮。收起后仍可操作，点「展开预览」恢复 |
| 查帧率或内存 | [预览与截图](https://bigsinger.github.io/cyber-fish/guide/#fish) | 点右上角的「？」。网页帧率和实屏帧率分别统计 |

## 查看实测与实现

从[开发入口](development/README.md)查构建命令、运行时资源、预览协议及性能验证。早期记录保留了当时的 UI、程序大小和测量条件，便于比较技术取舍。

| 主题 | 参考资料 |
| --- | --- |
| 选包与发布 | [默认无声鱼缸，`--audio` 选有声九玩法](../packages/) · [引擎与固定资源](../engine/README.md) · [玩法包开发规范](development/玩法包规范.md) |
| 星海与烟花 | [88 座的星表与连线](development/星图数据.md) · [星图样片](images/sky-88.jpg) · [烟花样片](images/fire-interactions.jpg) |
| 实时预览 | [星海与鱼缸](history/星海鱼缸叠加优化.md) · [农场与星海](history/农场星海与组件实测.md) · [烟花与鱼缸](history/烟花与鱼缸预览实测.md) · [预览测试工具](../engine/tests/checks/preview.cjs) · [增量协议回放](../engine/tests/checks/boxdelta.cjs) |
| 鱼缸画质 | [宠物与预览](history/高清宠物与自动预览.md) · [背景与随机钓鱼](history/背景与随机钓鱼.md) · [星露溪谷](history/星露溪谷实测.md) · [字符鱼](history/字符版实测.md) |
| 共用功能 | [时间、日期和电量](history/屏幕组件.md) · [提示语的保存和播放](history/自动温馨提示.md) · [控制台与容量](history/控制台与容量.md) |
| 4 MiB 移植 | [当前引擎的容量约束](../engine/README.md) · [参考板容量](history/参考板容量.md) · [按需解码](history/按需解码与移植.md) · [分行资源](history/分行资源.md) · [扩展包压缩](history/扩展包压缩.md) |
| 开发过程 | [历次开发记录](history/开发记录.md) · [早期版本](history/tools/README.md) · [参考项目与素材](参考项目与素材.md) · [原厂美术说明](../engine/art/source/README.md) |

[九个原生玩法的设计依据](history/九种玩法.md)和[候选玩法调研](history/候选玩法调研.md)供备查。当前 S3 可选九款原生玩法和五款 Lua 玩法，见[主题目录](../packages/themes/)。
