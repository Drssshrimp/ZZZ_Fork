// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GA/GA_MeleeAttackBase.h"
#include "TimelineRule/TimelineRuleIDs.h"
#include "GA_MeleeComboBase.generated.h"

/**
 * 近战连段 GA 基类。
 *
 * 单 GA + InstancedPerExecution：每次攻击输入新建实例，绕开 InstancedPerActor
 * 的「已激活即拒绝重激活」拦截。
 *
 * 连段位置不靠外部计数器，而是从「当前正在播的 montage」反查 ComboMontages 下标：
 *   Attack_ComboContinue(1) 激活 → 下标 +1（封顶最后一段）
 *   Attack_ComboReset(2) 激活 / 找不到匹配 → 回第 1 段
 *
 * 闪避/移动取消不在这里处理，由 GA_DodgeBase(规则3) 与 CharacterBase Tick(规则4) 统一负责。
 */
UCLASS(Blueprintable)
class ZZZ_FORK_API UGA_MeleeComboBase : public UGA_MeleeAttackBase
{
	GENERATED_BODY()

public:
	UGA_MeleeComboBase();

protected:
	// 连段 montage 槽，按下标顺序构成 combo（子类/蓝图填不同数量）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (AllowPrivateAccess = "true"))
	TArray<TObjectPtr<UAnimMontage>> ComboMontages;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:
	// 在 ComboMontages 里定位正在播的 montage，找不到返回 INDEX_NONE
	int32 FindCurrentComboIndex(const FGameplayAbilityActorInfo* ActorInfo) const;

	// 规则 ID（与 montage 里 ANS_TimelineRule 的 ID 一一对应）
	static constexpr int32 ContinueRuleID = static_cast<int32>(ETimelineRuleID::Attack_ComboContinue);
	static constexpr int32 ResetRuleID = static_cast<int32>(ETimelineRuleID::Attack_ComboReset);
};
