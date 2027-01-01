// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Characters/CharacterBase.h"
#include "EnemyBase.generated.h"

/**
 * 敌人基类：继承 CharacterBase（共享 ASC + 全套战斗组件 + 移动），
 * 由 AEnemyController + StateTree 驱动，而非玩家输入。
 */
UCLASS()
class ZZZ_FORK_API AEnemyBase : public ACharacterBase
{
	GENERATED_BODY()

public:
	AEnemyBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
