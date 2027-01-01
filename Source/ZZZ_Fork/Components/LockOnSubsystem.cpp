// Fill out your copyright notice in the Description page of Project Settings.

#include "Components/LockOnSubsystem.h"
#include "Components/LockOnPointComponent.h"

void ULockOnSubsystem::Register(ULockOnPointComponent* Point)
{
	if (Point)
	{
		Points.AddUnique(Point);
	}
}

void ULockOnSubsystem::Unregister(ULockOnPointComponent* Point)
{
	if (Point)
	{
		Points.RemoveSwap(Point);
	}
}
