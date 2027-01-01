// Fill out your copyright notice in the Description page of Project Settings.

#include "AI/EnemyController.h"
#include "Components/StateTreeAIComponent.h"

AEnemyController::AEnemyController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	StateTreeAIComponent = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTreeAIComponent"));
}
