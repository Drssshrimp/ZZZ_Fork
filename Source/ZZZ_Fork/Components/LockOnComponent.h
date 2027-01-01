// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "UObject/WeakObjectPtr.h"
#include "LockOnComponent.generated.h"

class ULockOnPointComponent;
class APlayerController;

/**
 * 索敌组件：按一下锁定「视野内最近、无遮挡」的敌人，
 * 锁定期间屏蔽视角输入，镜头每帧持续对准目标索敌点。
 * 输入映射由蓝图 IA_Lock 处理，蓝图只调用 ToggleLockOn。
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class ZZZ_FORK_API ULockOnComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULockOnComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// 蓝图/输入调用：锁定或解锁
	UFUNCTION(BlueprintCallable, Category = "LockOn")
	void ToggleLockOn();

	UFUNCTION(BlueprintPure, Category = "LockOn")
	bool IsLockedOn() const { return Target.IsValid(); }

	// 搜索半径（cm）
	UPROPERTY(EditAnywhere, Category = "LockOn")
	float SearchRadius = 2000.f;

	// 视线检测通道
	UPROPERTY(EditAnywhere, Category = "LockOn")
	TEnumAsByte<ECollisionChannel> SightChannel = ECC_Visibility;

	// —— 死区（水平，占屏宽比例，随距离衰减）——
	// 近处死区半宽（1/6 ≈ 中间 1/3 屏宽）
	UPROPERTY(EditAnywhere, Category = "LockOn|DeadZone")
	float NearHalfZoneRatio = 1.f / 6.f;

	// 远处死区半宽（越远越收窄，把目标锁到更靠中心）
	UPROPERTY(EditAnywhere, Category = "LockOn|DeadZone")
	float FarHalfZoneRatio = 0.03f;

	// 距离衰减插值区间（cm）
	UPROPERTY(EditAnywhere, Category = "LockOn|DeadZone")
	float NearDistance = 300.f;
	UPROPERTY(EditAnywhere, Category = "LockOn|DeadZone")
	float FarDistance = 3000.f;

	// 垂直死区半高（占屏高比例，不衰减）
	UPROPERTY(EditAnywhere, Category = "LockOn|DeadZone")
	float VerticalHalfZoneRatio = 0.25f;

	// 跟随阶段是否追踪俯仰（false = 俯仰保持不动）
	UPROPERTY(EditAnywhere, Category = "LockOn|DeadZone")
	bool bTrackPitch = true;

	// —— 跟随平滑（重量感）——
	UPROPERTY(EditAnywhere, Category = "LockOn|Tracking")
	float TrackSmoothTime = 0.25f;

	UPROPERTY(EditAnywhere, Category = "LockOn|Tracking")
	float MaxYawSpeed = 360.f;

	UPROPERTY(EditAnywhere, Category = "LockOn|Tracking")
	float MaxPitchSpeed = 180.f;

	// 目标相对镜头角速度低于此值（度/秒）视为「已停下」，配合 StopInsideMargin 做干脆停
	UPROPERTY(EditAnywhere, Category = "LockOn|Tracking")
	float StopAngularSpeed = 3.f;

	// 目标停在死区边缘附近多少度以内就干脆停（滞回，避免边缘反复抽动）
	UPROPERTY(EditAnywhere, Category = "LockOn|Tracking")
	float StopInsideMargin = 2.f;

	// 解锁后镜头回中的平滑时间（秒）
	UPROPERTY(EditAnywhere, Category = "LockOn|Tracking")
	float RecenterSmoothTime = 0.25f;

private:
	APlayerController* GetPC() const;
	ULockOnPointComponent* FindBestTarget(APlayerController* PC) const;
	bool IsOnScreen(APlayerController* PC, const FVector& WorldLoc) const;
	bool HasLineOfSight(APlayerController* PC, const ULockOnPointComponent* Point) const;
	void BeginLockOn(APlayerController* PC, ULockOnPointComponent* NewTarget);
	void EndLockOn();
	void AimAtTarget(APlayerController* PC);
	void RecenterCamera(APlayerController* PC);

	void GetFOVs(APlayerController* PC, float& HFOV, float& VFOV) const;
	float GetYawEdge(float HFOV, float Distance) const;
	float GetPitchEdge(float VFOV) const;

	// 当前锁定目标（弱引用）
	TWeakObjectPtr<ULockOnPointComponent> Target;

	// 弹簧角速度（度/秒）
	float YawVel = 0.f;
	float PitchVel = 0.f;

	// 上一帧目标的镜头朝向 Yaw（用于算目标相对角速度）
	float PrevLookAtYaw = 0.f;
	bool bHasPrevLookAt = false;

	// 解锁回中：锁定前的 ControlRotation 快照 + 回中标志
	FRotator PreLockControlRotation = FRotator::ZeroRotator;
	bool bRecentering = false;
};
