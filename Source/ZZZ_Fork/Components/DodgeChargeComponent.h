// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DodgeChargeComponent.generated.h"

/**
 * 闪避充能组件。
 * 语义：每次消耗一格充能后，延迟 RecoveryTime 才开始回复，且连续闪避会重置该计时。
 * 回复连续进行直到回满（例如二连闪后 0.8s 回一格、1.6s 回满）。
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ZZZ_FORK_API UDodgeChargeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDodgeChargeComponent();

	UFUNCTION(BlueprintCallable, Category = "Dodge")
	bool CanDodge() const { return CurrentCharges > 0; }

	UFUNCTION(BlueprintCallable, Category = "Dodge")
	void ConsumeDodgeCharge();

	UFUNCTION(BlueprintPure, Category = "Dodge")
	int32 GetDodgeCharges() const { return CurrentCharges; }

	UFUNCTION(BlueprintPure, Category = "Dodge")
	int32 GetMaxDodgeCharges() const { return MaxDodgeCharges; }

protected:
	virtual void BeginPlay() override;

	void RecoverCharge();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	int32 MaxDodgeCharges = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	float RecoveryTime = 0.8f;

private:
	int32 CurrentCharges = 0;
	FTimerHandle RecoveryTimer;
};
