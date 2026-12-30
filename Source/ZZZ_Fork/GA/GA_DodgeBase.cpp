// Fill out your copyright notice in the Description page of Project Settings.

#include "GA/GA_DodgeBase.h"
#include "GA/AbilityTask_DodgeSteer.h"
#include "Characters/CharacterBase.h"
#include "Components/DodgeChargeComponent.h"
#include "TimelineRule/TimelineRuleManagerComponent.h"
#include "TimelineRule/TimelineRuleIDs.h"
#include "MotionWarpingComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"

UGA_DodgeBase::UGA_DodgeBase()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

bool UGA_DodgeBase::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, OUT FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Dodge] CanActivate 失败：Super 拒绝（未拥有/被 Block/Cooldown）"));
		return false;
	}

	const ACharacterBase* Character = Cast<ACharacterBase>(ActorInfo->AvatarActor.Get());
	if (!Character)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Dodge] CanActivate 失败：AvatarActor 不是 ACharacterBase"));
		return false;
	}

	// 充能够不够
	const UDodgeChargeComponent* Charge = Character->GetDodgeChargeComponent();
	if (!Charge)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Dodge] CanActivate 失败：没有 DodgeChargeComponent"));
		return false;
	}
	if (!Charge->CanDodge())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Dodge] CanActivate 失败：充能不足 (当前 %d / %d)"), Charge->GetDodgeCharges(), Charge->GetMaxDodgeCharges());
		return false;
	}

	// 空闲 或 处于「允许被闪避取消」窗口
	UAnimMontage* ActiveMontage = nullptr;
	if (const USkeletalMeshComponent* Mesh = Character->GetMesh())
	{
		if (const UAnimInstance* AnimInstance = Mesh->GetAnimInstance())
		{
			ActiveMontage = AnimInstance->GetCurrentActiveMontage();
		}
	}

	if (ActiveMontage != nullptr)
	{
		const UTimelineRuleManagerComponent* RuleMgr = Character->GetTimelineRuleManagerComponent();
		if (!RuleMgr)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Dodge] CanActivate 失败：正在播 montage [%s] 但没有 TimelineRuleManagerComponent"), *ActiveMontage->GetName());
			return false;
		}
		if (!RuleMgr->IsRuleActive(static_cast<int32>(ETimelineRuleID::Cancel_AllowDodge)))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Dodge] CanActivate 失败：正在播 montage [%s] 但 Cancel_AllowDodge 窗口未激活"), *ActiveMontage->GetName());
			return false;
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("[Dodge] CanActivate 通过"));
	return true;
}

void UGA_DodgeBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UE_LOG(LogTemp, Warning, TEXT("[Dodge] ActivateAbility 进入"));

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Dodge] CommitAbility 失败（Cost/Cooldown 检查未通过）"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ACharacterBase* Character = Cast<ACharacterBase>(ActorInfo->AvatarActor.Get());
	if (!Character)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Dodge] Activate 失败：AvatarActor 不是 ACharacterBase"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 消耗充能
	if (UDodgeChargeComponent* Charge = Character->GetDodgeChargeComponent())
	{
		Charge->ConsumeDodgeCharge();
	}

	// 读方向输入
	FVector MoveDir = Character->GetLastMovementInputVector();
	MoveDir.Z = 0.f;

	UAnimMontage* MontageToPlay = nullptr;

	if (MoveDir.IsNearlyZero())
	{
		// 后闪：纯 rootmotion，无 warp
		MontageToPlay = DodgeMontages.BackDodge;
	}
	else
	{
		MoveDir.Normalize();
		MontageToPlay = DodgeMontages.ForwardDodge;

		// 瞬间转朝向
		Character->SetActorRotation(MoveDir.Rotation());

		// 前闪：设 warp target（只取方向，距离由动画 rootmotion 决定）
		if (UMotionWarpingComponent* WarpComp = Character->GetMotionWarpingComponent())
		{
			const FVector WarpLocation = Character->GetActorLocation() + MoveDir * 100.f;
			WarpComp->AddOrUpdateWarpTargetFromLocationAndRotation(WarpTargetName, WarpLocation, MoveDir.Rotation());
		}
	}

	if (!MontageToPlay)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Dodge] Activate 失败：%s 对应的 Montage 为空"), MoveDir.IsNearlyZero() ? TEXT("后闪") : TEXT("前闪"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[Dodge] 播放 %s [%s]"), MoveDir.IsNearlyZero() ? TEXT("后闪") : TEXT("前闪"), *MontageToPlay->GetName());

	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, MontageToPlay, 1.0f, NAME_None, false, 1.0f);
	MontageTask->OnCompleted.AddDynamic(this, &UGA_DodgeBase::OnMontageCompleted);
	MontageTask->OnBlendOut.AddDynamic(this, &UGA_DodgeBase::OnMontageBlendOut);
	MontageTask->OnInterrupted.AddDynamic(this, &UGA_DodgeBase::OnMontageInterrupted);
	MontageTask->ReadyForActivation();

	// 前闪：位移段内持续读输入、调整方向（后闪纯 rootmotion，不需要）
	if (MontageToPlay == DodgeMontages.ForwardDodge)
	{
		UAbilityTask_DodgeSteer* SteerTask = UAbilityTask_DodgeSteer::CreateDodgeSteer(this, Character, WarpTargetName);
		SteerTask->ReadyForActivation();
	}
}

void UGA_DodgeBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGA_DodgeBase::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_DodgeBase::OnMontageBlendOut()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_DodgeBase::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}
