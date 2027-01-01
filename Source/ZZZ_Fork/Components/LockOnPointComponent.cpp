// Fill out your copyright notice in the Description page of Project Settings.

#include "Components/LockOnPointComponent.h"
#include "Components/LockOnSubsystem.h"
#include "Engine/World.h"

ULockOnPointComponent::ULockOnPointComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void ULockOnPointComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		if (ULockOnSubsystem* Sub = World->GetSubsystem<ULockOnSubsystem>())
		{
			Sub->Register(this);
		}
	}
}

void ULockOnPointComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (ULockOnSubsystem* Sub = World->GetSubsystem<ULockOnSubsystem>())
		{
			Sub->Unregister(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}
