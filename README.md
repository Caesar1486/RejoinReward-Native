# RejoinReward · 回归奖励（LeviLamina 原生）

按玩家「上次在线到本次登录」的间隔天数分档发放方块资源。离开越久，档位越高，但不叠加、不夸张。

## 特点

- 分档模型：默认 30 / 60 / 90 / 180 / 365 天五档，档位、物品、数量全部可配
- 方块资源：默认奖励铁块、红石块、石英块、金块、绿宝石块、钻石块、下界合金块等建造材料
- 金币奖励：每档可单独配 `coins`，与方块混发；借道经济插件的控制台命令，不硬编码任何插件类
- XUID 台账：以 XUID 为键，改名不影响记录，同一档位按「档位天数」冷却
- 顺延待领取：背包满时挂起档位，下次登录或 `/rejoin claim` 补发，资格不消耗
- 高性能：无周期任务，只在登录事件做一次判定与一次落盘；台账 tmp → bak → rename 原子替换
- 不伪造身份：只读玩家自身的 XUID，不做任何账号层面的替身

## 金币（可选）

在 `config/config.json` 里打开经济并填命令模板：

```json
"economy": {
  "enabled": true,
  "payCommand": "money add {player} {amount}"
}
```

`{player}` 换成玩家名（仅允许字母、数字、下划线，长度 1–16，防止命令注入），`{amount}` 换成金币数。命令以 Owner 权限从控制台执行，`mSuccessCount > 0` 视为成功。

档位里加 `coins`：

```json
{ "minDays": 30, "title": "回归礼·归来", "coins": 500, "items": [ ... ] }
```

- `coins: 0` 或省略：这一档只发方块
- `items: []` 且 `coins > 0`：纯金币档
- 经济插件临时不可用：方块照发，金币写进台账 `pendingCoins`，下次登录或 `/rejoin claim` 自动补发，不会重复领整档
- 模板没同时包含 `{player}` 与 `{amount}`：加载时告警并关闭金币，避免静默挂起

BDS 端请把 `payCommand` 改成你所装经济插件实际的加钱命令；插件不会替你猜命令语法。

## 命令

| 命令 | 权限 | 说明 |
|---|---|---|
| `/rejoin` | 所有人 | 领取本次回归奖励 |
| `/rejoin info` | 所有人 | 查看档位、开关与台账人数 |
| `/rejoin help` | 所有人 | 帮助 |
| `/rejoinadm status` | 管理员 | 输出配置快照 |
| `/rejoinadm reload` | 管理员 | 重载配置与台账 |
| `/rejoinadm reset <玩家>` | 管理员 | 清除该玩家的领取标记与待领取 |
| `/rejoinadm resetall` | 管理员 | 清空全部台账 |

## 文件

- `config/config.json`：档位与开关，首次启动自动生成
- `data/lastseen.json`：XUID 台账，写入走临时文件替换

## 构建

需要 Windows + xmake + LLVM（LeviLamina 26.60.x）。仓库自带 GitHub Actions：单元测试（Linux g++）→ 构建（windows-latest + clang-cl）→ 冒烟（BDS 1.26.60 实机加载）。

## 许可

MIT。源码与构建脚本随包提供。
