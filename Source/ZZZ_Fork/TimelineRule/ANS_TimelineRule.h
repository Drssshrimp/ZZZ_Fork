// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Engine/DataTable.h"
#include "TimelineRuleIDs.h"
#include "ANS_TimelineRule.generated.h"

/**
 * 通用 TimelineRule 时间轴规则载体。
 * 只做时序上报，不写业务逻辑：
 *   NotifyBegin -> 向 TimelineRuleManager 上报 AddRule(RuleID, Montage)
 *   NotifyEnd   -> 上报 RemoveRuleByMontageAndId(RuleID, Montage)
 */
UCLASS()
class ZZZ_FORK_API UANS_TimelineRule : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	// 规则 ID，对应 ETimelineRuleID 枚举
	UPROPERTY(EditAnywhere, Category = "TAE")
	ETimelineRuleID RuleID = ETimelineRuleID::None;

	// 规则字典数据表（仅用于编辑器显示名称，运行时上报不读它）
	UPROPERTY(EditAnywhere, Category = "TAE|Debug")
	UDataTable* RuleTable = nullptr;

	// 通知轨道上的显示名，方便在 Montage 编辑器里区分各条规则
	virtual FString GetNotifyName_Implementation() const override;

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
