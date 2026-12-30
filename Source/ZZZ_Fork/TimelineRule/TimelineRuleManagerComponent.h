// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "TimelineRuleTypes.h"
#include "TimelineRuleManagerComponent.generated.h"

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class ZZZ_FORK_API UTimelineRuleManagerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTimelineRuleManagerComponent();

	// 新增一条活跃规则（ANS NotifyBegin 调用），按 (RuleID, Montage) 计数累加
	void AddRule(int32 RuleID, UAnimMontage* Montage);

	// 减少某 Montage 下指定 RuleID 的计数，归零才真正移除（ANS NotifyEnd 调用）
	UFUNCTION(BlueprintCallable, Category = "TAE|RuleManager")
	void RemoveRuleByMontageAndId(int32 RuleID, UAnimMontage* Montage);

	// 核心查询接口：查询某条规则当前是否激活，GA/Hitbox 高频调用
	UFUNCTION(BlueprintCallable, Category = "TAE|RuleManager")
	bool IsRuleActive(int32 RuleId) const;

	// 防残留：Montage 结束/被打断时，清空这个 Montage 产生的全部规则
	UFUNCTION(BlueprintCallable, Category = "TAE|RuleManager")
	void ClearRulesForMontage(UAnimMontage* Montage);

	// 调试：根据 RuleID 去 DT 拿规则描述，返回行指针；可为 nullptr
	FDT_TimelineRuleRow* GetRuleMeta(int32 RuleID) const;

protected:
	virtual void BeginPlay() override;

private:
	// 以 (RuleID, Montage) 为键的引用计数表，计数 > 0 表示该规则在该 Montage 下仍激活
	UPROPERTY()
	TMap<FRuleRefKey, int32> RuleRefCount;

	// 编辑器绑定静态字典数据表（仅调试、日志，运行战斗逻辑不读取）
	UPROPERTY(EditDefaultsOnly, Category = "TAE|Debug")
	UDataTable* TimelineRuleTable = nullptr;
};
