// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Engine/EngineTypes.h"
#include "LockOnPointComponent.generated.h"

/**
 * 索敌点：纯标记 SceneComponent（无碰撞、不 Tick）。
 * 玩家与敌人共用（敌人在编辑器里调到胸口高度）。
 * BeginPlay 注册到 ULockOnSubsystem，EndPlay 注销。
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class ZZZ_FORK_API ULockOnPointComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	ULockOnPointComponent();

	// 是否可作为锁定目标
	UPROPERTY(EditAnywhere, Category = "LockOn")
	bool bLockable = true;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
