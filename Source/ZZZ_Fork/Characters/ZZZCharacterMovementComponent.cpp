// Fill out your copyright notice in the Description page of Project Settings.

#include "ZZZCharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "Characters/CharacterBase.h"

static TAutoConsoleVariable<int32> CVarMovementDebug(
	TEXT("Movement.Debug"),
	0,
	TEXT("移动组件调试日志：0=关，1=逐帧打印冲刺/速度状态"),
	ECVF_Default);

UZZZCharacterMovementComponent::UZZZCharacterMovementComponent()
{
	CurrentWalkMaxSpeed = RunSpeed;
}

void UZZZCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	// 用角色原始输入意图（而非 Acceleration）判断是否在移动。
	// 原因：rootmotion 能力（如闪避）期间 Acceleration 可能不再随输入更新/被清零，
	// 导致 HasMovementInput/HasAcceleration 误判为无输入，ABP 从 SprintLoop 跳回 Idle/Start。
	const FVector InputVector = CharacterOwner ? CharacterOwner->GetLastMovementInputVector() : FVector::ZeroVector;
	const bool bRawInput = !InputVector.IsNearlyZero();
	NoInputTimer = bRawInput ? 0.f : NoInputTimer + DeltaSeconds;
	const bool bHasInput = NoInputTimer < InputGraceTime;
	bHasMovementInput = bHasInput;

	if (bIsSprinting)
	{
		// 冲刺中即使摇杆幅度变小也保持，只有停止输入才重置
		if (!bHasInput)
		{
			float TimeSinceMove = -1.f;
			FVector2D LastAxis = FVector2D::ZeroVector;
			if (ACharacterBase* Char = Cast<ACharacterBase>(CharacterOwner))
			{
				TimeSinceMove = GetWorld() ? GetWorld()->GetTimeSeconds() - Char->LastMoveCallTime : -1.f;
				LastAxis = Char->LastMoveAxis;
			}
			UE_LOG(LogTemp, Warning, TEXT("[Movement] 冲刺被打断：Acceleration=%s LastInput=%s MoveIgnored=%d TimeSinceMove=%.4f LastAxis=(%.2f,%.2f)"),
				*GetCurrentAcceleration().ToString(),
				*InputVector.ToString(),
				CharacterOwner ? (int32)CharacterOwner->IsMoveInputIgnored() : -1,
				TimeSinceMove,
				LastAxis.X,
				LastAxis.Y);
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

	if (CVarMovementDebug.GetValueOnGameThread() > 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Movement] Sprint=%d RunTimer=%.2f CurMax=%.0f Vel=%.0f HasInput=%d"),
			bIsSprinting ? 1 : 0, RunTimer, CurrentWalkMaxSpeed,
			Velocity.Size(), bHasMovementInput ? 1 : 0);
	}
}

float UZZZCharacterMovementComponent::GetMaxSpeed() const
{
	if (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking)
	{
		return CurrentWalkMaxSpeed;
	}
	return Super::GetMaxSpeed();
}

void UZZZCharacterMovementComponent::ForceSprint()
{
	UE_LOG(LogTemp, Warning, TEXT("[Movement] ForceSprint：前 Sprint=%d RunTimer=%.2f CurMax=%.0f Vel=%.0f"),
		bIsSprinting ? 1 : 0, RunTimer, CurrentWalkMaxSpeed, Velocity.Size());
	bIsSprinting = true;
	RunTimer = SprintDelay;
	CurrentWalkMaxSpeed = SprintSpeed;
}

void UZZZCharacterMovementComponent::StopSprint()
{
	UE_LOG(LogTemp, Warning, TEXT("[Movement] StopSprint：前 Sprint=%d RunTimer=%.2f CurMax=%.0f Vel=%.0f"),
		bIsSprinting ? 1 : 0, RunTimer, CurrentWalkMaxSpeed, Velocity.Size());
	bIsSprinting = false;
	RunTimer = 0.f;
	CurrentWalkMaxSpeed = RunSpeed;
}
