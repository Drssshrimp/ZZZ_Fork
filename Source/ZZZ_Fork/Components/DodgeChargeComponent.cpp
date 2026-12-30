// Fill out your copyright notice in the Description page of Project Settings.

#include "Components/DodgeChargeComponent.h"
#include "TimerManager.h"

UDodgeChargeComponent::UDodgeChargeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UDodgeChargeComponent::BeginPlay()
{
	Super::BeginPlay();
	CurrentCharges = MaxDodgeCharges;
}

void UDodgeChargeComponent::ConsumeDodgeCharge()
{
	if (CurrentCharges <= 0) return;

	CurrentCharges--;

	UWorld* World = GetWorld();
	if (!World) return;

	// 打断之前的恢复计时：二连闪会重置，从最后一闪起算完整 RecoveryTime
	World->GetTimerManager().ClearTimer(RecoveryTimer);
	World->GetTimerManager().SetTimer(RecoveryTimer, this, &UDodgeChargeComponent::RecoverCharge, RecoveryTime, false);
}

void UDodgeChargeComponent::RecoverCharge()
{
	CurrentCharges = FMath::Min(CurrentCharges + 1, MaxDodgeCharges);

	if (CurrentCharges < MaxDodgeCharges)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(RecoveryTimer, this, &UDodgeChargeComponent::RecoverCharge, RecoveryTime, false);
		}
	}
}
