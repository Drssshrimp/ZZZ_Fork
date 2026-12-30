// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Animation/AnimMontage.h"
#include "TimelineRuleTypes.generated.h"

// 规则引用计数的复合键：同一 (RuleID, Montage) 共享一个计数。
// RuleID 用 int32 存储（对应 ETimelineRuleID 的数值），Montage 区分不同动画来源。
USTRUCT()
struct ZZZ_FORK_API FRuleRefKey
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 RuleID = 0;

	UPROPERTY()
	TObjectPtr<UAnimMontage> Montage = nullptr;

	FRuleRefKey() = default;
	FRuleRefKey(int32 InRuleID, UAnimMontage* InMontage)
		: RuleID(InRuleID), Montage(InMontage)
	{}

	bool operator==(const FRuleRefKey& Other) const
	{
		return RuleID == Other.RuleID && Montage == Other.Montage;
	}
};

FORCEINLINE uint32 GetTypeHash(const FRuleRefKey& Key)
{
	return HashCombine(GetTypeHash(Key.RuleID), GetTypeHash(Key.Montage));
}

// 规则分类（用于数据表组织与调试显示）
UENUM(BlueprintType)
enum class ETimelineRuleCategory : uint8
{
	None             UMETA(DisplayName = "未分类"),
	CancelPermission UMETA(DisplayName = "取消权限"),
	ComboWindow      UMETA(DisplayName = "连段窗口"),
	HitWindow        UMETA(DisplayName = "命中窗口"),
};

/**
 * DT_TimelineRule 数据表行。
 * RuleID 必须与 ETimelineRuleID 枚举值一一对应；DisplayName/Description/Category 是元数据。
 */
USTRUCT(BlueprintType)
struct ZZZ_FORK_API FDT_TimelineRuleRow : public FTableRowBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TAE")
	int32 RuleID = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TAE")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TAE")
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TAE")
	ETimelineRuleCategory Category = ETimelineRuleCategory::None;
};
