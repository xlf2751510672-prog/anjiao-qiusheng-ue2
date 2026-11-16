# Anjiao · 内容导入批（第五十八批）· DT_ClassCfg 行值导入（编辑器内执行，经 mcp_call.py）。
# 值来源（逐行 SourceRef 标注，需求库 10-CORE/15-class + 13-combat）：
#   战士 d10 固定 6 / 等级上限 12 ← 15-class §5.1/5.2 [已定]
#   XP 曲线 12 级 ← §5.3 本作累计经验值 [初值]（0/300/900/2200/4200/7000/10500/15000/20500/27000/35000/45000）
#   XP 来源 ← §5.3 [初值]：击杀按危险度 Ⅰ10/Ⅱ25/Ⅲ60/Ⅳ150/Ⅴ400（拆五档行 [技术值]，危险度→行映射归装配批）；
#     采集1/首次制作10/首次建成15/房间首清20/层首通100/新群系30；阵营任务冻结零行（ADR-0030 D-8）
#   战士能力 ← §5.4 [已定]：回气Lv1/动作如潮Lv2/额外攻击Lv5 −30%(700)/战斗直觉Lv7 AC+2(窗口⛔OPEN-0018)/不屈Lv9/额外攻击强化Lv11 −50%(500)
#   风格三选一 ← §5.4：防御AC+1(AC_OTHER)/攻击骰+1(HIT)/双武器副手不扣调整值(OFFHAND)
#   子职 ← §5.4：首发勇士（暴击19–20归CRIT行接缝）；守卫/战地医师占位；具体分档[待定]只留列
#   武器专精八档 ← 13-combat §2.3.10 [已定]（OPEN-0236 ✅ ADR-0028 第14条）
#   熟练 16 技能 ← 需/12-character §3.1.2d 第4步 [初值]（战士选2；熟练加值四阶+1~+4@1/5/9/12 归 API-CHT-002）
# 枚举序数：CasterKind NONE=0；RestKind SHORT=0/LONG=1；StackKind ADDITIVE=0/RATIO=1。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/import/c13_class_import.py
import unreal
import json

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Data/DT_ClassCfg"

def row(rid, srcref, **kw):
    r = {"Id": rid, "HpFixedPerLevel": 0, "CasterKind": 0, "CastingAbility": 0, "bHasCastingAbility": False,
         "MaxRing": 0, "bSubclassGrantsCasting": False, "LevelCap": 0, "XpThreshold": 0, "XpGrant": 0,
         "bOnce": False, "UnlockLevel": 0, "UsesCap": 0, "ResetOn": 1, "ContributionPool": "",
         "ContributionValue": 0, "ContributionKind": 0, "ClassRowId": "", "ParentClassRowId": "",
         "SubclassTierLevel": 0, "FeatureRowIds": [], "ProficiencyOptions": [], "MasteryDiceStep": 0,
         "SourceRef": srcref}
    r.update(kw)
    return r

rows = [
    row("CLS-CLASS-FIGHTER", "需/15-class §5.1 战士 d10 固定值6 [已定]", HpFixedPerLevel=6, CasterKind=0, bHasCastingAbility=False, MaxRing=0),
    row("CLS-CLASS-CAP-FIGHTER", "需/15-class §5.2 等级上限12（INT-LEVEL-CAP）[已定]", LevelCap=12),
]

# XP 曲线（§5.3 本作累计经验值 [初值]）
XP = [0, 300, 900, 2200, 4200, 7000, 10500, 15000, 20500, 27000, 35000, 45000]
for lv, threshold in enumerate(XP, start=1):
    rows.append(row(f"CLS-XP-{lv:02d}", f"需/15-class §5.3 本作累计经验值 Lv{lv} [初值]", XpThreshold=threshold))

# XP 来源（击杀拆五档行 [技术值]；危险度→行映射归装配批，报告项）
KILL_XP = {"I": 10, "II": 25, "III": 60, "IV": 150, "V": 400}
for danger, xp in KILL_XP.items():
    rows.append(row(f"CLS-XP-SRC-KILL-{danger}", f"需/15-class §5.3 击杀危险度{danger}={xp}XP [初值]（23-ecology §1.3.1）", XpGrant=xp, bOnce=False))
rows.append(row("CLS-XP-SRC-GATHER", "需/15-class §5.3 采集节点每次1XP（稀有矿点5XP归节点行接缝）[初值]", XpGrant=1, bOnce=False))
rows.append(row("CLS-XP-SRC-CRAFT-FIRST", "需/15-class §5.3 首次制作新配方10XP [初值]", XpGrant=10, bOnce=True))
rows.append(row("CLS-XP-SRC-BUILD-FIRST", "需/15-class §5.3 首次建成新设施15XP [初值]", XpGrant=15, bOnce=True))
rows.append(row("CLS-XP-SRC-DUNGEON-ROOM-FIRST", "需/15-class §5.3 首次清理地牢房间20XP [初值]", XpGrant=20, bOnce=True))
rows.append(row("CLS-XP-SRC-DUNGEON-LAYER-FIRST", "需/15-class §5.3 地牢层首通100XP [初值]", XpGrant=100, bOnce=True))
rows.append(row("CLS-XP-SRC-BIOME-FIRST", "需/15-class §5.3 抵达新群系30XP一次性 [初值]", XpGrant=30, bOnce=True))

# 战士能力（§5.4 [已定]；ResetOn LONG=1）
rows.append(row("CLS-FEATURE-SECOND-WIND", "需/15-class §5.4 Lv1回气：1d10+等级HP，每次长休1次 [已定]", UnlockLevel=1, UsesCap=1, ResetOn=1))
rows.append(row("CLS-FEATURE-ACTION-SURGE", "需/15-class §5.4 Lv2动作如潮：额外1次攻击，每次长休1次 [已定]", UnlockLevel=2, UsesCap=1, ResetOn=1))
rows.append(row("CLS-FEATURE-EXTRA-ATTACK", "需/15-class §5.4 Lv5额外攻击：间隔−30%（13-combat §2.3.4）[已定]", UnlockLevel=5, UsesCap=0, ContributionPool="ATTACK_INTERVAL", ContributionValue=700, ContributionKind=1))
rows.append(row("CLS-FEATURE-COMBAT-INTUITION", "需/15-class §5.4 Lv7战斗直觉：被偷袭AC+2（窗口起点⛔OPEN-0018）[已定]", UnlockLevel=7, UsesCap=0, ContributionPool="AC_OTHER", ContributionValue=2, ContributionKind=0))
rows.append(row("CLS-FEATURE-INDOMITABLE", "需/15-class §5.4 Lv9不屈：豁免失败重掷，每次长休1次 [已定]", UnlockLevel=9, UsesCap=1, ResetOn=1))
rows.append(row("CLS-FEATURE-EXTRA-ATTACK-IMPROVED", "需/15-class §5.4 Lv11额外攻击强化：−50%替换−30%（不叠加）[已定]", UnlockLevel=11, UsesCap=0, ContributionPool="ATTACK_INTERVAL", ContributionValue=500, ContributionKind=1))

# 风格三选一（§5.4；池名 [技术值] 同 C8 夹具口径）
rows.append(row("CLS-STYLE-DEFENSE", "需/15-class §5.4 防御风格 AC+1 [已定]", ContributionPool="AC_OTHER", ContributionValue=1, ContributionKind=0, ClassRowId="CLS-CLASS-FIGHTER"))
rows.append(row("CLS-STYLE-ATTACK", "需/15-class §5.4 攻击风格 攻击骰+1 [已定]", ContributionPool="HIT", ContributionValue=1, ContributionKind=0, ClassRowId="CLS-CLASS-FIGHTER"))
rows.append(row("CLS-STYLE-DUAL-WIELD", "需/15-class §5.4 双武器风格 副手攻击不扣调整值 [已定]", ContributionPool="OFFHAND", ContributionValue=1, ContributionKind=0, ClassRowId="CLS-CLASS-FIGHTER"))

# 子职（首发勇士；分档[待定]只留列）
rows.append(row("CLS-SUBCLASS-CHAMPION", "需/15-class §5.4 勇士：暴击19–20（CRIT行接缝）/Lv6额外暴击骰/Lv10暴击18–20 [已定]", ParentClassRowId="CLS-CLASS-FIGHTER"))
rows.append(row("CLS-SUBCLASS-GUARDIAN", "需/15-class §5.4 守卫：AC+1格挡（占位，首发不实装）", ParentClassRowId="CLS-CLASS-FIGHTER"))
rows.append(row("CLS-SUBCLASS-FIELD-MEDIC", "需/15-class §5.4 战地医师：回气治疗+解流血（占位，首发不实装）", ParentClassRowId="CLS-CLASS-FIGHTER"))

# 武器专精八档（13-combat §2.3.10 [已定]；0基 0..7）
DICE_LADDER = ["1d4", "1d6", "1d8", "1d10", "1d12", "2d6", "2d8", "3d6"]
for step, dice in enumerate(DICE_LADDER):
    rows.append(row(f"CLS-MASTERY-{step}", f"需/13-combat §2.3.10 骰梯第{step}档 {dice}（OPEN-0236 ✅）[已定]", MasteryDiceStep=step))

# 熟练 16 技能（需/12-character §3.1.2d 第4步 [初值]；战士选2，可选集=全16）
PROFS = ["ATHLETICS", "ACROBATICS", "SLEIGHT-OF-HAND", "STEALTH", "ARCANA", "HISTORY", "INVESTIGATION",
         "NATURE", "RELIGION", "ANIMAL-HANDLING", "INSIGHT", "MEDICINE", "PERCEPTION", "SURVIVAL",
         "DECEPTION", "INTIMIDATION", "PERFORMANCE", "PERSUASION"]
PROF_IDS = [f"CLS-PROF-{p}" for p in PROFS]
for pid in PROF_IDS:
    rows.append(row(pid, "需/12-character §3.1.2d 第4步 战士技能熟练选2 [初值]", ProficiencyOptions=[]))

if unreal.EditorAssetLibrary.does_asset_exist(path):
    dt = unreal.EditorAssetLibrary.load_asset(path)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", unreal.AnjiaoClsCfgRow.static_struct())
    dt = asset_tools.create_asset(asset_name="DT_ClassCfg", package_path="/Game/Data",
                                  asset_class=unreal.DataTable, factory=factory)

if dt is not None:
    json_rows = []
    for r in rows:
        entry = {"Name": r["Id"]}
        entry.update(r)
        json_rows.append(entry)
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(json_rows, ensure_ascii=False))
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"[C13] DT_ClassCfg filled {len(rows)} rows (class/cap + 12 xp + 12 xp-src + 6 features + 3 styles + 3 subclasses + 8 mastery + 18 prof).")
else:
    unreal.log_error("[C13] failed to create/load DT_ClassCfg.")
