// Anjiao · UAnjiaoHealthBarWidget — [玩测脚手架] 假人头顶血条（UMG 原生）。
// 只读转抄可伤组件 HP/MaxHp（零自算、零 RUN-* 写）；布局玩测占位，正式 UI 归 ⛔OPEN-0249。
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AnjiaoHealthBarWidget.generated.h"

class IAnjiaoDamageableApi;
class UProgressBar;
class UTextBlock;

UCLASS()
class ANJIAOGAME_API UAnjiaoHealthBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 注入 HP 只读源（假人可伤组件；Core 接口，B-1）。 */
	void SetSource(IAnjiaoDamageableApi* InSource);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	IAnjiaoDamageableApi* Source = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> Bar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;
};