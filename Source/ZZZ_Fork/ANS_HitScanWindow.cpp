// Fill out your copyright notice in the Description page of Project Settings.

#include "ANS_HitScanWindow.h"
#include "Components/MeleeTraceComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "DrawDebugHelpers.h"

FString UANS_HitScanWindow::GetNotifyName_Implementation() const
{
	if (Config.Mode == EMeleeTraceMode::ShapeOverlap)
	{
		return FString::Printf(TEXT("HitScan Overlap r=%.0f"), Config.Radius);
	}
	return FString::Printf(TEXT("HitScan [%s -> %s]"), *Config.BaseSocket.ToString(), *Config.TipSocket.ToString());
}

void UANS_HitScanWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (!MeshComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("[HitScan] NotifyBegin：MeshComp 无效"));
		return;
	}

	AActor* Owner = MeshComp->GetOwner();
	if (!Owner)
	{
		UE_LOG(LogTemp, Warning, TEXT("[HitScan] NotifyBegin：无 Owner"));
		return;
	}

	UMeleeTraceComponent* Comp = Owner->FindComponentByClass<UMeleeTraceComponent>();
	if (!Comp)
	{
		UE_LOG(LogTemp, Warning, TEXT("[HitScan] NotifyBegin：无 UMeleeTraceComponent"));
		return;
	}

	Comp->BeginTrace(MeshComp, Config);
}

void UANS_HitScanWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if (!MeshComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("[HitScan] NotifyEnd：MeshComp 无效"));
		return;
	}

	AActor* Owner = MeshComp->GetOwner();
	if (!Owner)
	{
		UE_LOG(LogTemp, Warning, TEXT("[HitScan] NotifyEnd：无 Owner"));
		return;
	}

	UMeleeTraceComponent* Comp = Owner->FindComponentByClass<UMeleeTraceComponent>();
	if (!Comp)
	{
		UE_LOG(LogTemp, Warning, TEXT("[HitScan] NotifyEnd：无 UMeleeTraceComponent"));
		return;
	}

	Comp->EndTrace();
}

void UANS_HitScanWindow::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);

#if WITH_EDITOR
	if (Config.Mode != EMeleeTraceMode::ShapeOverlap || !MeshComp)
	{
		return;
	}

	AActor* Owner = MeshComp->GetOwner();
	if (!Owner)
	{
		return;
	}

	FVector Center = Owner->GetActorLocation();
	if (Config.OverlapSocket != NAME_None)
	{
		Center = MeshComp->GetSocketLocation(Config.OverlapSocket);
	}

	DrawDebugSphere(MeshComp->GetWorld(), Center, Config.Radius, 16, FColor::Green, false, 0.f, 0, 1.5f);
#endif
}
