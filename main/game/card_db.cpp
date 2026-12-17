#include "card_db.hpp"

#include <cstring>

namespace {

const CardDef kCards[kCardCount] = {
    // --- MAIN UNITS (0..17) ---
    { 0,  "H038",  "xiao_yin",
      "小印",     "Stamp",     "スタンプ",
      "1费稳健先锋",       "Steady 1-cost unit",   "安定の1コスト先鋒",
      "小印上场！",        "Stamp deployed!",      "スタンプ出撃！",
      CardKind::MAIN, CardSeries::STAMP, 1, 2, 2, false, false, 0, false, CardEffect::NONE, 0, false, 0 },

    { 1,  "H039a", "art_h039a",
      "短印",     "Pico",      "ピコ印",
      "速攻 入场即打",     "Rush: strikes now",    "速攻：即アタック",
      "短印速攻！",        "Pico rush!",           "ピコ速攻！",
      CardKind::MAIN, CardSeries::STAMP, 1, 2, 1, false, true,  0, false, CardEffect::NONE, 0, false, 1 },

    { 2,  "H039f", "art_h039f",
      "大印",     "StampS3",   "大スタンプ",
      "3攻高攻尖兵",       "High-ATK 3/1 striker", "攻撃3のアタッカー",
      "大印强袭！",        "StampS3 strike!",      "大スタンプ強襲！",
      CardKind::MAIN, CardSeries::STAMP, 1, 3, 1, false, false, 0, false, CardEffect::NONE, 0, false, 2 },

    { 3,  "H027",  "dian_zhen",
      "点阵哨",   "Matrix",    "マトリクス",
      "护卫 拦截敌方攻击", "Guard: blocks foes",   "ガード：敵を遮断",
      "点阵哨护卫！",      "Matrix guard up!",     "マトリクス防御！",
      CardKind::MAIN, CardSeries::ATOM,  2, 1, 4, true,  false, 0, false, CardEffect::NONE, 0, false, 3 },

    { 4,  "H028",  "art_h028",
      "小三",     "AtomS3",    "アトムS3",
      "2费强攻 3攻2耐",    "Agile 3/2 fighter",    "機動3/2ファイター",
      "小三出击！",        "AtomS3 attack!",       "アトムS3出撃！",
      CardKind::MAIN, CardSeries::ATOM,  2, 3, 2, false, false, 0, false, CardEffect::NONE, 0, false, 4 },

    { 5,  "H029a", "art_h029a",
      "小三眼",   "AtomCam",   "アトム目",
      "入场对敌方伤害 1",  "On play: deal 1 dmg",  "登場時：敵に1ダメ",
      "小三眼锁定！",      "AtomCam locked on!",   "アトム目ロックオン！",
      CardKind::MAIN, CardSeries::ATOM,  2, 3, 1, false, false, 0, false, CardEffect::PLAY_DAMAGE, 1, false, 5 },

    { 6,  "H030a", "art_h030a",
      "小三话",   "AtomEcho",  "アトム声",
      "入场抽牌 1",        "On play: draw 1",      "登場時：1枚ドロー",
      "小三话补牌！",      "AtomEcho draw!",       "アトム声ドロー！",
      CardKind::MAIN, CardSeries::ATOM,  2, 2, 2, false, false, 0, false, CardEffect::PLAY_DRAW, 1, false, 6 },

    { 7,  "H039e", "art_h039e",
      "远印",     "LoRaBox",   "遠スタンプ",
      "入场修复核心 3",    "On play: heal +3",     "登場時：コア+3回復",
      "远印回充！",        "Core healed +3!",      "コアを3回復！",
      CardKind::MAIN, CardSeries::STAMP, 2, 1, 3, false, false, 0, false, CardEffect::PLAY_HEAL, 3, false, 7 },

    { 8,  "H003",  "art_h003",
      "火头",     "FireCore",  "ファイア",
      "速攻 入场伤害 1",   "Rush + deal 1 dmg",    "速攻＋登場1ダメ",
      "火头突击！！",      "FireCore blitz!",      "ファイア突撃！！",
      CardKind::MAIN, CardSeries::CORE,  3, 3, 3, false, true,  0, false, CardEffect::PLAY_DAMAGE, 1, false, 8 },

    { 9,  "H016",  "art_h016",
      "灯墙",     "LEDWall",   "LED壁",
      "护卫 1攻5耐铁壁",   "Guard 1/5 iron wall",  "ガード1/5の鉄壁",
      "灯墙防御！！",      "LEDWall barrier!",     "LED壁展開！！",
      CardKind::MAIN, CardSeries::CORE,  3, 1, 5, true,  false, 0, false, CardEffect::NONE, 0, false, 9 },

    { 10, "H024",  "art_h024",
      "新细条",   "StickC+",   "スティック",
      "3费均衡 3攻3耐",    "Balanced 3/3 unit",    "バランス型3/3",
      "新细条部署！",      "StickC+ ready!",       "スティック配備！",
      CardKind::MAIN, CardSeries::STICK, 3, 3, 3, false, false, 0, false, CardEffect::NONE, 0, false, 10 },

    { 11, "H025",  "art_h025",
      "热眼睛",   "Thermal",   "サーマル",
      "入场对敌方伤害 2",  "On play: deal 2 dmg",  "登場時：敵に2ダメ",
      "热眼睛狙击！",      "Thermal snipe!",       "サーマル狙撃！",
      CardKind::MAIN, CardSeries::STICK, 3, 2, 2, false, false, 0, false, CardEffect::PLAY_DAMAGE, 2, false, 11 },

    { 12, "H010",  "art_h010",
      "简配三",   "CoreS3",    "コアS3",
      "4费重击 4攻4耐",    "Heavy 4/4 bruiser",    "重装4/4アタッカー",
      "简配三压阵！",      "CoreS3 incoming!",     "コアS3投入！",
      CardKind::MAIN, CardSeries::CORE,  4, 4, 4, false, false, 0, false, CardEffect::NONE, 0, false, 12 },

    { 13, "H011",  "art_h011",
      "轻三",     "CoreLite",  "コアライト",
      "入场修复核心 3",    "On play: heal +3",     "登場時：コア+3回復",
      "轻三增援！",        "CoreLite support!",    "コアライト援護！",
      CardKind::MAIN, CardSeries::CORE,  4, 3, 5, false, false, 0, false, CardEffect::PLAY_HEAL, 3, false, 13 },

    { 14, "H032",  "xuan_niu",
      "旋钮台",   "M5Dial",    "ダイヤル",
      "入场抽牌 4攻4耐",   "On play: draw 1",      "登場時：1枚ドロー",
      "旋钮台超载！",      "M5Dial overdrive!",    "ダイヤル起動！",
      CardKind::MAIN, CardSeries::CORE,  4, 4, 4, false, false, 0, false, CardEffect::PLAY_DRAW, 1, false, 14 },

    { 15, "H033",  "qiao_jian",
      "敲键",     "Cardputr",  "カードP",
      "入场抽牌 5攻5耐",   "On play: draw 1",      "登場時：1枚ドロー",
      "敲键连击！！",      "Cardputer combo!",     "カードP連撃！！",
      CardKind::MAIN, CardSeries::CORE,  5, 5, 5, false, false, 0, false, CardEffect::PLAY_DRAW, 1, false, 15 },

    { 16, "H034",  "hou_ke",
      "厚壳工控", "StamPLC",   "工控PLC",
      "护卫 3攻6耐重盾",   "Guard 3/6 fortress",   "ガード3/6の重盾",
      "厚壳工控镇场！",    "StamPLC fortress!",    "工控PLC鉄壁！",
      CardKind::MAIN, CardSeries::STAMP, 5, 3, 6, true,  false, 0, false, CardEffect::NONE, 0, false, 16 },

    { 17, "H015",  "art_h015",
      "重装核心", "CoreP4X",   "コアP4X",
      "速攻 6攻5耐终结者", "Rush 6/5 finisher",    "速攻6/5フィニッシャー",
      "重装核心必杀！！",  "CoreP4X finisher!!",   "コアP4X必殺！！",
      CardKind::MAIN, CardSeries::CORE,  6, 6, 5, false, true,  0, false, CardEffect::NONE, 0, false, 17 },

    // --- TACTIC SPELLS (18..27) ---
    { 18, "T001",  "pulse_bolt",
      "脉冲干扰", "Bolt",      "パルス弾",
      "敌方单体伤害 3",    "Deal 3 to a foe",      "敵1体に3ダメージ",
      "脉冲干扰！！",      "Pulse Bolt!",          "パルス弾！！",
      CardKind::SPELL, CardSeries::TACTIC, 2, 0, 0, false, false, 0, false, CardEffect::DAMAGE, 3, false, 18 },

    { 19, "T002",  "arc_wave",
      "电磁风暴", "ArcWave",   "電磁嵐",
      "敌方全体伤害 2",    "Deal 2 to all foes",   "敵全体に2ダメージ",
      "电磁风暴！！",      "Arc Wave storm!",      "電磁嵐発動！！",
      CardKind::SPELL, CardSeries::TACTIC, 4, 0, 0, false, false, 0, false, CardEffect::DAMAGE_ALL, 2, false, 19 },

    { 20, "T003",  "emergency_stop",
      "紧急停机", "E-Stop",    "緊急停止",
      "敌方停机 并抽牌 1", "Freeze foe + draw 1",  "敵を凍結＋1枚ドロー",
      "紧急停机！！",      "Emergency Stop!",      "緊急停止！！",
      CardKind::SPELL, CardSeries::TACTIC, 2, 0, 0, false, false, 0, false, CardEffect::FREEZE, 1, true, 20 },

    { 21, "T004",  "factory_reset",
      "重启指令", "Reset",     "再起動",
      "敌方主控退回手牌",  "Bounce foe to hand",   "敵1体を手札に戻す",
      "重启指令！！",      "Factory Reset!",       "再起動コマンド！！",
      CardKind::SPELL, CardSeries::TACTIC, 3, 0, 0, false, false, 0, false, CardEffect::BOUNCE, 1, false, 21 },

    { 22, "T005",  "safe_shutdown",
      "安全关机", "Kill≥5",    "強制終了",
      "秒杀攻击 5 以上主控", "Destroy foe ATK ≥5", "攻撃5以上の敵を破壊",
      "安全关机！！",      "Safe Shutdown!",       "強制シャットダウン！",
      CardKind::SPELL, CardSeries::TACTIC, 3, 0, 0, false, false, 0, false, CardEffect::EXECUTE, 5, false, 22 },

    { 23, "T006",  "repair_protocol",
      "灾后恢复", "Repair",    "修復指令",
      "修复核心 5 并抽牌 1", "Heal core +5 & draw", "コア+5回復＋1ドロー",
      "灾后恢复！！",      "Repair Protocol!",     "修復プロトコル！！",
      CardKind::SPELL, CardSeries::TACTIC, 3, 0, 0, false, false, 0, false, CardEffect::HEAL_BASE, 5, true, 23 },

    { 24, "T007",  "overclock",
      "极限超频", "Overclk",   "超クロック",
      "己方本回合攻击 +3", "Ally +3 ATK this turn","味方1体このターン攻+3",
      "极限超频！！",      "Max Overclock!",       "オーバークロック！！",
      CardKind::SPELL, CardSeries::TACTIC, 1, 0, 0, false, false, 0, false, CardEffect::OVERCLOCK, 3, false, 24 },

    { 25, "T008",  "cache_read",
      "并行编译", "Compile",   "並列ビルド",
      "抽牌 2 张",         "Draw 2 cards",         "カードを2枚ドロー",
      "并行编译！",        "Parallel Compile!",    "並列ビルド完了！",
      CardKind::SPELL, CardSeries::TACTIC, 3, 0, 0, false, false, 0, false, CardEffect::DRAW_CARDS, 2, false, 25 },

    { 26, "T009",  "aiflow_say",
      "说人话",   "AiFlow",    "AIブースト",
      "本回合下一次打击+2","Next strike +2 ATK",   "次の攻撃が+2強化",
      "说人话强化！",      "AiFlow boosted!",      "AIブースト発動！",
      CardKind::SPELL, CardSeries::TACTIC, 1, 0, 0, false, false, 0, false, CardEffect::ARM_AIFLOW, 2, false, 26 },

    { 27, "T010",  "burner_seize",
      "夺舍",     "Seize",     "乗っ取り",
      "夺取一台敌方主控！","Steal an enemy unit!", "敵ユニットを奪う！",
      "夺舍！！归我了！",  "Unit seized!!",        "乗っ取り完了！！",
      CardKind::SPELL, CardSeries::TACTIC, 6, 0, 0, false, false, 0, false, CardEffect::SEIZE, 1, false, 27 },

    // --- ATTACHMENTS (28..30) ---
    { 28, "C001b", "art_c001b",
      "编码节",   "Encoder",   "エンコーダ",
      "宿主攻击 +1",       "Grant ally +1 ATK",    "味方に攻撃+1付与",
      "装配编码节！",      "Encoder mounted!",     "エンコーダ装着！",
      CardKind::ATTACHMENT, CardSeries::CHAIN, 1, 0, 0, false, false, 1, false, CardEffect::NONE, 0, false, 28 },

    { 29, "A006",  "art_a006",
      "小摇杆",   "JoyHat",    "ジョイHat",
      "宿主获得护卫",      "Grant ally Guard",     "味方にガード付与",
      "装配护卫摇杆！",    "Guard Hat mounted!",   "ガードHat装着！",
      CardKind::ATTACHMENT, CardSeries::CHAIN, 2, 0, 0, false, false, 0, true,  CardEffect::NONE, 0, false, 29 },

    { 30, "A012a", "art_a012a",
      "八舵帽",   "8Servo",    "8サーボ",
      "宿主攻击 +2",       "Grant ally +2 ATK",    "味方に攻撃+2付与",
      "八舵帽强装！！",    "8Servo power up!",     "8サーボ装着！！",
      CardKind::ATTACHMENT, CardSeries::CHAIN, 2, 0, 0, false, false, 2, false, CardEffect::NONE, 0, false, 30 },

    // --- SECOND-PLAYER TOKEN (31) ---
    { 31, "TOK0",  "bei_yong_dian_chi",
      "备用电池", "Battery",   "予備電池",
      "0费 本回合供电 +1", "0-cost: +1 energy",    "0コスト：エナジー+1",
      "备用电池充能！",    "Battery boost +1!",    "予備電池チャージ！",
      CardKind::SPELL, CardSeries::TACTIC, 0, 0, 0, false, false, 0, false, CardEffect::SUPPLY_BOOST, 1, false, 31 },
};

} // namespace

const CardDef& getCardDef(uint8_t id) {
    if (id >= kCardCount) return kCards[0];
    return kCards[id];
}

int findCardByRidOrTpl(const char* rid_or_tpl) {
    if (!rid_or_tpl || !rid_or_tpl[0]) return -1;
    for (int i = 0; i < kCardCount; ++i) {
        if (strcasecmp(kCards[i].rid, rid_or_tpl) == 0 ||
            strcasecmp(kCards[i].tpl_id, rid_or_tpl) == 0) {
            return i;
        }
    }
    return -1;
}

bool cardNeedsEnemyTarget(const CardDef& c) {
    if (c.kind == CardKind::MAIN) return c.effect == CardEffect::PLAY_DAMAGE;
    if (c.kind == CardKind::SPELL) {
        return c.effect == CardEffect::DAMAGE ||
               c.effect == CardEffect::FREEZE ||
               c.effect == CardEffect::BOUNCE ||
               c.effect == CardEffect::EXECUTE ||
               c.effect == CardEffect::SEIZE;
    }
    return false;
}

bool cardNeedsFriendlyTarget(const CardDef& c) {
    if (c.kind == CardKind::ATTACHMENT) return true;
    if (c.kind == CardKind::SPELL) return c.effect == CardEffect::OVERCLOCK;
    return false;
}
