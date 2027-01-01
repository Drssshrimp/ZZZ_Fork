// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffectTypes.h"
#include "CharacterBase.generated.h"

class UAbilitySystemComponent;
class USphereComponent;
class USpringArmComponent;
class UCameraComponent;
class UTimelineRuleManagerComponent;
class UDodgeChargeComponent;
class UMotionWarpingComponent;
class UMeleeTraceComponent;
class UCameraControlComponent;
class ULockOnPointComponent;
class ULockOnComponent;
class UInputAction;
struct FInputActionValue;

UCLASS()
class ZZZ_FORK_API ACharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ACharacterBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UFUNCTION(BlueprintCallable, Category = "AbilitySystem")
	TArray<FGameplayAbilitySpecHandle>GrantAbilities(TArray<TSubclassOf<UGameplayAbility>> AbilitiesToGrant);
	UFUNCTION(BlueprintCallable, Category = "AbilitySystem")
	void RemoveAbilities(TArray<FGameplayAbilitySpecHandle> AbilityHandlesToRemove);
	UFUNCTION(BlueprintCallable, Category = "AbilitySystem")
	void SendAbilitiesChangedEvent();

	UFUNCTION(BlueprintCallable, Category = "TimelineRule")
	UTimelineRuleManagerComponent* GetTimelineRuleManagerComponent() const { return TimelineRuleManagerComponent; }

	UFUNCTION(BlueprintCallable, Category = "Dodge")
	UDodgeChargeComponent* GetDodgeChargeComponent() const { return DodgeChargeComponent; }

	UFUNCTION(BlueprintCallable, Category = "MotionWarping")
	UMotionWarpingComponent* GetMotionWarpingComponent() const { return MotionWarpingComponent; }

	UFUNCTION(BlueprintCallable, Category = "Melee")
	UMeleeTraceComponent* GetMeleeTraceComponent() const { return MeleeTraceComponent; }

	UFUNCTION(BlueprintCallable, Category = "Camera")
	UCameraControlComponent* GetCameraControlComponent() const { return CameraControlComponent; }

	UFUNCTION(BlueprintCallable, Category = "LockOn")
	ULockOnPointComponent* GetLockOnPointComponent() const { return LockOnPointComponent; }

	UFUNCTION(BlueprintCallable, Category = "LockOn")
	ULockOnComponent* GetLockOnComponent() const { return LockOnComponent; }

	// 有移动输入且处于「允许被移动打断」窗口时，打断当前 montage 并衔接移动速度
	void TryCancelMontageByMoveInput();

	// 诊断：最近一次 Move 回调的时间与轴值（定位「移动取消后输入归零」用）
	float LastMoveCallTime = 0.f;
	FVector2D LastMoveAxis = FVector2D::ZeroVector;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AbilitySystem", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TimelineRule", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTimelineRuleManagerComponent> TimelineRuleManagerComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dodge", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDodgeChargeComponent> DodgeChargeComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MotionWarping", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMotionWarpingComponent> MotionWarpingComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Melee", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMeleeTraceComponent> MeleeTraceComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraControlComponent> CameraControlComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LockOn", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<ULockOnPointComponent> LockOnPointComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LockOn", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<ULockOnComponent> LockOnComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AbilitySystem", meta = (AllowPrivateAccess = "true"))
	TArray<TSubclassOf<UGameplayAbility>> StartingAbilities;

	// 移动输入（Enhanced Input IA_Move），由蓝图默认值指定；绑定见 SetupPlayerInputComponent
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> MoveAction;

	virtual void PossessedBy(AController* NewController) override;

	// Enhanced Input 移动回调：直接 AddMovementInput，绕开蓝图里的条件跳过
	void Move(const FInputActionValue& Value);

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

};
