// Anjiao · AnjiaoCore service registry implementation (C1, ARC-TOPOLOGY D-7 infrastructure).
#include "Services/AnjiaoServiceRegistry.h"

FAnjiaoServiceRegistry& FAnjiaoServiceRegistry::Get()
{
	static FAnjiaoServiceRegistry Instance;
	return Instance;
}

void FAnjiaoServiceRegistry::ReportMissing(FName ApiId)
{
	// 缺值断言报号（L3 / ADR-S-0026 D-3）：不猜兜底值、不造 silent stub。
	// The implementation lands in its owning C-batch (04-BACKLOG 第二之二章 C2~C12)
	// at the single assembly root; until then this seam stays empty.
	ensureMsgf(false,
		TEXT("[Anjiao] API service '%s' is not registered. C1 ships an empty bind table; the implementation lands in its owning C-batch (04-BACKLOG C2~C12) at the single assembly root (ARC-TOPOLOGY D-7). No fallback value is guessed (L3)."),
		*ApiId.ToString());
}

void FAnjiaoServiceRegistry::BindObject(TMap<FName, FApiSlot>& Slots, FName ApiId, UObject* Implementation)
{
	check(IsInGameThread());
	if (!ensureMsgf(Implementation != nullptr,
		TEXT("[Anjiao] Bind '%s' got null — seams stay EMPTY, never bind null stubs (L3)."), *ApiId.ToString()))
	{
		return;
	}
	FApiSlot& Slot = Slots.FindOrAdd(ApiId);
	Slot.Object = Implementation;
	Slot.Shared.Reset();
}

void FAnjiaoServiceRegistry::BindShared(TMap<FName, FApiSlot>& Slots, FName ApiId, TSharedPtr<void> Implementation)
{
	check(IsInGameThread());
	if (!ensureMsgf(Implementation.IsValid(),
		TEXT("[Anjiao] Bind '%s' got empty shared service — seams stay EMPTY, never bind null stubs (L3)."), *ApiId.ToString()))
	{
		return;
	}
	FApiSlot& Slot = Slots.FindOrAdd(ApiId);
	Slot.Shared = Implementation;
	Slot.Object = nullptr;
}

void FAnjiaoServiceRegistry::BindProcessApi(FName ApiId, UObject* Implementation)
{
	BindObject(ProcessApis, ApiId, Implementation);
}

void FAnjiaoServiceRegistry::BindProcessApi(FName ApiId, TSharedPtr<void> Implementation)
{
	BindShared(ProcessApis, ApiId, Implementation);
}

void FAnjiaoServiceRegistry::BindWorldApi(FName ApiId, UObject* Implementation)
{
	BindObject(WorldApis, ApiId, Implementation);
}

void FAnjiaoServiceRegistry::BindWorldApi(FName ApiId, TSharedPtr<void> Implementation)
{
	BindShared(WorldApis, ApiId, Implementation);
}

void FAnjiaoServiceRegistry::UnbindAllProcess()
{
	check(IsInGameThread());
	ProcessApis.Empty();
}

void FAnjiaoServiceRegistry::UnbindAllWorld()
{
	check(IsInGameThread());
	WorldApis.Empty();
}

bool FAnjiaoServiceRegistry::IsProcessApiBound(FName ApiId) const
{
	const FApiSlot* Slot = ProcessApis.Find(ApiId);
	return Slot && (Slot->Object.IsValid() || Slot->Shared.IsValid());
}

bool FAnjiaoServiceRegistry::IsWorldApiBound(FName ApiId) const
{
	const FApiSlot* Slot = WorldApis.Find(ApiId);
	return Slot && (Slot->Object.IsValid() || Slot->Shared.IsValid());
}