// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GA_DodgeBase.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;

USTRUCT(BlueprintType)
struct FDodgeMontageSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	TObjectPtr<UAnimMontage> ForwardDodge = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	TObjectPtr<UAnimMontage> BackDodge = nullptr;
};

/**
 * 闪避能力基类。
 * 前闪：rootmotion 距离由动画决定，方向由 MotionWarping 掰到输入方向。
 * 后闪：纯 rootmotion，无 warp。
 * 无敌帧/极限闪避的判定不在本类，由受击侧消费 TimelineRule。
 */
UCLASS()
class ZZZ_FORK_API UGA_DodgeBase : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_DodgeBase();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageBlendOut();

	UFUNCTION()
	void OnMontageInterrupted();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge", meta = (AllowPrivateAccess = "true"))
	FDodgeMontageSet DodgeMontages;

	// 与 Montage 里 AnimNotifyState_MotionWarping 的 WarpTargetName 对应
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge", meta = (AllowPrivateAccess = "true"))
	FName WarpTargetName = FName("DodgeWarp");

private:
	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;
};
