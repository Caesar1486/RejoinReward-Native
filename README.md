# RejoinReward

BDS + LeviLamina 原生 C++ 回归奖励模组。按玩家「上次在线到这次登录」隔了多少天分档发方块，离开越久档位越高；同一档不重复领，背包满或经济插件不可用时挂起，下次补发。

## 装

1. 服务端先装好 LeviLamina 26.60.x（BDS 1.26.60）
2. 解压 `RejoinReward-server-windows-x64.zip`，把 `RejoinReward/` 整个放进 `mods/`
3. 起服。第一次会在 `mods/RejoinReward/config/config.json` 写一份默认配置

```
mods/
└── RejoinReward/
    ├── RejoinReward.dll
    ├── manifest.json
    ├── config/
    │   └── config.json       ← 第一次启动才有
    └── data/
        └── lastseen.json     ← XUID 台账
```

日志里能看到 `RejoinReward 已启用` 和一行档位、经济开关的快照。

## 档位怎么算

- 玩家离服时把当前时间记进台账；下次进服时用 `现在 - 上次在线` 算出离开天数
- 在 `tiers` 里找 `minDays <= 离开天数` 的最高一档
- 低于全局 `minDays`（默认 30）不触发
- 同一档位有冷却：领过之后 `tier.minDays` 天内再次回归不重复发这一档，但可以领更高的档
- 无周期任务，只在登录与离服事件上做判定和落盘

默认五档：

| 档位 | 称号 | 物品 |
| --- | --- | --- |
| 30 天 | 回归礼·归来 | 铁块 ×8、红石块 ×4、石英块 ×16 |
| 60 天 | 回归礼·挂念 | 金块 ×4、铁块 ×16、绿宝石块 ×2 |
| 90 天 | 回归礼·久别 | 钻石块 ×2、金块 ×8、青金石块 ×4 |
| 180 天 | 回归礼·重逢 | 下界合金块 ×1、钻石块 ×4、绿宝石块 ×6 |
| 365 天 | 回归礼·故人 | 下界合金块 ×2、钻石块 ×8、绿宝石块 ×12、金块 ×16 |

## 命令

| 命令 | 权限 | 说明 |
| --- | --- | --- |
| `/rejoin` | 所有人 | 领取本次回归奖励 |
| `/rejoin info` | 所有人 | 查看档位、开关与台账人数 |
| `/rejoin help` | 所有人 | 帮助 |
| `/rejoinadm status` | 管理员 | 输出配置快照 |
| `/rejoinadm reload` | 管理员 | 重载配置与台账 |
| `/rejoinadm reset <玩家>` | 管理员 | 清除该玩家的领取标记与待领取 |
| `/rejoinadm resetall` | 管理员 | 清空全部台账 |

## 配置

`mods/RejoinReward/config/config.json`，改完 `/rejoinadm reload`。

| 键 | 默认 | 说明 |
| --- | --- | --- |
| `enabled` | `true` | 总开关 |
| `autoClaim` | `true` | 登录时自动尝试发奖；关掉后要玩家自己 `/rejoin` |
| `minDays` | `30` | 全局最低回归天数，钳到 1..3650 |
| `economy.enabled` | `false` | 金币奖励开关 |
| `economy.payCommand` | 空 | 加钱命令模板，见下节 |
| `tiers` | 五档内置 | 数组，每项 `minDays`、`title`、`coins`、`items`（`type` + `count`） |

校验：

- `tiers` 为空回退内置五档；同一天数重复的档位只保留第一个
- 一档既没有物品也没有金币会被跳过；`title` 为空自动生成「回归礼·N 天」
- 最低档低于 `minDays` 会被抬到 `minDays`
- 背包满时档位挂到 `pendingDays`，这一档的金币一起挂起，下次登录或 `/rejoin claim` 时补发
- 物品 id 不合法的条目被丢弃并告警

## 金币（可选）

`config.json` 里打开经济并填命令模板：

```json
"economy": {
  "enabled": true,
  "payCommand": "money add {player} {amount}"
}
```

`{player}` 换成玩家名（只允许字母、数字、下划线，长度 1–16，防命令注入），`{amount}` 换成金币数。命令以 Owner 权限从控制台执行，`mSuccessCount > 0` 算成功。

档位里加 `coins`：

```json
{ "minDays": 30, "title": "回归礼·归来", "coins": 500, "items": [ ... ] }
```

- `coins: 0` 或省略：这一档只发方块
- `items: []` 且 `coins > 0`：纯金币档
- 经济插件临时不可用：方块照发，金币写进台账 `pendingCoins`，下次登录或 `/rejoin claim` 自动补发，不会重复领整档
- 模板没同时包含 `{player}` 和 `{amount}`：加载时告警并关闭金币

`payCommand` 要填你所装经济插件实际的加钱命令，模组不猜语法。

## 数据

`mods/RejoinReward/data/lastseen.json`，按 XUID 存：`name`、`lastSeen`、`lastClaimDays`、`lastClaimAt`、`pendingDays`、`pendingCoins`、`returns`。写入先写临时文件，再备份旧文件、改名替换。

## 自己编

要 Windows、xmake、clang-cl：

```
xmake f -y -p windows -a x64 -m release --toolchain=clang-cl
xmake -y
```

产物在 `bin/`，modpacker 打成 `RejoinReward/` 目录。

core 层不依赖 LeviLamina：

```
g++ -std=c++20 -Wall -Wextra -I src tests/core_tests.cpp src/core/*.cpp -o t && ./t
```

36 个断言，覆盖档位匹配、冷却判定、金币模板校验和配置归一化。

## 许可

MIT