// Fill out your copyright notice in the Description page of Project Settings.

#include "GA/GA_MeleeAttackBase.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Characters/CharacterBase.h"
#include "Characters/ZZZCharacterMovementComponent.h"
#include "TimelineRule/TimelineRuleManagerComponent.h"
#include "TimelineRule/TimelineRuleIDs.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "GameplayEffectTypes.h"
#include "Engine/Engine.h"

UGA_MeleeAttackBase::UGA_MeleeAttackBase()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	HitEventTag = FGameplayTag::RequestGameplayTag(FName("Event.Combat.Hit"));
}

bool UGA_MeleeAttackBase::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, OUT FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		UE_LOG(LogTemp, Warning, TEXT("[MeleeAttack] CanActivate 失败：Super 拒绝"));
		return false;
	}

	const ACharacterBase* Character = Cast<ACharacterBase>(ActorInfo->AvatarActor.Get());
	if (!Character)
	{
		return false;
	}

	// 找当前正在播的 montage
	UAnimMontage* ActiveMontage = nullptr;
	if (const USkeletalMeshComponent* Mesh = Character->GetMesh())
	{
		if (const UAnimInstance* AnimInstance = Mesh->GetAnimInstance())
		{
			ActiveMontage = AnimInstance->GetCurrentActiveMontage();
		}
	}

	// 空闲 → 放行
	if (ActiveMontage == nullptr)
	{
		return true;
	}

	// 正在播 montage → 只有处于 AllowedCancelRuleIDs 中任一窗口才放行（连段推进/重置）
	const UTimelineRuleManagerComponent* RuleMgr = Character->GetTimelineRuleManagerComponent();
	if (!RuleMgr)
	{
		return false;
	}

	for (const int32 RuleID : AllowedCancelRuleIDs)
	{
		if (RuleMgr->IsRuleActive(RuleID))
		{
			return true;
		}
	}

	return false;
}

void UGA_MeleeAttackBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!AttackMontage)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MeleeAttack] Activate 失败：AttackMontage 为空"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		UE_LOG(LogTemp, Warning, TEXT("[MeleeAttack] Activate 失败：CommitAbility 拒绝"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 攻击打断冲刺：退出 sprint 状态，攻击结束回 ABP 时保持 walk，而非残留 sprint 直接冲刺跑
	if (ACharacterBase* Character = Cast<ACharacterBase>(ActorInfo->AvatarActor.Get()))
	{
		if (UZZZCharacterMovementComponent* MoveComp = Cast<UZZZCharacterMovementComponent>(Character->GetCharacterMovement()))
		{
			MoveComp->StopSprint();
		}
	}

	// 先监听命中事件，再播 montage（避免命中窗口早于监听建立）
	UAbilityTask_WaitGameplayEvent* WaitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, HitEventTag, nullptr, false, true);
	WaitTask->EventReceived.AddDynamic(this, &UGA_MeleeAttackBase::OnMeleeHitEvent);
	WaitTask->ReadyForActivation();

	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, AttackMontage, 1.0f, NAME_None, true);
	MontageTask->OnCompleted.AddDynamic(this, &UGA_MeleeAttackBase::OnMontageCompleted);
	MontageTask->OnBlendOut.AddDynamic(this, &UGA_MeleeAttackBase::OnMontageBlendOut);
	MontageTask->OnInterrupted.AddDynamic(this, &UGA_MeleeAttackBase::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &UGA_MeleeAttackBase::OnMontageInterrupted);
	MontageTask->ReadyForActivation();

	UE_LOG(LogTemp, Warning, TEXT("[MeleeAttack] 播放 %s，监听命中事件 %s"), *AttackMontage->GetName(), *HitEventTag.ToString());
}

void UGA_MeleeAttackBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	UE_LOG(LogTemp, Warning, TEXT("[MeleeAttack] EndAbility bWasCancelled=%d"), bWasCancelled ? 1 : 0);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGA_MeleeAttackBase::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_MeleeAttackBase::OnMontageBlendOut()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_MeleeAttackBase::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UGA_MeleeAttackBase::OnMeleeHitEvent(FGameplayEventData Payload)
{
	HandleMeleeHit(Payload);
}

void UGA_MeleeAttackBase::HandleMeleeHit(const FGameplayEventData& Payload)
{
	const AActor* Target = Payload.Target;
	UE_LOG(LogTemp, Warning, TEXT("[MeleeAttack] 命中 %s"), *GetNameSafe(Target));

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red,
			FString::Printf(TEXT("Melee Hit -> %s"), *GetNameSafe(Target)));
	}

	// TODO：后续在这里查 DT_HitData + 构造 GE_Damage spec（SetByCaller 数值 + 元素 Tag）
}
