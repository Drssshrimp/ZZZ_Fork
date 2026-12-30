// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/Tasks/AbilityTask.h"
#include "AbilityTask_DodgeSteer.generated.h"

class ACharacterBase;

/**
 * 前闪位移段内持续读输入、更新朝向与 MotionWarping 方向。
 * 有输入：掰朝向 + 更新 warp target；无输入：锁定最后方向（什么都不做）。
 */
UCLASS()
class ZZZ_FORK_API UAbilityTask_DodgeSteer : public UAbilityTask
{
	GENERATED_BODY()

public:
	static UAbilityTask_DodgeSteer* CreateDodgeSteer(UGameplayAbility* OwningAbility, ACharacterBase* InCharacter, FName InWarpTargetName);

protected:
	virtual void Activate() override;
	virtual void TickTask(float DeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<ACharacterBase> Character;

	FName WarpTargetName;
};
