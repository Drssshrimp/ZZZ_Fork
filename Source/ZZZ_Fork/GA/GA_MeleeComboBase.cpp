// Fill out your copyright notice in the Description page of Project Settings.

#include "GA/GA_MeleeComboBase.h"
#include "Characters/CharacterBase.h"
#include "TimelineRule/TimelineRuleManagerComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"

UGA_MeleeComboBase::UGA_MeleeComboBase()
{
	// 每次攻击输入新建实例，绕开 InstancedPerActor 的重激活拦截
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerExecution;

	// 允许在「继续窗口(Rule1)」或「重置窗口(Rule2)」内打断当前 montage 重新激活
	AllowedCancelRuleIDs = { ContinueRuleID, ResetRuleID };
}

void UGA_MeleeComboBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (ComboMontages.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Combo] Activate 失败：ComboMontages 为空"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const int32 CurrentIndex = FindCurrentComboIndex(ActorInfo);
	int32 NextIndex = 0;

	if (CurrentIndex != INDEX_NONE)
	{
		const ACharacterBase* Character = Cast<ACharacterBase>(ActorInfo->AvatarActor.Get());
		const UTimelineRuleManagerComponent* RuleMgr = Character ? Character->GetTimelineRuleManagerComponent() : nullptr;
		const bool bContinueActive = RuleMgr && RuleMgr->IsRuleActive(ContinueRuleID);
		const bool bHasNext = CurrentIndex + 1 < ComboMontages.Num();

		if (bContinueActive && bHasNext)
		{
			// Rule1 激活且存在下一刀 → 切入下一刀
			NextIndex = CurrentIndex + 1;
		}
		// 否则（Rule2 重置 / 无匹配 / 最后一刀）→ 回第 1 刀，NextIndex 保持 0
	}

	AttackMontage = ComboMontages[NextIndex];
	UE_LOG(LogTemp, Warning, TEXT("[Combo] 本刀：CurrentIndex=%d -> NextIndex=%d -> %s"), CurrentIndex, NextIndex, *AttackMontage->GetName());

	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

int32 UGA_MeleeComboBase::FindCurrentComboIndex(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const ACharacterBase* Character = Cast<ACharacterBase>(ActorInfo->AvatarActor.Get());
	if (!Character)
	{
		return INDEX_NONE;
	}

	const USkeletalMeshComponent* Mesh = Character->GetMesh();
	if (!Mesh)
	{
		return INDEX_NONE;
	}

	const UAnimInstance* AnimInstance = Mesh->GetAnimInstance();
	if (!AnimInstance)
	{
		return INDEX_NONE;
	}

	UAnimMontage* ActiveMontage = AnimInstance->GetCurrentActiveMontage();
	if (!ActiveMontage)
	{
		return INDEX_NONE;
	}

	for (int32 i = 0; i < ComboMontages.Num(); ++i)
	{
		if (ComboMontages[i] == ActiveMontage)
		{
			return i;
		}
	}

	return INDEX_NONE;
}
