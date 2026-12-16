# ZX1AutoCraft 0.1.0 · 地平线 ZX‑1 自动制作接入

Fallout 4 1.10.163.0 · F4SE 0.6.23 · Address Library 1.10.163 · Horizon 1.9.4d · ZX‑1 Data Expansion 1.2。依赖扩容脚本已有的三组外部数组。未适配 NG 或 AE。

## 游戏内行为

进入存档或新游戏后，等待约 10 秒非暂停时间及 ExternalImportReady。按原始插件名和本地 FormID 识别武器。读取主表、启用制作的 CraftingAddon.NewWeapons 和实际外部表，跳过已有目标。掉落和拆解声明不占用制作名额。通过 AddExternalWeapon 添加新的 WeaponItem，不引用样本的等级列表，沿用原来的逆向、制作、解锁及技能条件。注册时不自动解锁。标签为 ZX1Auto/插件名:本地ID，加载排序变化不影响标签。

仓库内 Catalog.inc 固化生存大修 v1.57 静态模拟给出的 164 个候选映射和专用记录分类，命中已有制作声明时优先跳过。实际数量取决于存档、加载内容和剩余槽位。后加武器按实时 WEAP、默认 OBTS 和非可选 OMOD 关键词分类。多模板冲突且无默认项、没有依据的条目写明错误。已知专用记录、不可玩记录、投掷布设等不作普通成品。插件更新后若复用旧 FormID，固化分类可能需要调整。未解析脚本动态改造、所有可选组件或实例独有属性。

配方为参考值。AKM 对应普通步枪，穿裂者对应轻机枪。信号枪和强酸水枪按 Combat Pistol，注射器按 Combat Rifle。低温及燃烧喷射类等参照重型能量配方，爆炸发射类参照肩扛机枪。三项疑似错指的维和手枪、日行者及血腥玛丽按原任务样本成本新增，原任务不变。类比成本及特殊成品需用户验收。

## 日志和边界

查看 MO2 虚拟 Data 下的 F4SE/Plugins/ZX1AutoCraft.log（新文件通常在 overwrite）。scan 为数据统计，registered 表示在外部表读到同一武器和标签，end 列出注册数、错误和剩余项。读取失败或派发后 15 秒未观察到条目会报错停止该轮，避免继续并发写入。逐项检查空位，不改动容量。其他脚本若在本插件检查后异步写表，仍有时序风险。读档会重新扫描。

不覆盖地平线脚本、ESP 或用户设置。移除前保留存档备份，停用后读档由地平线自行重建外部表，之前记录的标签是否保留取决于其清理逻辑。本插件不清理存档。

## 构建

在递归初始化子模块后，使用 Windows x64、VS C++23 工具链、Windows SDK、PowerShell 7.4+ 和 xmake 3.x。将 xmake 加入 PATH，在仓库根目录执行 ./build.ps1。产物为 dist/F4SE/Plugins/ZX1AutoCraft.dll。通过 MO2 独立模组加载，无需新的 ESP。

正常构建直接使用已提交的目录数据。catalog.py 仅供在原 MO2 工作区重新提取参考值，从 MO2 根目录运行，依赖 .dev-workflow/zx1-auto-integration/分类规则V2 的 classify.py、全量分类和配方引用表及对应的游戏插件。版本及数据变化时应一起更新。游戏运行不依赖 Python 或这些表。
