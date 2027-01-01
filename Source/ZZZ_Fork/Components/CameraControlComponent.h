// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CameraControlComponent.generated.h"

class APlayerController;

/**
 * 摄像机调校组件：俯仰上下限 + 默认俯仰角。
 * 在 Tick 里懒初始化（GameMode 生成的 Pawn 在 BeginPlay 时往往还没被 Controller 控制）。
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class ZZZ_FORK_API UCameraControlComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCameraControlComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// 俯仰下限 / 上限（度）
	UPROPERTY(EditAnywhere, Category = "Camera|Pitch")
	float PitchMin = -60.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Pitch")
	float PitchMax = 20.f;

	// 默认俯仰角（开局校正用）
	UPROPERTY(EditAnywhere, Category = "Camera|Pitch")
	float DefaultPitch = -20.f;

	// 开局是否把俯仰设到 DefaultPitch
	UPROPERTY(EditAnywhere, Category = "Camera|Pitch")
	bool bApplyDefaultPitchOnStart = true;

	// 应用上下限 + 可选默认俯仰
	void InitCamera(APlayerController* PC);

private:
	bool bCameraInitialized = false;
};
