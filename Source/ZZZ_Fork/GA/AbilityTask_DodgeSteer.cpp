// Fill out your copyright notice in the Description page of Project Settings.

#include "GA/AbilityTask_DodgeSteer.h"
#include "Characters/CharacterBase.h"
#include "MotionWarpingComponent.h"

UAbilityTask_DodgeSteer* UAbilityTask_DodgeSteer::CreateDodgeSteer(UGameplayAbility* OwningAbility, ACharacterBase* InCharacter, FName InWarpTargetName)
{
	UAbilityTask_DodgeSteer* Task = NewAbilityTask<UAbilityTask_DodgeSteer>(OwningAbility);
	Task->Character = InCharacter;
	Task->WarpTargetName = InWarpTargetName;
	return Task;
}

void UAbilityTask_DodgeSteer::Activate()
{
	Super::Activate();
	bTickingTask = true;
}

void UAbilityTask_DodgeSteer::TickTask(float DeltaTime)
{
	Super::TickTask(DeltaTime);

	if (!Character)
	{
		return;
	}

	FVector MoveDir = Character->GetLastMovementInputVector();
	MoveDir.Z = 0.f;
	if (MoveDir.IsNearlyZero())
	{
		// 无输入：锁定最后方向
		return;
	}
	MoveDir.Normalize();

	// 朝向跟随输入
	Character->SetActorRotation(MoveDir.Rotation());

	// 持续更新 warp target，位移方向跟着输入走
	if (UMotionWarpingComponent* WarpComp = Character->GetMotionWarpingComponent())
	{
		const FVector WarpLocation = Character->GetActorLocation() + MoveDir * 100.f;
		WarpComp->AddOrUpdateWarpTargetFromLocationAndRotation(WarpTargetName, WarpLocation, MoveDir.Rotation());
	}
}
