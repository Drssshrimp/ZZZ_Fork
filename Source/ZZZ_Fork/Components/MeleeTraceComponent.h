// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Engine/EngineTypes.h"
#include "UObject/WeakObjectPtr.h"
#include "MeleeTraceComponent.generated.h"

class AActor;
class USkeletalMeshComponent;

// 命中扫描模式
UENUM(BlueprintType)
enum class EMeleeTraceMode : uint8
{
	WeaponSweep   UMETA(DisplayName = "刃线扫掠"),
	ShapeOverlap  UMETA(DisplayName = "形状重叠"),
};

/**
 * 命中扫描窗口的运行时配置（由 ANS 转发给组件）。
 */
USTRUCT(BlueprintType)
struct FHitScanWindowConfig
{
	GENERATED_BODY()

	// 扫描模式
	UPROPERTY(EditAnywhere, Category = "HitScan")
	EMeleeTraceMode Mode = EMeleeTraceMode::WeaponSweep;

	// WeaponSweep：武器刃线两端 Socket
	UPROPERTY(EditAnywhere, Category = "HitScan")
	FName BaseSocket = FName("Weapon_Base");

	UPROPERTY(EditAnywhere, Category = "HitScan")
	FName TipSocket = FName("Weapon_Tip");

	// WeaponSweep：刃线上采样点数（在 Base 与 Tip 之间插值）
	UPROPERTY(EditAnywhere, Category = "HitScan", meta = (ClampMin = "2"))
	int32 SampleCount = 5;

	// 球半径：WeaponSweep 采样球 / ShapeOverlap 检测球
	UPROPERTY(EditAnywhere, Category = "HitScan", meta = (ClampMin = "0"))
	float Radius = 10.f;

	// ShapeOverlap：检测球心挂在哪个 Socket（None = 角色根）
	UPROPERTY(EditAnywhere, Category = "HitScan")
	FName OverlapSocket = NAME_None;

	// 只扫这个通道（建议建专用 Trace Channel，只让受击体响应）
	UPROPERTY(EditAnywhere, Category = "HitScan")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_GameTraceChannel1;

	// 命中时发给 GA 的事件 Tag（GA 用 WaitGameplayEvent 监听同一个 Tag）
	UPROPERTY(EditAnywhere, Category = "HitScan", meta = (Categories = "Event"))
	FGameplayTag HitEventTag;

	// 轻重击分类路由 Tag（只做功能门槛：连段/取消窗口路由；无数值影响）
	UPROPERTY(EditAnywhere, Category = "HitScan", meta = (Categories = "Attack.Type"))
	FGameplayTag AttackTypeTag;
};

/**
 * 命中扫描状态组件。
 * 帧间 Sweep 的「上一帧采样点」状态放这里，而不是 ANS 里——ANS 实例被所有播放该动画的角色共享。
 * ANS 只负责何时开始/结束；真正的 Sweep 在本组件 Tick 里做。
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class ZZZ_FORK_API UMeleeTraceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMeleeTraceComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// 命中窗口开始：记录 Mesh 与本窗口配置，初始化采样点并开启 Tick
	void BeginTrace(USkeletalMeshComponent* InMesh, const FHitScanWindowConfig& InConfig);

	// 命中窗口结束：停止扫描
	void EndTrace();

private:
	void SweepAndReport();
	void SweepWeapon(AActor* Owner, bool bDebug);
	void OverlapShape(AActor* Owner, bool bDebug);
	void ReportHit(AActor* Owner, AActor* Target, const FHitResult& Hit);

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Mesh;

	FHitScanWindowConfig Config;

	// WeaponSweep：每个采样点的上一帧世界坐标（帧间 Sweep 的起点）
	TArray<FVector> PrevPoints;

	// 本窗口内已命中的目标（去重：同一目标只结算一次）
	TSet<TWeakObjectPtr<AActor>> HitActors;
};
