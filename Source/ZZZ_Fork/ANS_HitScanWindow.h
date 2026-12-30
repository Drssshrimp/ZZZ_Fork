// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Components/MeleeTraceComponent.h"
#include "ANS_HitScanWindow.generated.h"

/**
 * 命中扫描窗口（WeaponSweep）。
 * NotifyBegin -> 组件 BeginTrace；NotifyEnd -> 组件 EndTrace。
 * 帧间 Sweep 由 UMeleeTraceComponent 在自身 Tick 里完成，ANS 不存状态。
 */
UCLASS()
class ZZZ_FORK_API UANS_HitScanWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "HitScan")
	FHitScanWindowConfig Config;

	virtual FString GetNotifyName_Implementation() const override;

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		float FrameDeltaTime, const FAnimNotifyEventReference& EventReference) override;
};
