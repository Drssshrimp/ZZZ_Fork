// Fill out your copyright notice in the Description page of Project Settings.

#include "ANS_TimelineRule.h"
#include "TimelineRuleManagerComponent.h"
#include "TimelineRuleTypes.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/Actor.h"

FString UANS_TimelineRule::GetNotifyName_Implementation() const
{
	const int32 ID = static_cast<int32>(RuleID);

	if (!RuleTable)
	{
		return FString::Printf(TEXT("Rule %d [未绑定DT]"), ID);
	}

	static const FString Context(TEXT("UANS_TimelineRule::GetNotifyName"));
	TArray<FDT_TimelineRuleRow*> Rows;
	RuleTable->GetAllRows(Context, Rows);

	for (const FDT_TimelineRuleRow* Row : Rows)
	{
		if (Row && Row->RuleID == ID)
		{
			return FString::Printf(TEXT("Rule %d｜%s"), ID, *Row->DisplayName);
		}
	}
	return FString::Printf(TEXT("Rule %d｜未找到描述"), ID);
}

void UANS_TimelineRule::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (!MeshComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TimelineRule] NotifyBegin：MeshComp 无效"));
		return;
	}

	AActor* Owner = MeshComp->GetOwner();
	if (!Owner)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TimelineRule] NotifyBegin：无 Owner"));
		return;
	}

	UTimelineRuleManagerComponent* Manager = Owner->FindComponentByClass<UTimelineRuleManagerComponent>();
	if (!Manager)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TimelineRule] NotifyBegin：无 RuleManager"));
		return;
	}

	UAnimMontage* Montage = Cast<UAnimMontage>(Animation);
	if (!Montage)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TimelineRule] NotifyBegin：Animation 不是 Montage"));
		return;
	}

	Manager->AddRule(static_cast<int32>(RuleID), Montage);
	UE_LOG(LogTemp, Warning, TEXT("[TimelineRule] AddRule  RuleID=%d  Montage=%s"), static_cast<int32>(RuleID), *Montage->GetName());
}

void UANS_TimelineRule::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if (!MeshComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TimelineRule] NotifyEnd：MeshComp 无效"));
		return;
	}

	AActor* Owner = MeshComp->GetOwner();
	if (!Owner)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TimelineRule] NotifyEnd：无 Owner"));
		return;
	}

	UTimelineRuleManagerComponent* Manager = Owner->FindComponentByClass<UTimelineRuleManagerComponent>();
	if (!Manager)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TimelineRule] NotifyEnd：无 RuleManager"));
		return;
	}

	UAnimMontage* Montage = Cast<UAnimMontage>(Animation);
	if (!Montage)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TimelineRule] NotifyEnd：Animation 不是 Montage"));
		return;
	}

	Manager->RemoveRuleByMontageAndId(static_cast<int32>(RuleID), Montage);
	UE_LOG(LogTemp, Warning, TEXT("[TimelineRule] RemoveRule  RuleID=%d  Montage=%s"), static_cast<int32>(RuleID), *Montage->GetName());
}
