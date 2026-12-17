# M5Burner 发布资料包 — Pulse Clash (CoreP4X + StackChan)

本目录已准备好直接上传至 **M5Burner Web** (`https://burner.m5stack.com/`) 或 **M5Burner 桌面端** 的全套文件。

## 1. 待上传文件
- **合并固件（推荐，单文件从 `0x0` 烧录）**：`PulseClash_CoreP4X_StackChan_v1.0.0_merged_0x0.bin`
  - 芯片：`ESP32-P4`（Flash: `16MB`, Mode: `DIO`, Freq: `80MHz`，大小 `2.56 MiB`）
  - 烧录偏移：**`0x0`**（已内置 `0x2000` bootloader、`0x9000` partition-table、`0x30000` app）
  - `SHA256`: `75720c779f4c997ed15dc3826c8cdb0030c01eebf3ba436d26a8bd3635278190`
- **封面图**：`cover_pulse_clash_corep4x.png`（`800×450` 16:9 封面）

> 如需分片上传，也可直接使用 `../build/` 中的三个文件：
> - `0x2000`: `bootloader/bootloader.bin`
> - `0x9000`: `partition_table/partition-table.bin`
> - `0x30000`: `pulse_clash.bin`

---

## 2. 表单可直接复制粘贴的元信息

- **Name（固件名称）**：`Pulse Clash - StackChan Edition`
- **Version（版本）**：`1.0.0`
- **Device Type（目标设备）**：`CoreP4X`（需搭配 StackChan Body 底座以体验舵机表情、RGB 灯效与 NFC 刷卡）
- **Description（中英双语简介）**：

```text
Pulse Clash for M5Stack CoreP4X + StackChan Body!
A cozy tabletop collectible card battle game with live servo emotions, RGB lighting, digital-pulse arcade SFX, and NTAG215 NFC player cards.

Features:
- 4-Way Touch Controls: Swipe up, hold, double-tap, or tap-card + tap-table to play; swipe horizontally on overflowing hand/board rows.
- Live StackChan Rival: Dynamic 3/4 OLED expressions, servo body reactions, RGB effects, and 19 synthesized digital-pulse SFX.
- Hearthstone-Style Deck Studio & NFC Player Cards (NTAG215): Tap a blank card to register name, open 5 starter packs (50 cards in Green/Blue/Purple/Red shells), inspect decks with a live 6-bar Mana Curve + auto-sorted Card Strip + Hero Card Showcase, build 12-card decks in a split-screen filterable binder, and write & verify directly onto the card.
- Full Trilingual UI (中文 / English / 日本語), optional 15s/30s turn timer, and fullscreen battle history log.

---
《脉冲对决》M5Stack CoreP4X + StackChan 桌面卡牌对战版！
- 治愈系手作桌游风格 UI，支持手牌与桌面卡牌左右滑动、上滑/长按/双击/点选四合一出牌。
- 拟人化 StackChan 对手：动态 OLED 表情、双舵机肢体反应、RGB 氛围灯与 19 种脉冲街机音效。
- 炉石风卡组收藏与构筑系统 + NFC 玩家制卡（支持 NTAG215）：顶部实时 6 柱法力曲线、左自动按费卡条 + 右高清大卡展台、编辑时左手筛选卡册 + 右手实时卡条联动；刷空白卡免费抽 5 包共 50 张绿/蓝/紫/红壳卡牌并写入校验。
- 内置简体中文 / English / 日本語三语切换、15秒/30秒回合倒计时与全屏历史战报。
```

---

## 3. 在 `https://burner.m5stack.com/` 上传步骤
1. 使用 **Chrome / Edge** 打开 [https://burner.m5stack.com/](https://burner.m5stack.com/)，点击右上角登录你的 **M5Stack 社区账号**。
2. 点击左下角 **USER CUSTOM** → **Publish**（发布自定义固件）。
3. 按上方表单填入名称、版本、设备类型与简介。
4. **Firmware** 选择 `release/PulseClash_CoreP4X_StackChan_v1.0.0_merged_0x0.bin`（起始地址 `0x0`）；**Cover** 选择 `release/cover_pulse_clash_corep4x.png`。
5. 点击 **Upload** 上传，成功后即可公开 **Publish** 或点击 **Share** 生成 **Share Code** 分享给好友直接烧录。
