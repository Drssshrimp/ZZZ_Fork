// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayTagContainer.h"
#include "GA_MeleeAttackBase.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;

/**
 * 近战攻击 GA 基类（最小版）。
 * 职责：Commit + 播放 montage + WaitGameplayEvent 监听命中事件。
 * 命中后只打印；数值/GE/查表结算暂缓。
 */
UCLASS()
class ZZZ_FORK_API UGA_MeleeAttackBase : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_MeleeAttackBase();

protected:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageBlendOut();

	UFUNCTION()
	void OnMontageInterrupted();

	// WaitGameplayEvent 收到命中事件后回调
	UFUNCTION()
	void OnMeleeHitEvent(FGameplayEventData Payload);

	// 命中结算入口（最小版只打印；后续查表 + 构造 GE 在这里做）
	void HandleMeleeHit(const FGameplayEventData& Payload);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Melee", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimMontage> AttackMontage;

	// 必须与 ANS/组件里 FHitScanWindowConfig.HitEventTag 一致
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Melee", meta = (Categories = "Event", AllowPrivateAccess = "true"))
	FGameplayTag HitEventTag;

	// 允许在「处于这些规则窗口」时打断当前 montage 重新激活；为空则仅空闲可激活（连段子类填 {1,2}）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Melee", meta = (AllowPrivateAccess = "true"))
	TArray<int32> AllowedCancelRuleIDs;

private:
	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;
};
