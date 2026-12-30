// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ZZZCharacterMovementComponent.generated.h"

UCLASS()
class ZZZ_FORK_API UZZZCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UZZZCharacterMovementComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	float RunSpeed = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	float SprintSpeed = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	float SprintDelay = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	float InputGraceTime = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	float SpeedRampRate = 500.f;

	// 蒙太奇（闪避/攻击）结束后的冲刺锁定宽容期：期间即使输入抖动也不打断冲刺，避免 ABP 跳回 Start
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	float PostMontageGraceTime = 0.25f;

	UFUNCTION(BlueprintPure, Category = "Locomotion")
	bool IsSprinting() const { return bIsSprinting; }

	// 带 InputGraceTime 宽容期的移动输入信号，供 ABP 驱动 hasAcceleration，避免闪避 rootmotion 期间一帧抖动跳回 Idle/Start
	UFUNCTION(BlueprintPure, Category = "Locomotion")
	bool HasMovementInput() const { return bHasMovementInput; }

	// 立即进入冲刺状态（跳过 SprintDelay 蓄力），速度直接顶到 SprintSpeed
	UFUNCTION(BlueprintCallable, Category = "Locomotion")
	void ForceSprint();

	// 立即退出冲刺状态（攻击/受击等动作打断冲刺），速度回落到 RunSpeed
	UFUNCTION(BlueprintCallable, Category = "Locomotion")
	void StopSprint();

	UPROPERTY( BlueprintReadOnly, Category = "Locomotion")
	bool bIsSprinting = false;
	virtual float GetMaxSpeed() const override;

protected:
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;

private:

	float RunTimer = 0.f;
	float NoInputTimer = 0.f;
	float CurrentWalkMaxSpeed = 600.f;
	bool bHasMovementInput = false;
};
