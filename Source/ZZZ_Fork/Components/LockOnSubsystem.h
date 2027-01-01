// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/WeakObjectPtr.h"
#include "LockOnSubsystem.generated.h"

class ULockOnPointComponent;

/**
 * 全局索敌点注册表。索敌组件遍历这个短列表找目标，
 * 避免每帧球形 Overlap / 遍历所有 Actor。
 */
UCLASS()
class ZZZ_FORK_API ULockOnSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(ULockOnPointComponent* Point);
	void Unregister(ULockOnPointComponent* Point);

	const TArray<TWeakObjectPtr<ULockOnPointComponent>>& GetPoints() const { return Points; }

private:
	TArray<TWeakObjectPtr<ULockOnPointComponent>> Points;
};
