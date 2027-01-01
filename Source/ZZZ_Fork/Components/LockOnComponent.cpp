// Fill out your copyright notice in the Description page of Project Settings.

#include "Components/LockOnComponent.h"
#include "Components/LockOnPointComponent.h"
#include "Components/LockOnSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"

// 临界阻尼弹簧（Unity SmoothDamp 的角度版）：起手平滑加速、接近目标平滑减速、不超调
static float SmoothDampAngle(float Current, float Target, float& Velocity, float SmoothTime, float MaxSpeed, float DeltaTime)
{
	SmoothTime = FMath::Max(0.0001f, SmoothTime);
	const float Omega = 2.f / SmoothTime;
	const float X = Omega * DeltaTime;
	const float Exp = 1.f / (1.f + X + 0.48f * X * X + 0.235f * X * X * X);

	const float MaxChange = MaxSpeed * SmoothTime;
	const float Change = FMath::Clamp(FMath::FindDeltaAngleDegrees(Target, Current), -MaxChange, MaxChange);

	const float Temp = (Velocity + Omega * Change) * DeltaTime;
	Velocity = (Velocity - Omega * Temp) * Exp;

	return (Current - Change) + (Change + Temp) * Exp;
}

// 屏幕比例 → 角度（半角）：把「占屏宽比例」转成以相机为中心的角度死区
static float ScreenRatioToAngle(float Ratio, float FOV)
{
	return FMath::RadiansToDegrees(FMath::Atan(2.f * Ratio * FMath::Tan(FMath::DegreesToRadians(FOV) * 0.5f)));
}

ULockOnComponent::ULockOnComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void ULockOnComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	APlayerController* PC = GetPC();

	// 解锁回中：把 ControlRotation 平滑转回锁定前的朝向
	if (bRecentering)
	{
		RecenterCamera(PC);
	}
	// 锁定期间每帧把镜头对准目标索敌点（不做死亡/失效判定）
	else if (Target.IsValid())
	{
		AimAtTarget(PC);
	}
}

APlayerController* ULockOnComponent::GetPC() const
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
}

void ULockOnComponent::ToggleLockOn()
{
	UE_LOG(LogTemp, Log, TEXT("[LockOn] ToggleLockOn called (owner=%s)."), *GetNameSafe(GetOwner()));

	APlayerController* PC = GetPC();
	if (!PC)
	{
		UE_LOG(LogTemp, Warning, TEXT("[LockOn] ToggleLockOn: no PlayerController on owner %s."), *GetNameSafe(GetOwner()));
		return;
	}

	if (Target.IsValid())
	{
		EndLockOn();
		return;
	}

	ULockOnPointComponent* NewTarget = FindBestTarget(PC);
	if (NewTarget)
	{
		BeginLockOn(PC, NewTarget);
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("[LockOn] No target found."));
	}
}

ULockOnPointComponent* ULockOnComponent::FindBestTarget(APlayerController* PC) const
{
	UWorld* World = GetWorld();
	ULockOnSubsystem* Sub = World ? World->GetSubsystem<ULockOnSubsystem>() : nullptr;
	if (!Sub)
	{
		return nullptr;
	}

	const AActor* Owner = GetOwner();
	const FVector OwnerLoc = Owner->GetActorLocation();

	ULockOnPointComponent* Best = nullptr;
	float BestDistSq = SearchRadius * SearchRadius;

	for (const TWeakObjectPtr<ULockOnPointComponent>& PointPtr : Sub->GetPoints())
	{
		ULockOnPointComponent* Point = PointPtr.Get();
		if (!Point || !Point->bLockable)
		{
			continue;
		}
		if (Point->GetOwner() == Owner)
		{
			continue; // 跳过自己
		}

		const FVector Loc = Point->GetComponentLocation();
		const float DistSq = FVector::DistSquared(OwnerLoc, Loc);
		if (DistSq >= BestDistSq)
		{
			continue;
		}

		if (!IsOnScreen(PC, Loc))
		{
			continue;
		}
		if (!HasLineOfSight(PC, Point))
		{
			continue;
		}

		Best = Point;
		BestDistSq = DistSq;
	}

	return Best;
}

bool ULockOnComponent::IsOnScreen(APlayerController* PC, const FVector& WorldLoc) const
{
	FVector2D ScreenPos;
	if (!PC->ProjectWorldLocationToScreen(WorldLoc, ScreenPos))
	{
		return false; // 相机背后
	}

	int32 ViewportX = 0;
	int32 ViewportY = 0;
	PC->GetViewportSize(ViewportX, ViewportY);

	return ScreenPos.X >= 0.f && ScreenPos.X <= ViewportX &&
	       ScreenPos.Y >= 0.f && ScreenPos.Y <= ViewportY;
}

bool ULockOnComponent::HasLineOfSight(APlayerController* PC, const ULockOnPointComponent* Point) const
{
	UWorld* World = GetWorld();
	if (!World || !PC || !PC->PlayerCameraManager)
	{
		return false;
	}

	const FVector Start = PC->PlayerCameraManager->GetCameraLocation();
	const FVector End = Point->GetComponentLocation();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(LockOnLOS), false, GetOwner());

	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Start, End, SightChannel, Params))
	{
		// 命中目标本身 = 视线畅通；命中别的 = 被遮挡
		return Hit.GetActor() == Point->GetOwner();
	}
	return true;
}

void ULockOnComponent::BeginLockOn(APlayerController* PC, ULockOnPointComponent* NewTarget)
{
	Target = NewTarget;
	PC->SetIgnoreLookInput(true);

	// 记录锁定前的镜头朝向，解锁后回中到此
	PreLockControlRotation = PC->GetControlRotation();
	bRecentering = false;

	// 重新锁定从静止开始，清掉上一次的弹簧速度
	YawVel = 0.f;
	PitchVel = 0.f;
	bHasPrevLookAt = false;

	AimAtTarget(PC);

	UE_LOG(LogTemp, Log, TEXT("[LockOn] Locked on to: %s"), *GetNameSafe(Target->GetOwner()));
}

void ULockOnComponent::EndLockOn()
{
	if (APlayerController* PC = GetPC())
	{
		PC->SetIgnoreLookInput(false);
	}

	UE_LOG(LogTemp, Log, TEXT("[LockOn] Unlocked."));
	Target = nullptr;

	// 进入回中：镜头平滑回到锁定前朝向
	YawVel = 0.f;
	PitchVel = 0.f;
	bHasPrevLookAt = false;
	bRecentering = true;
}

void ULockOnComponent::GetFOVs(APlayerController* PC, float& HFOV, float& VFOV) const
{
	HFOV = 90.f;
	VFOV = 60.f;

	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}

	const float FOV = PC->PlayerCameraManager->GetFOVAngle();
	int32 ViewportX = 0, ViewportY = 0;
	PC->GetViewportSize(ViewportX, ViewportY);
	const float Aspect = (ViewportY > 0) ? (float)ViewportX / (float)ViewportY : (16.f / 9.f);

	// UE 默认 FOV 是水平 FOV（bConstrainAspectRatio = false），垂直 FOV 由宽高比反推
	HFOV = FOV;
	VFOV = 2.f * FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(FOV) * 0.5f) / Aspect));
}

float ULockOnComponent::GetYawEdge(float HFOV, float Distance) const
{
	const float Ratio = FMath::GetMappedRangeValueClamped(
		FVector2D(NearDistance, FarDistance),
		FVector2D(NearHalfZoneRatio, FarHalfZoneRatio),
		Distance);
	return ScreenRatioToAngle(Ratio, HFOV);
}

float ULockOnComponent::GetPitchEdge(float VFOV) const
{
	return ScreenRatioToAngle(VerticalHalfZoneRatio, VFOV);
}

void ULockOnComponent::AimAtTarget(APlayerController* PC)
{
	if (!PC || !PC->PlayerCameraManager || !Target.IsValid())
	{
		return;
	}

	const float DeltaTime = GetWorld()->GetDeltaSeconds();
	const FVector CameraLoc = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator LookAt = (Target->GetComponentLocation() - CameraLoc).Rotation();
	const FRotator Ctrl = PC->GetControlRotation();

	const float YawErr = FMath::FindDeltaAngleDegrees(Ctrl.Yaw, LookAt.Yaw);
	const float PitchErr = FMath::FindDeltaAngleDegrees(Ctrl.Pitch, LookAt.Pitch);

	float HFOV = 90.f, VFOV = 60.f;
	GetFOVs(PC, HFOV, VFOV);

	const float Distance = FVector::Dist2D(GetOwner()->GetActorLocation(), Target->GetComponentLocation());
	const float YawEdge = GetYawEdge(HFOV, Distance);
	const float PitchEdge = GetPitchEdge(VFOV);

	FRotator NewCtrl = Ctrl;

	// 目标相对镜头的角速度（度/秒）：玩家/敌人一旦都停下，这个值趋近 0
	const float LookAtYawSpeed = bHasPrevLookAt
		? FMath::Abs(FMath::FindDeltaAngleDegrees(PrevLookAtYaw, LookAt.Yaw)) / FMath::Max(DeltaTime, KINDA_SMALL_NUMBER)
		: 0.f;
	PrevLookAtYaw = LookAt.Yaw;
	bHasPrevLookAt = true;

	// 水平：越出死区且仍在相对运动才追；目标停在死区边缘附近则干脆停（清速度、不滑行）
	if (FMath::Abs(YawErr) > YawEdge)
	{
		const bool bTargetParkedAtEdge = FMath::Abs(YawErr) <= YawEdge + StopInsideMargin;
		if (LookAtYawSpeed < StopAngularSpeed && bTargetParkedAtEdge)
		{
			YawVel = 0.f;
			NewCtrl.Yaw = Ctrl.Yaw;
		}
		else
		{
			const float YawGoal = LookAt.Yaw - FMath::Sign(YawErr) * YawEdge;
			NewCtrl.Yaw = SmoothDampAngle(Ctrl.Yaw, YawGoal, YawVel, TrackSmoothTime, MaxYawSpeed, DeltaTime);
		}
	}
	else
	{
		YawVel = 0.f;
		NewCtrl.Yaw = Ctrl.Yaw;
	}

	// 垂直：可选追踪
	if (bTrackPitch)
	{
		if (FMath::Abs(PitchErr) > PitchEdge)
		{
			const float PitchGoal = LookAt.Pitch - FMath::Sign(PitchErr) * PitchEdge;
			NewCtrl.Pitch = SmoothDampAngle(Ctrl.Pitch, PitchGoal, PitchVel, TrackSmoothTime, MaxPitchSpeed, DeltaTime);
		}
		else
		{
			PitchVel = 0.f;
			NewCtrl.Pitch = Ctrl.Pitch;
		}
	}
	else
	{
		PitchVel = 0.f;
		NewCtrl.Pitch = Ctrl.Pitch;
	}

	NewCtrl.Pitch = FMath::ClampAngle(NewCtrl.Pitch, PC->PlayerCameraManager->ViewPitchMin, PC->PlayerCameraManager->ViewPitchMax);

	PC->SetControlRotation(NewCtrl);
}

void ULockOnComponent::RecenterCamera(APlayerController* PC)
{
	if (!PC || !PC->PlayerCameraManager)
	{
		bRecentering = false;
		return;
	}

	const float DeltaTime = GetWorld()->GetDeltaSeconds();
	const FRotator Ctrl = PC->GetControlRotation();

	const float YawErr = FMath::FindDeltaAngleDegrees(Ctrl.Yaw, PreLockControlRotation.Yaw);
	const float PitchErr = FMath::FindDeltaAngleDegrees(Ctrl.Pitch, PreLockControlRotation.Pitch);

	FRotator NewCtrl = Ctrl;
	NewCtrl.Yaw = SmoothDampAngle(Ctrl.Yaw, PreLockControlRotation.Yaw, YawVel, RecenterSmoothTime, MaxYawSpeed, DeltaTime);
	NewCtrl.Pitch = SmoothDampAngle(Ctrl.Pitch, PreLockControlRotation.Pitch, PitchVel, RecenterSmoothTime, MaxPitchSpeed, DeltaTime);
	NewCtrl.Pitch = FMath::ClampAngle(NewCtrl.Pitch, PC->PlayerCameraManager->ViewPitchMin, PC->PlayerCameraManager->ViewPitchMax);

	PC->SetControlRotation(NewCtrl);

	// 转到足够接近且速度足够小就定住，结束回中
	if (FMath::Abs(YawErr) < 0.5f && FMath::Abs(PitchErr) < 0.5f &&
		FMath::Abs(YawVel) < 5.f && FMath::Abs(PitchVel) < 5.f)
	{
		PC->SetControlRotation(PreLockControlRotation);
		bRecentering = false;
	}
}
