// Fill out your copyright notice in the Description page of Project Settings.

#include "Components/MeleeTraceComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffectTypes.h"
#include "DrawDebugHelpers.h"

static TAutoConsoleVariable<int32> CVarMeleeTraceDebug(
	TEXT("MeleeTrace.DebugDraw"),
	0,
	TEXT("近战命中扫描调试绘制：0=关，1=画刃线/采样球/帧间扫过路径"),
	ECVF_Default);

UMeleeTraceComponent::UMeleeTraceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UMeleeTraceComponent::BeginTrace(USkeletalMeshComponent* InMesh, const FHitScanWindowConfig& InConfig)
{
	if (!InMesh)
	{
		return;
	}

	Mesh = InMesh;
	Config = InConfig;
	HitActors.Reset();

	// WeaponSweep：首帧只记录当前位置，不做 Sweep（避免从零向量起扫误伤）
	if (Config.Mode == EMeleeTraceMode::WeaponSweep)
	{
		PrevPoints.Reset();
		const FVector Base = InMesh->GetSocketLocation(Config.BaseSocket);
		const FVector Tip = InMesh->GetSocketLocation(Config.TipSocket);
		const int32 N = Config.SampleCount;
		PrevPoints.SetNum(N);
		for (int32 i = 0; i < N; ++i)
		{
			const float Alpha = N > 1 ? static_cast<float>(i) / static_cast<float>(N - 1) : 0.f;
			PrevPoints[i] = FMath::Lerp(Base, Tip, Alpha);
		}
	}

	SetComponentTickEnabled(true);
}

void UMeleeTraceComponent::EndTrace()
{
	SetComponentTickEnabled(false);
	Mesh = nullptr;
	PrevPoints.Reset();
	HitActors.Reset();
}

void UMeleeTraceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	SweepAndReport();
}

void UMeleeTraceComponent::SweepAndReport()
{
	if (!Mesh)
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const bool bDebug = CVarMeleeTraceDebug.GetValueOnGameThread() > 0;

	switch (Config.Mode)
	{
	case EMeleeTraceMode::WeaponSweep:
		SweepWeapon(Owner, bDebug);
		break;
	case EMeleeTraceMode::ShapeOverlap:
		OverlapShape(Owner, bDebug);
		break;
	default:
		break;
	}
}

void UMeleeTraceComponent::SweepWeapon(AActor* Owner, bool bDebug)
{
	const FVector Base = Mesh->GetSocketLocation(Config.BaseSocket);
	const FVector Tip = Mesh->GetSocketLocation(Config.TipSocket);
	const int32 N = Config.SampleCount;

	if (bDebug)
	{
		DrawDebugLine(GetWorld(), Base, Tip, FColor::Yellow, false, -1.f, 0, 1.5f);
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(MeleeTrace), false, Owner);

	for (int32 i = 0; i < N; ++i)
	{
		const float Alpha = N > 1 ? static_cast<float>(i) / static_cast<float>(N - 1) : 0.f;
		const FVector Cur = FMath::Lerp(Base, Tip, Alpha);

		if (bDebug)
		{
			// 帧间扫过路径（上一帧采样点 -> 当前）
			DrawDebugLine(GetWorld(), PrevPoints[i], Cur, FColor::Orange, false, -1.f, 0, 1.f);
			// 当前采样点的 Sweep 球
			DrawDebugSphere(GetWorld(), Cur, Config.Radius, 8, FColor::Red, false, -1.f, 0, 1.f);
		}

		TArray<FHitResult> Hits;
		GetWorld()->SweepMultiByChannel(Hits, PrevPoints[i], Cur, FQuat::Identity,
			Config.TraceChannel, FCollisionShape::MakeSphere(Config.Radius), Params);

		for (const FHitResult& Hit : Hits)
		{
			ReportHit(Owner, Hit.GetActor(), Hit);
		}

		PrevPoints[i] = Cur;
	}
}

void UMeleeTraceComponent::OverlapShape(AActor* Owner, bool bDebug)
{
	FVector Center = Owner->GetActorLocation();
	if (Config.OverlapSocket != NAME_None)
	{
		Center = Mesh->GetSocketLocation(Config.OverlapSocket);
	}

	if (bDebug)
	{
		DrawDebugSphere(GetWorld(), Center, Config.Radius, 16, FColor::Red, false, -1.f, 0, 1.f);
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(MeleeTrace), false, Owner);

	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByChannel(Overlaps, Center, FQuat::Identity,
		Config.TraceChannel, FCollisionShape::MakeSphere(Config.Radius), Params);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target)
		{
			continue;
		}

		// Overlap 不产生 FHitResult，这里构造一个供事件负载使用
		FHitResult Hit;
		Hit.Component = Overlap.GetComponent();
		Hit.Location = Target->GetActorLocation();
		Hit.bBlockingHit = true;

		ReportHit(Owner, Target, Hit);
	}
}

void UMeleeTraceComponent::ReportHit(AActor* Owner, AActor* Target, const FHitResult& Hit)
{
	if (!Target)
	{
		return;
	}

	// 本窗口内去重：同一目标只结算一次
	if (HitActors.Contains(Target))
	{
		return;
	}
	HitActors.Add(Target);

	FGameplayEventData Payload;
	Payload.EventTag = Config.HitEventTag;
	Payload.Instigator = Owner;
	Payload.Target = Target;
	Payload.TargetData = UAbilitySystemBlueprintLibrary::AbilityTargetDataFromHitResult(Hit);
	Payload.InstigatorTags.AddTag(Config.AttackTypeTag);

	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Owner, Config.HitEventTag, Payload);
}
