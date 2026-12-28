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

	UFUNCTION(BlueprintPure, Category = "Locomotion")
	bool IsSprinting() const { return bIsSprinting; }

	UPROPERTY( BlueprintReadOnly, Category = "Locomotion")
	bool bIsSprinting = false;
	virtual float GetMaxSpeed() const override;

protected:
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;

private:
	
	float RunTimer = 0.f;
	float NoInputTimer = 0.f;
	float CurrentWalkMaxSpeed = 600.f;
};
