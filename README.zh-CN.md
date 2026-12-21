# 微粒（Pulvis 1.0）—— VST3 与 Audio Units 颗粒合成插件

<div align="center">

[English](README.md) · **简体中文** · [Русский](README.ru.md)

</div>

<p align="center"><a href="https://pulvis.cnquake.xyz/"><img src="assets/osc-zh-CN.png" width="760" alt="Grain Osc 颗粒振荡器中文面板"></a></p>

<p align="center"><strong>把时间停驻，让音色生长。</strong></p>

<p align="center">基于 Csound 的一款音频效果器和两款 MIDI 乐器。Windows VST3 已通过测试，macOS VST3 和 AU 待验证。</p>

<p align="center"><a href="assets/freeze-zh-CN.png"><img src="assets/freeze-zh-CN.png" width="46%" alt="Freeze FX 冻结效果器中文面板"></a> <a href="assets/sample-zh-CN.png"><img src="assets/sample-zh-CN.png" width="46%" alt="Grain Sample 颗粒采样器中文面板"></a></p>

## 安装与卸载

<p align="center"><img src="assets/windows-x64.png" width="231" alt="Windows x64"></p>

### Windows x64 · VST3

1. 关闭宿主，从 **Releases** 下载 `Pulvis-VST3-1.0-windows-x64.exe`。双击安装包，选择语言并允许系统安装。三款插件均内置 Csound，安装到 `C:\Program Files\Common Files\VST3`。当前安装包未签名，请用 `SHA256SUMS.txt` 核对 SHA-256。
2. 如需手动安装，改用 `Pulvis-VST3-1.0-windows-x64-psal.zip`。解压后将三个完整的 `.vst3` 文件夹复制到上述目录。如果宿主会扫描 `%LOCALAPPDATA%\Programs\Common\VST3`，也可放在该目录。每款插件只保留一份。
3. 重启宿主，重新扫描插件并搜索 **Pulvis**。在音频轨加载 **Freeze FX**，在接收 MIDI 的乐器轨加载 **Grain Osc** 或 **Grain Sample**。

### macOS 12 及以上 · VST3 与 AUv2

[macOS 自动构建流程](.github/workflows/macos.yml)面向 Apple Silicon 和 Intel。**Mac 构建和宿主测试尚待验证。** 工作流成功后，从 Actions 下载安装包产物，解压并双击 `Pulvis-1.0-macos-universal.pkg`。默认测试包没有 Developer ID 签名和公证，macOS 可能会拦截。公开分发前请参阅[构建与签名说明](docs/BUILD-AND-TEST.md)。

插件安装到 `/Library/Audio/Plug-Ins/VST3` 和 `/Library/Audio/Plug-Ins/Components`。在宿主中重新扫描，Logic Pro 用户选择 AU。macOS 与 Windows 共用可缩放面板、控件和粒子、波形、FFT 三种视图。Mac 上按住 **Option** 单击可输入数值，按住 **Control** 单击相当于右键。截图来自 Windows。

<details>
<summary>更新或卸载</summary>

先备份工程和 WAV，关闭宿主。更新时运行新版安装包。Windows 安装版可在**设置 → 应用 → 已安装的应用 → Pulvis VST3** 中卸载。手动安装版和 macOS 版只需从对应目录中移走这三款 Pulvis 插件。使用旧版合并乐器 **Grain Instrument** 的工程仍需保留旧插件，旧轨道无法自动迁移。

</details>

[CsModular 版](https://github.com/NJyutong/csmodular-pulvis)单独发布。测试结果和已知限制见[后端审查记录](docs/BACKEND-REVIEW.md)。

## 三款插件

- **Pulvis Freeze FX（冻结效果器）** 记录最近 8 秒的实时音频。点击雪花可暂停写入，也可以捕捉一份快照，在继续录音时播放快照。
- **Pulvis Grain Sample（颗粒采样器）** 提供 8 个外部 WAV 槽，每个槽可以单独设置 MIDI 根音。可扫描文件、锁定位置或反向播放颗粒。
- **Pulvis Grain Osc（颗粒振荡器）** 从正弦波、三角波、锯齿波或方波生成颗粒。调节相位扭曲与散布，可以让稳定的长音逐渐展开。

三款插件默认输出立体声，宿主请求单声道时输出左右声道均值。Freeze 支持单声道和立体声输入。两款乐器优先播放最后按下的音符，松键后回到仍按住的上一个音符。

## 快速上手

1. **先弹一个音。** 调低轨道音量，加载 Grain Osc，按住 MIDI 音符 60。试试三角波，把**粒长**设为 120 ms，再慢慢增大**宽度**。
2. **把声音定格。** 在 Grain Osc 后插入 Freeze FX。弹奏两秒后点击**捕捉**，面板自动切换到**快照**。将**干湿**调至 100%，松开琴键，在**粒子**视图里拖动快照波形。切回**实时**即可重新跟随输入。
3. **演奏自己的 WAV。** 在另一条乐器轨加载 Grain Sample。双击编号槽选择文件，或直接把 WAV 拖进槽内。演奏 MIDI 60，拖动波形调整位置。左键点击**根音**升高一个半音，右键降低一个半音。
4. **保存工程。** Freeze 把快照的单声道音频存入工程。Sample 保存各槽的文件路径、SHA-256 和根音。请将原始 WAV 与工程一起备份。

### 面板与设置

- 单击右上角的语言按钮，可以在 **English**、**简体中文**和 **Русский** 之间切换，也可以从 **⋯ → 语言** 直接选择。每个新建的插件控制器默认使用英语。宿主的插件列表保留英文名称。
- 点击 **⋯**、底部设置按钮或右键点击面板，打开设置。**粒子**显示活动颗粒，**波形**显示音源，**FFT** 显示输出频谱。点击右侧窗函数曲线可切换汉宁窗、三角窗或布莱克曼窗。
- 上下拖动旋钮调整数值。按住 **Shift** 微调。在 Windows 上按住 **Alt**、在 Mac 上按住 **Option** 单击旋钮可输入准确数值。双击恢复默认值，单击输出电平表可清除峰值警示。

## 控件

| 控件 | 作用与范围 |
|---|---|
| 密度、粒长 | Freeze 和 Sample 为每秒 0–24 粒，Osc 为每秒 0–48 粒。粒长为 2–400 ms。 |
| 音高、音高散布 | 移调范围为 −48 至 +48 半音，随机散布最大为 24 半音。 |
| 回看、位置、相位扭曲 | 分别控制 Freeze 回看深度、WAV 读取位置和振荡波形的相位变化。 |
| 散布、种子 | 改变颗粒的起始位置、相位或触发时间。种子决定随机序列。 |
| 声像、宽度、输出 | 调整左右位置、立体声宽度和输出增益。增益范围为 −24 至 +12 dB。 |
| 反馈、干湿 | Freeze 最多将 95% 的湿声送回录音缓冲。干湿控制原声与处理声的比例。 |
| 扫描、锁定、方向 | Sample 每秒扫描文件长度的 −100% 至 +100%。锁定可保持当前位置。Sample 和 Freeze 支持颗粒反放。 |
| 节拍同步 | 选“自由”手动控制密度，或跟随宿主速度，选择 1/1 至 1/32 的时值，含 1/8T 和 1/16T 三连音。 |
| 音高量化、主音 | 两款乐器按音阶和主音量化音高。Freeze 只量化相对于当前音高的音程。 |
| 性能模式 | 自动、省电、均衡、高质量。播放有爆音时可先试省电模式。 |

## WAV 支持与常见问题

- **支持的格式**包括小端 RIFF/WAVE PCM 8/16/24/32 位、IEEE 浮点 32/64 位及标准的可扩展 PCM 和浮点格式。支持 1–8 声道，采样率 8–384 kHz，单个文件**最长 60 秒，最大 256 MiB**。颗粒音源只读取第一声道。
- **采样缺失或已变更**时，使用**定位**查找内容相同的文件，用**替换**接受不同的音频。加载失败时原槽内的有效采样仍可使用。
- **听不到声音**时，检查轨道监听、MIDI 路由、输出通道和自由模式下的密度。Sample 需要选中已载入 WAV 的槽，Freeze 播放快照前需要先捕捉音频。发行包不附带演示 WAV。
- **播放卡顿**时，缩短粒长、降低密度或增大宿主缓冲区。同时替换多个大文件会占用额外内存。
- 如果同时替换多个大采样时出现爆音，可先尝试将缓冲区设为 512 帧。

## 许可证

Copyright © 2026 Zhang Shengwei

本审计候选版采用 [Pulvis 源码可用许可协议第 1.0 版](LICENSE)（PSAL-1.0），不属于 OSI 认可的开源软件。既有 GPL-3.0-only 授权继续有效。个人非商业使用、非商业教学及学术研究免费。符合第 3 条的新兴音乐创作者和小型工作室可自行申报，按粉丝人数最高的单个平台计算，上限为 20,000 人（含本数），超出后有 90 个自然日过渡期。商业音乐制作或发行须事先签约并一次性付费。企业及第三方集成须另行签约。

可阅读、研究、私下修改及编译源码，依第 6 条标明改动后可非商业分享修改版源码。未经授权不得分发二进制文件、重新打包发行、转售或商业集成。第 8 条 De-Claude 对 Anthropic 和 Claude 处理源码作出专项限制。商业授权请私下联系权利人（njyutongz@gmail.com）。完整条件以许可协议和双方签订的合同为准。

在“设置 → 授权管理”中可申报资格、查看条款、导入或移除离线证书。免费使用无需注册或激活。本候选版尚未配置正式签发公钥。[简体中文参考译本](docs/licensing/LICENSE.zh-CN.md) · [常见问题](LICENSING_FAQ.md) · [第三方声明](SOURCES.md)

首次打开任一插件界面时，系统会自动为所有用户（包括个人免费用户）随机生成本机许可证 ID。同一系统账户下的三个插件共用该 ID。绑定码由该 ID 和根据 ID 与电脑名计算出的摘要组成。插件不读取硬件序列号，也不会自动上传信息。更改电脑名后，商业用户可申请补发原授权范围内的证书，无需重复购买。免费用户仍可离线使用。
