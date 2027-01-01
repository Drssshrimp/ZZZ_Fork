// Fill out your copyright notice in the Description page of Project Settings.

#include "Components/CameraControlComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"

UCameraControlComponent::UCameraControlComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCameraControlComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bCameraInitialized)
	{
		return;
	}

	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
	if (!PC)
	{
		return;
	}

	InitCamera(PC);
	bCameraInitialized = true;
}

void UCameraControlComponent::InitCamera(APlayerController* PC)
{
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}

	PC->PlayerCameraManager->ViewPitchMin = PitchMin;
	PC->PlayerCameraManager->ViewPitchMax = PitchMax;

	if (bApplyDefaultPitchOnStart)
	{
		FRotator Ctrl = PC->GetControlRotation();
		Ctrl.Pitch = FMath::ClampAngle(DefaultPitch, PitchMin, PitchMax);
		PC->SetControlRotation(Ctrl);
	}
}
