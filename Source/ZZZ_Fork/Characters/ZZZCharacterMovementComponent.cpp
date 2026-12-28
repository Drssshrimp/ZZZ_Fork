// Fill out your copyright notice in the Description page of Project Settings.

#include "ZZZCharacterMovementComponent.h"

UZZZCharacterMovementComponent::UZZZCharacterMovementComponent()
{
	CurrentWalkMaxSpeed = RunSpeed;
}

void UZZZCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	// 输入检测（带宽限时间，避免摇杆过中心时误判）
	const bool bRawInput = !GetCurrentAcceleration().IsNearlyZero();
	NoInputTimer = bRawInput ? 0.f : NoInputTimer + DeltaSeconds;
	const bool bHasInput = NoInputTimer < InputGraceTime;

	if (bIsSprinting)
	{
		// 冲刺中即使摇杆幅度变小也保持，只有停止输入才重置
		if (!bHasInput)
		{
			bIsSprinting = false;
			RunTimer = 0.f;
		}
	}
	else if (bHasInput)
	{
		RunTimer += DeltaSeconds;
		if (RunTimer >= SprintDelay)
		{
			bIsSprinting = true;
		}
	}
	else
	{
		RunTimer = 0.f;
	}

	// 最大速度平滑过渡，避免动画速度跳变
	const float Target = bIsSprinting ? SprintSpeed : RunSpeed;
	CurrentWalkMaxSpeed = FMath::FInterpConstantTo(CurrentWalkMaxSpeed, Target, DeltaSeconds, SpeedRampRate);
}

float UZZZCharacterMovementComponent::GetMaxSpeed() const
{
	if (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking)
	{
		return CurrentWalkMaxSpeed;
	}
	return Super::GetMaxSpeed();
}
