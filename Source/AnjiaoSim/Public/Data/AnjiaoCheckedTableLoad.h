// Anjiao · 启动期受检表加载（C2 首建、C3 提取为共享头——「二十一张表，无第二套加载路径」
// 做成字面事实：七类业务表 + 资产绑定（C2）与十三张技术配置表（C3+ 各 owning 批次）
// 全部经本模板加载，同一套断言纪律，运行期零写表路径（GWT-DATA-02）。
// 断言链（SEQ-BOOT B2/B3/B4，ADR-S-0012 D-1）：
//   缺表即断言（不空表继续）→ RowStruct 同一性 → 字段集断言（无幽灵列/漏派生）
//   → 行 ID 非空/唯一/键值一致 → 值拷贝进调用方容器（表对象不出函数栈）。
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "UObject/UnrealType.h"

namespace AnjiaoCheckedTableLoad
{
	/** 字段清单 → FName 集（manifest 逐一照 63/62/64 各节，只含字段名不含任何值，L1）。 */
	inline TArray<FName> FieldSet(std::initializer_list<const TCHAR*> Names)
	{
		TArray<FName> Out;
		Out.Reserve(static_cast<int32>(Names.size()));
		for (const TCHAR* N : Names)
		{
			Out.Add(FName(N));
		}
		return Out;
	}

	/**
	 * 单表加载 + 三条断言（SEQ-BOOT B2/B3/B4）。
	 * IdField = 行首列成员指针（业务表 RowId / 绑定表 AssetId / 技术表 RowId）。
	 * ContextTag = 断言报号用的批次/判据标签（如 "Anjiao SEQ-BOOT B4 (C2 content pipeline)"）。
	 */
	template<typename RowType>
	void LoadTableChecked(const TCHAR* TablePath, UScriptStruct* ExpectedStruct,
		const TArray<FName>& ExpectedFields, FName RowType::*IdField,
		TMap<FName, RowType>& OutMap, const TCHAR* ContextTag)
	{
		// B2：缺表即断言（ADR-S-0012 D-1：无"空表继续"分支）。
		UDataTable* Table = LoadObject<UDataTable>(nullptr, TablePath);
		checkf(Table != nullptr,
			TEXT("[Anjiao] SEQ-BOOT B2: content table missing: %s — assert, no fallback. ")
			TEXT("Table assets are shape carriers; row values belong to content-import batch (⛔OPEN-0008)."),
			TablePath);

		// RowStruct 同一性（D-1 派生方向：表必须挂本层映射出的结构）。
		checkf(Table->GetRowStruct() == ExpectedStruct,
			TEXT("[Anjiao] SEQ-BOOT B3: table %s row struct mismatch (expected %s)."),
			TablePath, *ExpectedStruct->GetName());

		// B3：字段集 = 映射结果（多一个 = 幽灵列，少一个 = 漏派生；GWT-DATA-03，不回落默认值）。
		TSet<FName> ActualFields;
		for (TFieldIterator<FProperty> It(ExpectedStruct); It; ++It)
		{
			ActualFields.Add(It->GetFName());
		}
		TArray<FString> Missing, Ghost;
		for (const FName& F : ExpectedFields)
		{
			if (!ActualFields.Contains(F))
			{
				Missing.Add(F.ToString());
			}
		}
		for (const FName& F : ActualFields)
		{
			if (!ExpectedFields.Contains(F))
			{
				Ghost.Add(F.ToString());
			}
		}
		checkf(Missing.Num() == 0 && Ghost.Num() == 0,
			TEXT("[Anjiao] SEQ-BOOT B3: field-set mismatch on %s — missing(漏派生)=[%s] ghost(幽灵列)=[%s] ")
			TEXT("(mapping authority = 63-table-mapping §2 / 64-asset-binding §2 / 62-structs §2.7)."),
			TablePath, *FString::Join(Missing, TEXT(",")), *FString::Join(Ghost, TEXT(",")));

		// B4：行 ID 非空、唯一、键值一致（需求层 R3：改名不复用由导入侧保证，此处只验形状）。
		Table->ForeachRow<RowType>(ContextTag,
			[&](FName RowName, const RowType& Row)
			{
				checkf(!RowName.IsNone(),
					TEXT("[Anjiao] SEQ-BOOT B4: empty row name in %s."), TablePath);
				checkf(Row.*IdField == RowName,
					TEXT("[Anjiao] SEQ-BOOT B4: row key '%s' != first-column id '%s' in %s."),
					*RowName.ToString(), *(Row.*IdField).ToString(), TablePath);
				checkf(!OutMap.Contains(RowName),
					TEXT("[Anjiao] SEQ-BOOT B4: duplicate row id '%s' in %s."),
					*RowName.ToString(), TablePath);
				OutMap.Add(RowName, Row); // 值拷贝（ADR-S-0012 D-2）；表对象不出本函数。
			});
	}
}