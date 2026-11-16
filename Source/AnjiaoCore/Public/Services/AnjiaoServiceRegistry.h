// Anjiao · AnjiaoCore service registry (C1, ARC-TOPOLOGY D-7 infrastructure).
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UObject/WeakObjectPtr.h"

/**
 * FAnjiaoServiceRegistry — process-wide API service locator (ARC-TOPOLOGY D-7 "装配根唯一").
 *
 * Boundary discipline (mechanically enforced by Scripts/topo_check.py):
 *  - Bind call sites (the ANJIAO_BIND_API_* macros below) exist ONLY in
 *    AnjiaoGame/Private/AnjiaoAssemblyRoot.cpp — the single assembly root.
 *  - This class is infrastructure: no business rules, no gameplay values (B-4).
 *  - Implementations live in AnjiaoSim (B-1) and are OWNED by their host Subsystems
 *    (ARC-OWNERSHIP D-1). The registry only observes them:
 *      UObject implementation -> TWeakObjectPtr (GC rule D-3: observing = weak ref)
 *      non-UObject service    -> TSharedPtr<void> (e.g. the dice service UAnjiaoDiceService
 *                                is non-UObject per ARC-RNG; its host holds the TSharedRef)
 *
 * Missing-value discipline (L3 / ADR-S-0026 D-3): Resolve on an unbound API asserts and
 * REPORTS the API id — no guessed fallback, no silent stub. C1 ships an EMPTY bind table;
 * each owning batch (C2~C12, 04-BACKLOG 第二之二章) adds its binds at the single root.
 *
 * Thread affinity: game thread only (ARC-RNG single-point discipline); no locks.
 */

// The only greppable assignment tokens for API implementation pointers (D-7 criterion).
// Call sites: AnjiaoGame/Private/AnjiaoAssemblyRoot.cpp ONLY. Overloads accept either
// UObject* (weak-observed) or TSharedPtr<void> (non-UObject service; a TSharedRef<T>
// upcasts implicitly. TSharedRef<void> itself is forbidden by UE SharedPointer).
#define ANJIAO_BIND_API_PROCESS(ApiId, Impl) FAnjiaoServiceRegistry::Get().BindProcessApi(ApiId, Impl)
#define ANJIAO_BIND_API_WORLD(ApiId, Impl)   FAnjiaoServiceRegistry::Get().BindWorldApi(ApiId, Impl)

class ANJIAOCORE_API FAnjiaoServiceRegistry
{
public:
	static FAnjiaoServiceRegistry& Get();

	// ---- Bind entry points (assembly root only, D-7) ----
	// Process scope: GameInstance-level hosts (ARC-OWNERSHIP D-2 whitelist:
	// clock / save session / content+asset-binding snapshots).
	void BindProcessApi(FName ApiId, UObject* Implementation);
	void BindProcessApi(FName ApiId, TSharedPtr<void> Implementation);
	// World scope: World-level Subsystem hosts (dice / combat / items / facilities / ...).
	void BindWorldApi(FName ApiId, UObject* Implementation);
	void BindWorldApi(FName ApiId, TSharedPtr<void> Implementation);

	void UnbindAllProcess();
	void UnbindAllWorld();

	// ---- Resolve (any module, read-only) ----
	// UObject interface resolution. Missing => assert reports ApiId, returns nullptr.
	template<class T> T* ResolveProcessApi(FName ApiId) const { return ResolveObject<T>(ProcessApis, ApiId); }
	template<class T> T* ResolveWorldApi(FName ApiId) const { return ResolveObject<T>(WorldApis, ApiId); }
	// Non-UObject service resolution. Missing => assert reports ApiId, returns empty.
	template<class T> TSharedPtr<T> ResolveProcessApiShared(FName ApiId) const { return ResolveShared<T>(ProcessApis, ApiId); }
	template<class T> TSharedPtr<T> ResolveWorldApiShared(FName ApiId) const { return ResolveShared<T>(WorldApis, ApiId); }

	bool IsProcessApiBound(FName ApiId) const;
	bool IsWorldApiBound(FName ApiId) const;

private:
	struct FApiSlot
	{
		TWeakObjectPtr<UObject> Object; // UObject implementation (weak: host Subsystem owns it)
		TSharedPtr<void> Shared;        // non-UObject implementation (host holds the TSharedRef)
	};

	template<class T>
	T* ResolveObject(const TMap<FName, FApiSlot>& Slots, FName ApiId) const
	{
		const FApiSlot* Slot = Slots.Find(ApiId);
		UObject* Obj = Slot ? Slot->Object.Get() : nullptr;
		if (!Obj)
		{
			ReportMissing(ApiId);
			return nullptr;
		}
		T* Typed = Cast<T>(Obj);
		ensureMsgf(Typed != nullptr,
			TEXT("[Anjiao] API '%s': bound object does not implement the requested interface — assembly error (D-7)."),
			*ApiId.ToString());
		return Typed;
	}

	template<class T>
	TSharedPtr<T> ResolveShared(const TMap<FName, FApiSlot>& Slots, FName ApiId) const
	{
		const FApiSlot* Slot = Slots.Find(ApiId);
		if (!Slot || !Slot->Shared.IsValid())
		{
			ReportMissing(ApiId);
			return nullptr;
		}
		return StaticCastSharedPtr<T>(Slot->Shared);
	}

	static void ReportMissing(FName ApiId);
	static void BindObject(TMap<FName, FApiSlot>& Slots, FName ApiId, UObject* Implementation);
	static void BindShared(TMap<FName, FApiSlot>& Slots, FName ApiId, TSharedPtr<void> Implementation);

	TMap<FName, FApiSlot> ProcessApis;
	TMap<FName, FApiSlot> WorldApis;
};